/*

	NVIDIA's and AMD's drivers apply game profiles based on the process executable name. NVIDIA's profile for MW2CR
	raises the shader heap from 256mb to 512mb, without it the device is removed once the drawn shaders fill the heap
	(gulag with r_preloadshaders 1). this component spoofs the name to the drivers as h2_sp64_bnet_ship.exe instead of
	h2-mod.exe

*/

#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include "driver_profile.hpp"
#include "game_module.hpp"

#include <utils/flags.hpp>
#include <utils/hook.hpp>
#include <utils/string.hpp>

namespace driver_profile
{
	namespace
	{
		utils::hook::detour get_module_base_name_w_hook;
		utils::hook::detour get_module_file_name_ex_a_hook;
		utils::hook::detour get_command_line_a_hook;
		utils::hook::detour get_command_line_w_hook;

		bool enabled = false;

		std::wstring fake_path_w;
		std::string fake_path_a;
		std::wstring fake_name_w;
		std::wstring fake_command_line_w;
		std::string fake_command_line_a;

		bool is_driver_caller(void* return_address)
		{
			HMODULE module{};
			constexpr auto flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
				GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;

			if (!GetModuleHandleExA(flags, static_cast<LPCSTR>(return_address), &module) || !module)
			{
				return false;
			}

			wchar_t name[MAX_PATH]{};
			get_module_base_name_w_hook.invoke<DWORD>(GetCurrentProcess(), module, name,
				static_cast<DWORD>(std::size(name)));

			return _wcsnicmp(name, L"nv", 2) == 0 ||
				_wcsnicmp(name, L"amd", 3) == 0 ||
				_wcsnicmp(name, L"ati", 3) == 0;
		}

		bool is_main_module(const HMODULE module)
		{
			return module == nullptr || module == game_module::get_host_module().get_handle() ||
				module == game_module::get_game_module().get_handle();
		}

		bool is_current_process(const HANDLE process)
		{
			return process == GetCurrentProcess() || GetProcessId(process) == GetCurrentProcessId();
		}

		template <typename T>
		DWORD copy_string(const std::basic_string<T>& source, T* buffer, const DWORD size)
		{
			if (!buffer || size == 0)
			{
				SetLastError(ERROR_INSUFFICIENT_BUFFER);
				return 0;
			}

			const auto length = static_cast<DWORD>(source.size());
			if (length >= size)
			{
				std::memcpy(buffer, source.data(), (size - 1) * sizeof(T));
				buffer[size - 1] = 0;
				SetLastError(ERROR_INSUFFICIENT_BUFFER);
				return size;
			}

			std::memcpy(buffer, source.data(), length * sizeof(T));
			buffer[length] = 0;
			SetLastError(ERROR_SUCCESS);
			return length;
		}

		DWORD WINAPI get_module_base_name_w_stub(const HANDLE process, const HMODULE module, const LPWSTR base_name,
			const DWORD size)
		{
			if (is_current_process(process) && is_main_module(module) && is_driver_caller(_ReturnAddress()))
			{
				return copy_string(fake_name_w, base_name, size);
			}

			return get_module_base_name_w_hook.invoke<DWORD>(process, module, base_name, size);
		}

		DWORD WINAPI get_module_file_name_ex_a_stub(const HANDLE process, const HMODULE module, const LPSTR filename,
			const DWORD size)
		{
			if (is_current_process(process) && is_main_module(module) && is_driver_caller(_ReturnAddress()))
			{
				return copy_string(fake_path_a, filename, size);
			}

			return get_module_file_name_ex_a_hook.invoke<DWORD>(process, module, filename, size);
		}

		LPSTR WINAPI get_command_line_a_stub()
		{
			if (is_driver_caller(_ReturnAddress()))
			{
				return fake_command_line_a.data();
			}

			return get_command_line_a_hook.invoke<LPSTR>();
		}

		LPWSTR WINAPI get_command_line_w_stub()
		{
			if (is_driver_caller(_ReturnAddress()))
			{
				return fake_command_line_w.data();
			}

			return get_command_line_w_hook.invoke<LPWSTR>();
		}

		std::wstring build_fake_command_line(const std::wstring& command_line)
		{
			const auto is_quoted = command_line.starts_with(L'"');
			const auto name_end = is_quoted
				? command_line.find(L'"', 1)
				: command_line.find_first_of(L" \t");

			std::wstring result = L"\"" + fake_path_w + L"\"";
			if (name_end != std::wstring::npos)
			{
				result.append(command_line, name_end + is_quoted, std::wstring::npos);
			}

			return result;
		}

		void setup_fake_names()
		{
			wchar_t buffer[MAX_PATH]{};
			GetModuleFileNameW(game_module::get_host_module(), buffer, static_cast<DWORD>(std::size(buffer)));

			std::filesystem::path path(buffer);
			path.replace_filename("h2_sp64_bnet_ship.exe");

			fake_path_w = path.wstring();
			fake_path_a = path.string();
			fake_name_w = path.filename().wstring();

			fake_command_line_w = build_fake_command_line(GetCommandLineW());
			fake_command_line_a = utils::string::convert(fake_command_line_w);
		}
	}

	bool get_module_file_name(void* return_address, const HMODULE module, const LPSTR filename, const DWORD size,
		DWORD* result)
	{
		if (!enabled || !is_main_module(module) || !is_driver_caller(return_address))
		{
			return false;
		}

		*result = copy_string(fake_path_a, filename, size);
		return true;
	}

	bool get_module_file_name(void* return_address, const HMODULE module, const LPWSTR filename, const DWORD size,
		DWORD* result)
	{
		if (!enabled || !is_main_module(module) || !is_driver_caller(return_address))
		{
			return false;
		}

		*result = copy_string(fake_path_w, filename, size);
		return true;
	}

	class component final : public component_interface
	{
	public:
		void post_load() override
		{
			if (utils::flags::has_flag("nodriverprofile"))
			{
				return;
			}

			setup_fake_names();

			get_module_base_name_w_hook.create(&K32GetModuleBaseNameW, &get_module_base_name_w_stub);
			get_module_file_name_ex_a_hook.create(&K32GetModuleFileNameExA, &get_module_file_name_ex_a_stub);
			get_command_line_a_hook.create(&GetCommandLineA, &get_command_line_a_stub);
			get_command_line_w_hook.create(&GetCommandLineW, &get_command_line_w_stub);

			enabled = true;
		}
	};
}

REGISTER_COMPONENT(driver_profile::component)

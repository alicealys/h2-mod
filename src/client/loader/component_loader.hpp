#pragma once
#include "component_interface.hpp"

class component_loader final
{
public:
	class premature_shutdown_trigger final : public std::exception
	{
		[[nodiscard]] const char* what() const noexcept override
		{
			return "Premature shutdown requested";
		}
	};

	template <typename T>
	class installer final
	{
		static_assert(std::is_base_of<component_interface, T>::value, "component has invalid base class");

	public:
#ifdef DEBUG
		installer(const std::string_view& name)
		{
			auto inst = std::make_unique<T>();
			inst->set_name(name);
			register_component(std::move(inst));
		}
#else
		installer()
		{
			register_component(std::make_unique<T>());
		}
#endif
	};

	template <typename T>
	static T* get()
	{
		for (const auto& component_ : get_components())
		{
			if (typeid(*component_.get()) == typeid(T))
			{
				return reinterpret_cast<T*>(component_.get());
			}
		}

		return nullptr;
	}

	static void register_component(std::unique_ptr<component_interface>&& component);

	static void post_start();
	static void post_load();
	static void post_unpack();
	static void pre_destroy();
	static void clean();

	static void* load_import(const std::string& library, const std::string& function);

	static void trigger_premature_shutdown();

private:
	static std::vector<std::unique_ptr<component_interface>>& get_components();
};

#ifdef DEBUG
#define REGISTER_COMPONENT(name) \
namespace \
{ \
	static component_loader::installer<name> component{#name}; \
}
#else
#define REGISTER_COMPONENT(name) \
namespace \
{ \
	static component_loader::installer<name> component{}; \
}
#endif


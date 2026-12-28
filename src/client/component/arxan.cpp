#include <std_include.hpp>
#include "loader/component_loader.hpp"

#include <utils/hook.hpp>

namespace arxan
{
	class component final : public component_interface
	{
	public:
		void post_unpack() override
		{
			// remove the 3 anti debug and anti cheat calls at the start of WinMain
			utils::hook::nop(0x14064F45E, 15);
		}
	};
}

REGISTER_COMPONENT(arxan::component)

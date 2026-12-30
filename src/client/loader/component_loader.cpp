#include <std_include.hpp>

#include "component_loader.hpp"
#include "component/console.hpp"

void component_loader::register_component(std::unique_ptr<component_interface>&& component)
{
	get_components().push_back(std::move(component));
}

#ifdef DEBUG
#define REGISTER_PHASE(__name__) \
void component_loader::__name__() \
{ \
	static auto handled = false; \
	if (handled) \
	{ \
		return; \
	} \
	handled = true; \
	console::info("[component_loader] running " #__name__ "\n"); \
	for (const auto& component : get_components()) \
	{ \
		if (!component->is_supported()) \
		{ \
			continue; \
		} \
		const auto start = std::chrono::high_resolution_clock::now(); \
		component->__name__(); \
		const auto& name = component->get_name(); \
		const auto end = std::chrono::high_resolution_clock::now(); \
		const auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count(); \
		if (duration_ms > 0ull) \
		{ \
			console::debug("%s::%s took %llims\n", name.data(), #__name__, duration_ms); \
		} \
	} \
}
#else
#define REGISTER_PHASE(__name__) \
void component_loader::__name__() \
{ \
	static auto handled = false; \
	if (handled) \
	{ \
		return; \
	} \
	handled = true; \
	console::info("[component loader] running " #__name__ "\n"); \
	for (const auto& component : get_components()) \
	{ \
		if (!component->is_supported()) \
		{ \
			continue; \
		} \
		component->__name__(); \
	} \
}
#endif

REGISTER_PHASE(post_start);
REGISTER_PHASE(post_load);
REGISTER_PHASE(post_unpack);
REGISTER_PHASE(pre_destroy);

void component_loader::clean()
{
	auto& components = get_components();
	for (auto i = components.begin(); i != components.end();)
	{
		if (!(*i)->is_supported())
		{
			(*i)->pre_destroy();
			i = components.erase(i);
		}
		else
		{
			++i;
		}
	}
}

void* component_loader::load_import(const std::string& library, const std::string& function)
{
	void* function_ptr = nullptr;

	for (const auto& component_ : get_components())
	{
		auto* const component_function_ptr = component_->load_import(library, function);
		if (component_function_ptr)
		{
			function_ptr = component_function_ptr;
		}
	}

	return function_ptr;
}

void component_loader::trigger_premature_shutdown()
{
	throw premature_shutdown_trigger();
}

std::vector<std::unique_ptr<component_interface>>& component_loader::get_components()
{
	using component_vector = std::vector<std::unique_ptr<component_interface>>;
	using component_vector_container = std::unique_ptr<component_vector, std::function<void(component_vector*)>>;

	static component_vector_container components(new component_vector, [](component_vector* component_vector)
	{
		pre_destroy();
		delete component_vector;
	});

	return *components;
}

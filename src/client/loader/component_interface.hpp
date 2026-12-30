#pragma once

class component_interface
{
public:
	virtual ~component_interface()
	{
	}

	virtual void post_start()
	{
	}

	virtual void post_load()
	{
	}

	virtual void pre_destroy()
	{
	}

	virtual void post_unpack()
	{
	}

	virtual void* load_import([[maybe_unused]] const std::string& library, [[maybe_unused]] const std::string& function)
	{
		return nullptr;
	}

	virtual bool is_supported()
	{
		return true;
	}

#ifdef DEBUG
	void set_name(const std::string_view& name)
	{
		this->name_ = name;
	}

	std::string_view& get_name()
	{
		return this->name_;
	}

private:
	std::string_view name_;
#endif

};

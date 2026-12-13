#include "stdafx.h"
#include "u_console.h"

uconsole::command::command(const char* name, bool save, bool enabled_flag)
	: _name(name), _save(save), _enabled(enabled_flag)
{
}

uconsole::command::~command() = default;
bool uconsole::command::enabled() const { return _enabled; }
u32 uconsole::command::enum_values(u_vector<enum_value, allocator_t, u16>& /*out*/) { return 0; }
void uconsole::command::info(char (&buf)[260]) { buf[0] = '\0'; }
void uconsole::command::status(char (&buf)[260]) { buf[0] = '\0'; }
void uconsole::command::save(gtl::intrusive_ptr<vfs::istorage> /*storage*/) {}

uconsole::cmd_integer::cmd_integer(const char* name, int* value, int min_v, int max_v, bool save)
	: command(name, save, true), _value(value), _min(min_v), _max(max_v)
{
}

uconsole::cmd_integer::~cmd_integer() = default;
u32 uconsole::cmd_integer::enum_values(u_vector<enum_value, allocator_t, u16>& /*out*/) { return 0; }

void uconsole::cmd_integer::execute(const char* args)
{
	if (_value && args)
	{
		int v = std::atoi(args);
		if (v < _min) v = _min;
		if (v > _max) v = _max;
		*_value = v;
	}
}

int uconsole::cmd_integer::get_max() const { return _max; }
int uconsole::cmd_integer::get_min() const { return _min; }
int uconsole::cmd_integer::get_value() const { return _value ? *_value : 0; }

void uconsole::cmd_integer::info(char (&buf)[260])
{
	std::snprintf(buf, 260, "integer [%d..%d]", _min, _max);
}

void uconsole::cmd_integer::status(char (&buf)[260])
{
	std::snprintf(buf, 260, "%d", get_value());
}

uconsole::c_int::c_int(const char* name, int def_v, int min_v, int max_v, bool save)
	: cmd_integer(name, &_storage, min_v, max_v, save), _storage(def_v)
{
}

uconsole::c_int::~c_int() = default;

uconsole::cmd_float::cmd_float(const char* name, float* value, float min_v, float max_v, bool save)
	: command(name, save, true), _value(value), _min(min_v), _max(max_v)
{
}

uconsole::cmd_float::~cmd_float() = default;
float uconsole::cmd_float::get_value() const { return _value ? *_value : 0.0f; }

uconsole::c_fp::c_fp(const char* name, float def_v, float min_v, float max_v, bool save)
	: cmd_float(name, &_storage, min_v, max_v, save), _storage(def_v)
{
}

uconsole::c_fp::~c_fp() = default;

void uconsole::server::register_cmd(command* cmd)
{
	if (cmd)
		_commands.push_back(cmd);
}

uconsole::server& console()
{
	static uconsole::server s_console;
	return s_console;
}

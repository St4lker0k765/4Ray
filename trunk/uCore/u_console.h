#pragma once

namespace uconsole
{
	struct enum_value
	{
		const char* name = nullptr;
		int value = 0;
	};

	class UCORE_API command
	{
	public:
		const char* _name = nullptr;
		bool _save = false;
		bool _enabled = true;

		command(const char* name, bool save, bool enabled);
		virtual ~command();

		virtual bool enabled() const;
		virtual u32 enum_values(u_vector<enum_value, allocator_t, u16>& out);
		virtual void info(char (&buf)[260]);
		virtual void status(char (&buf)[260]);
		virtual void save(gtl::intrusive_ptr<vfs::istorage> storage);
		virtual void execute(const char* args) {}
	};

	class UCORE_API cmd_integer : public command
	{
	public:
		int* _value = nullptr;
		int _min = 0;
		int _max = 0;

		cmd_integer(const char* name, int* value, int min_v, int max_v, bool save);
		virtual ~cmd_integer();

		u32 enum_values(u_vector<enum_value, allocator_t, u16>& out) override;
		void execute(const char* args) override;
		virtual int get_max() const;
		virtual int get_min() const;
		virtual int get_value() const;
		void info(char (&buf)[260]) override;
		void status(char (&buf)[260]) override;
	};

	class UCORE_API c_int : public cmd_integer
	{
	public:
		int _storage = 0;
		c_int(const char* name, int def_v, int min_v, int max_v, bool save);
		virtual ~c_int();
	};

	class UCORE_API cmd_float : public command
	{
	public:
		float* _value = nullptr;
		float _min = 0.0f;
		float _max = 0.0f;

		cmd_float(const char* name, float* value, float min_v, float max_v, bool save);
		virtual ~cmd_float();
		float get_value() const;
	};

	class UCORE_API c_fp : public cmd_float
	{
	public:
		float _storage = 0.0f;
		c_fp(const char* name, float def_v, float min_v, float max_v, bool save);
		virtual ~c_fp();
	};

	class UCORE_API server
	{
	public:
		u_vector<command*> _commands;
		void register_cmd(command* cmd);
	};
}

UCORE_API uconsole::server& console();

#pragma once

namespace vfs
{
	class UCORE_API path_notifier : public threading::spin_lock
	{
	public:
		enum filter_flags : u32
		{
			ff_modified_only = 1,
			ff_ignore_excludes = 2,
			ff_always_enabled = 4,
			ff_buffer_modified = 8,
			ff_ignore_old = 16,
		};

		class UCORE_API filter : public intrusive_base, public threading::spin_lock
		{
			friend class path_notifier;
		protected:
			str_shared _dir;
			u_vector16<str_shared, allocator_t, u16> _masks;
			u32 _flags = 0;
			int _modified = 0;
			u_vector16<str_shared, allocator_t, u16> _buffer;

			bool check_modified(const str_shared* file);

		public:
			filter(const char* dir, const char* masks, u32 flags);
			~filter();

			const str_shared& dir() const { return _dir; }
			const u_vector16<str_shared, allocator_t, u16>& masks() const { return _masks; }

			void set_modified(const str_shared* file);
			int check_and_reset(u_vector16<str_shared, allocator_t, u16>* buffer);
		};
		static_assert(sizeof(filter) == 104, "vfs::path_notifier::filter must be 104 bytes");

		struct exclude
		{
			str_shared file;
			s64 time = 0;
		};

		class UCORE_API excluder
		{
			str_shared _file;
		public:
			explicit excluder(const char* file);
			~excluder();
		};

		class UCORE_API disabler
		{
		public:
			disabler();
			~disabler();
		};

	protected:
		static path_notifier* _instance;

		str_shared _dir;
		HANDLE _handle = INVALID_HANDLE_VALUE;
		uintptr_t _thread = 0;
		volatile bool _enabled = false;
		volatile s64 _enabled_time = 0;
		volatile bool _terminated = false;
		u_vector<filter*> _filters;
		u8 _buffer[262144]{};
		DWORD _out_size = 0;
		OVERLAPPED _overlapped{};
		u_vector<exclude> _excludes;

		static void __cdecl thread_entry(void* p);
		static void CALLBACK begin_read(ULONG_PTR p);
		static void CALLBACK read_callback(DWORD error_code, DWORD bytes_transfered, LPOVERLAPPED overlapped);

		void on_read(DWORD error_code, DWORD bytes_transfered, LPOVERLAPPED overlapped);
		void add_filter(filter* f);
		void remove_filter(filter* f);
		exclude* find_exclude(const str_shared& file);
		void add_exclude(const str_shared& file, s64 t);
		void exclude_begin(const str_shared& file);
		void exclude_end(const str_shared& file);

	public:
		path_notifier() = default;
		path_notifier(const char* dir, int flags);
		~path_notifier();

		static path_notifier* instance() { return _instance; }
		void enabled(bool value);
		void terminate();
	};
}

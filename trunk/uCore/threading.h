#pragma once

namespace threading
{
	class UCORE_API mutex
	{
	protected:
		CRITICAL_SECTION _os;
		const char* _name;
	public:
		mutex(const char* name);
		mutex() : mutex(__FUNCTION__) {}
		~mutex();

		void lock();
		bool trylock();
		void unlock();
	};
	class UCORE_API spin_lock
	{
	protected:
		volatile int _lock = 0;
	public:
		spin_lock();
		~spin_lock();
		spin_lock(const char* name);

		bool check_lock(u32 value);
		void lock();
		bool locked();
		bool trylock();
		void unlock();
	};
	class UCORE_API semaphore
	{
	protected:
		void* _os;
	public:
		semaphore();
		~semaphore();

		int signal();
		int signal(unsigned int cnt);
		int wait() const;
		bool trywait(u32 multiply);
	};
	class UCORE_API tls
	{
	protected:
		u32 _index = -1;
	public:
		~tls();

		void deinit();
		bool valid();
		void* value();
	};
	UCORE_API void yield(u32 ms);
	UCORE_API void _initialize_fpu();
	UCORE_API void _initialize_cpu_thread();
	UCORE_API void name(const char* thread_name);
	UCORE_API size_t spawn(int realtime, fastdelegate::FastDelegate<void(void*)> func, const char* thread_name, u32 stack_size, void* arg);

	extern UCORE_API spin_lock thread_check_lock;

	struct sectionprofiler;
	UCORE_API sectionprofiler& profiler();

	class UCORE_API skip_dbg_lock
	{
	public:
		skip_dbg_lock();
		~skip_dbg_lock();
	};
};

struct UCORE_API thread_check_first_usage
{
	u32 _tid = 0;
	thread_check_first_usage();
	thread_check_first_usage(const thread_check_first_usage&);
	thread_check_first_usage& operator=(const thread_check_first_usage&);
	void validate() const;
};

struct UCORE_API thread_check_first_usage_nolock
{
	u32 _tid = 0;
	thread_check_first_usage_nolock();
	thread_check_first_usage_nolock(const thread_check_first_usage_nolock&);
	thread_check_first_usage_nolock& operator=(const thread_check_first_usage_nolock&);
	void validate() const;
};
static_assert(sizeof(thread_check_first_usage_nolock) == 4, "thread_check_first_usage_nolock must be 4 bytes");
#include "stdafx.h"
#include "threading.h"
#include <locale>

threading::mutex::mutex(const char* name)
{
	_name = name;
	InitializeCriticalSection(&_os);
}

threading::mutex::~mutex()
{
	DeleteCriticalSection(&_os);
}

void threading::mutex::lock()
{
	EnterCriticalSection(&_os);
}

bool threading::mutex::trylock()
{
	return TryEnterCriticalSection(&_os) != 0;
}

void threading::mutex::unlock()
{
	LeaveCriticalSection(&_os);
}

void threading::yield(u32 ms)
{
	if (!ms)
	{
		if (SwitchToThread())
			return;
		ms = 0;
	}
	Sleep(ms);
}

threading::spin_lock::spin_lock()
{
	_lock = 0;
}

threading::spin_lock::spin_lock(const char* /*name*/)
{
	_lock = 0;
}

threading::spin_lock::~spin_lock()
{
}

bool threading::spin_lock::check_lock(u32 value)
{
	return value == _lock;
}

void threading::spin_lock::lock()
{
	while (_InterlockedCompareExchange((long*)&_lock, -1L, 0L));
}

bool threading::spin_lock::locked()
{
	return _lock != 0;
}

bool threading::spin_lock::trylock()
{
	return _InterlockedCompareExchange((long*)&_lock, -1L, 0L) == 0;
}

void threading::spin_lock::unlock()
{
	_lock = 0;
}

threading::semaphore::semaphore()
{
	_os = CreateSemaphoreA(nullptr, 0, INT_MAX, nullptr);
}

threading::semaphore::~semaphore()
{
	CloseHandle(_os);
}

int threading::semaphore::signal()
{
	return ReleaseSemaphore(_os, 1, nullptr);
}

int threading::semaphore::signal(unsigned int cnt)
{
	return ReleaseSemaphore(_os, static_cast<LONG>(cnt), nullptr);
}

int threading::semaphore::wait() const
{
	return WaitForSingleObject(_os, INFINITE) == 0;
}

bool threading::semaphore::trywait(u32 multiply)
{
	return WaitForSingleObject(_os, 0) == 0;
}

void threading::_initialize_fpu()
{
	platform.fpu_set24r();
#pragma todo("Determine meaning of those flags")
	_mm_setcsr(_mm_getcsr() | 0x8000);
	_mm_setcsr(_mm_getcsr() | 0x40);
}

void threading::_initialize_cpu_thread()
{
	threading::_initialize_fpu();
}

threading::tls::~tls()
{
	if (_index != -1)
		TlsFree(_index);
}

void threading::tls::deinit()
{
	if (_index != -1)
		TlsFree(_index);
}

bool threading::tls::valid()
{
	return _index != -1;
}

void* threading::tls::value()
{
	return TlsGetValue(_index);
}

UCORE_API threading::spin_lock threading::thread_check_lock;
UCORE_API segregated_storage<gtl::intrusive_base::shared_part_mt, 512, threading::spin_lock> gtl::shared_part_allocator;

void threading::name(const char* thread_name)
{
	if (!thread_name)
		return;
#pragma pack(push, 8)
	struct THREADNAME_INFO
	{
		DWORD dwType;
		LPCSTR szName;
		DWORD dwThreadID;
		DWORD dwFlags;
	};
#pragma pack(pop)
	THREADNAME_INFO info{ 0x1000, thread_name, static_cast<DWORD>(-1), 0 };
	__try
	{
		RaiseException(0x406D1388u, 0, sizeof(info) / sizeof(ULONG_PTR), reinterpret_cast<ULONG_PTR*>(&info));
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

namespace
{
	struct spawn_ctx
	{
		fastdelegate::FastDelegate<void(void*)> func;
		void* arg = nullptr;
		const char* name = nullptr;
	};

	DWORD WINAPI spawn_trampoline(LPVOID param)
	{
		auto* ctx = static_cast<spawn_ctx*>(param);
		if (ctx->name)
			threading::name(ctx->name);
		auto fn = ctx->func;
		void* arg = ctx->arg;
		delete ctx;
		threading::_initialize_cpu_thread();
		timeBeginPeriod(1);
		if (fn)
			fn(arg);
		return 0;
	}
}

size_t threading::spawn(int /*realtime*/, fastdelegate::FastDelegate<void(void*)> func, const char* thread_name, u32 stack_size, void* arg)
{
	auto* ctx = new spawn_ctx{ func, arg, thread_name };
	DWORD tid = 0;
	const SIZE_T reserve_size = (stack_size > 128u * 1024u * 1024u) ? stack_size : (128u * 1024u * 1024u);
	HANDLE h = CreateThread(nullptr, reserve_size, spawn_trampoline, ctx, STACK_SIZE_PARAM_IS_A_RESERVATION, &tid);
	return reinterpret_cast<size_t>(h);
}

void threading::sectionprofiler::commit() {}

threading::sectionprofiler& threading::profiler()
{
	static sectionprofiler s_prof;
	return s_prof;
}

threading::skip_dbg_lock::skip_dbg_lock() = default;
threading::skip_dbg_lock::~skip_dbg_lock() = default;

thread_check_first_usage::thread_check_first_usage() : _tid(GetCurrentThreadId()) {}
thread_check_first_usage::thread_check_first_usage(const thread_check_first_usage& other) : _tid(other._tid) {}
thread_check_first_usage& thread_check_first_usage::operator=(const thread_check_first_usage& other)
{
	_tid = other._tid;
	return *this;
}
void thread_check_first_usage::validate() const {}

thread_check_first_usage_nolock::thread_check_first_usage_nolock() : _tid(0) {}
thread_check_first_usage_nolock::thread_check_first_usage_nolock(const thread_check_first_usage_nolock& other) : _tid(other._tid) {}
thread_check_first_usage_nolock& thread_check_first_usage_nolock::operator=(const thread_check_first_usage_nolock& other)
{
	_tid = other._tid;
	return *this;
}
void thread_check_first_usage_nolock::validate() const {}

threading::taskpool::taskpool() : access("taskpool"), access_s("taskpool_s") {}
threading::taskpool::taskpool(const taskpool&) : access("taskpool"), access_s("taskpool_s") {}
threading::taskpool::~taskpool() { exitworkers(); }
threading::taskpool& threading::taskpool::operator=(const taskpool&) { return *this; }

void threading::taskpool::add(const fastdelegate::FastDelegate<void()>& t, int realtime)
{
	const bool is_rt = (realtime & 1) != 0;
	const bool is_head = (realtime & 2) != 0;
	while (true)
	{
		access.lock();
		bool enqueued = false;
		if (is_rt)
			enqueued = is_head ? queue_r.write_head(&t) : queue_r.write_tail(&t);
		else
			enqueued = is_head ? queue_n.write_head(&t) : queue_n.write_tail(&t);
		access.unlock();
		if (enqueued)
			break;
		_InterlockedIncrement(reinterpret_cast<volatile long*>(&num_overflows));
		if (queue_r.counter + queue_n.counter)
			execute_nrm();
		else if (queue_s.counter)
			execute_sep();
		else
			yield(1);
	}
	if (num_waiters)
		tasks.signal();
}

void threading::taskpool::add_sep(const fastdelegate::FastDelegate<void()>& t)
{
	access_s.lock();
	queue_s.write_tail(&t);
	access_s.unlock();
	if (num_waiters)
		tasks.signal();
}

bool threading::taskpool::empty()
{
	access.lock();
	const bool is_empty = (queue_r.counter == 0 && queue_n.counter == 0);
	access.unlock();
	return is_empty;
}

bool threading::taskpool::execute_nrm()
{
	fastdelegate::FastDelegate<void()> fn;
	_InterlockedIncrement(reinterpret_cast<volatile long*>(&inprogress));
	access.lock();
	bool has = false;
	if (!queue_r.read(&fn))
		has = queue_n.read(&fn);
	else
		has = true;
	access.unlock();
	if (!has)
	{
		_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
		return false;
	}
	if (fn)
		fn();
	_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	return true;
}

void threading::taskpool::execute_all_nrm()
{
	while (execute_nrm()) {}
}

bool threading::taskpool::execute_sep()
{
	fastdelegate::FastDelegate<void()> fn;
	access_s.lock();
	const bool has = queue_s.read(&fn);
	access_s.unlock();
	if (!has)
		return false;
	if (fn)
		fn();
	return true;
}

void threading::taskpool::execute_or_yield(u32 ms)
{
	if (!execute_nrm())
		yield(ms);
}

void threading::taskpool::execute_or_yield_rtp(u32 mcs)
{
	if (!execute_nrm())
		yield(mcs / 1000u);
}

namespace
{
	void taskpool_worker(void* arg)
	{
		auto* pool = static_cast<threading::taskpool*>(arg);
		pool->_worker_loop();
	}

	void* delegate_this(const fastdelegate::FastDelegate<void()>& d)
	{
		static_assert(sizeof(fastdelegate::FastDelegate<void()>) == 16, "FastDelegate<void()> must be 16 bytes");
		void* p = nullptr;
		std::memcpy(&p, &d, sizeof(p));
		return p;
	}

	void* delegate_func(const fastdelegate::FastDelegate<void()>& d)
	{
		static_assert(sizeof(fastdelegate::FastDelegate<void()>) == 16, "FastDelegate<void()> must be 16 bytes");
		void* p = nullptr;
		std::memcpy(&p, reinterpret_cast<const u8*>(&d) + sizeof(void*), sizeof(p));
		return p;
	}
}

void threading::taskpool::_worker_loop()
{
	while (!exit_flag)
	{
		_InterlockedIncrement(reinterpret_cast<volatile long*>(&num_waiters));
		tasks.wait();
		_InterlockedDecrement(reinterpret_cast<volatile long*>(&num_waiters));
		if (exit_flag)
			break;
		while (!exit_flag && (execute_nrm() || execute_sep())) {}
	}
	_InterlockedDecrement(reinterpret_cast<volatile long*>(&exit_counter));
}

int threading::taskpool::exist(const fastdelegate::FastDelegate<void()>& t, int realtime)
{
	access.lock();
	const int res = realtime
		? queue_r.exist_if([&](const fastdelegate::FastDelegate<void()>& e) { return e == t; })
		: queue_n.exist_if([&](const fastdelegate::FastDelegate<void()>& e) { return e == t; });
	access.unlock();
	return res;
}

int threading::taskpool::exist(void* obj, int realtime)
{
	access.lock();
	const int res = realtime
		? queue_r.exist_if([&](const fastdelegate::FastDelegate<void()>& e) { return delegate_this(e) == obj; })
		: queue_n.exist_if([&](const fastdelegate::FastDelegate<void()>& e) { return delegate_this(e) == obj; });
	access.unlock();
	return res;
}

void threading::taskpool::exitworkers()
{
	exit_flag = 1;
	tasks.signal(16);
	while (exit_counter > 0)
		yield(1);
}

int threading::taskpool::overflows() { return num_overflows; }

u32 threading::taskpool::remove(const fastdelegate::FastDelegate<void()>& t, int realtime)
{
	access.lock();
	if (realtime)
		queue_r.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (e == t) e.clear(); });
	else
		queue_n.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (e == t) e.clear(); });
	access.unlock();
	return 0;
}

u32 threading::taskpool::remove(void* obj, int realtime)
{
	access.lock();
	if (realtime)
		queue_r.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (delegate_this(e) == obj) e.clear(); });
	else
		queue_n.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (delegate_this(e) == obj) e.clear(); });
	access.unlock();
	return 0;
}

u32 threading::taskpool::remove_func(const fastdelegate::FastDelegate<void()>& t, int realtime)
{
	void* const fn_ptr = delegate_func(t);
	access.lock();
	if (realtime)
		queue_r.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (delegate_func(e) == fn_ptr) e.clear(); });
	else
		queue_n.for_each([&](fastdelegate::FastDelegate<void()>& e) { if (delegate_func(e) == fn_ptr) e.clear(); });
	access.unlock();
	return 0;
}
void threading::taskpool::spawnworkers()
{
	if (exit_counter > 0)
		return;
	exit_flag = 0;
	SYSTEM_INFO si{};
	GetSystemInfo(&si);
	u32 count = si.dwNumberOfProcessors > 1 ? (si.dwNumberOfProcessors - 1) : 1;
	if (count > 4)
		count = 4;
	for (u32 i = 0; i < count; ++i)
	{
		_InterlockedIncrement(reinterpret_cast<volatile long*>(&exit_counter));
		fastdelegate::FastDelegate<void(void*)> fn(taskpool_worker);
		spawn(0, fn, "taskpool_worker", 0, this);
	}
}
void threading::taskpool::wait_signal(const semaphore& signal) { signal.wait(); }

#pragma once

#include "debug.h"

namespace threading
{
	struct UCORE_API sectionprofiler : public spin_lock
	{
		u_svector<pair<const char*, float>, 512, u16> dirty;
		u_svector<pair<const char*, float>, 64, u16> state;
		u32 state_locks = 0;

		void commit();
	};
	static_assert(sizeof(sectionprofiler) == 9280, "threading::sectionprofiler must be 9280 bytes");

	class UCORE_API taskpool
	{
	protected:
		semaphore tasks;
		mutex access;

		circular_buffer<fastdelegate::FastDelegate<void()>, 8> queue_r;
		volatile int inprogress = 0;

		circular_buffer<fastdelegate::FastDelegate<void()>, 12> queue_n;
		volatile u32 num_waiters = 0;

		circular_buffer<fastdelegate::FastDelegate<void()>, 9> queue_s;
		mutex access_s;
		volatile int num_overflows = 0;
		volatile u32 exit_counter = 0;
		int exit_flag = 0;
		tls dbg_lock;
	public:
		taskpool();
		taskpool(const taskpool& other);
		~taskpool();
		taskpool& operator=(const taskpool& other);

		void add(const fastdelegate::FastDelegate<void()>& t, int realtime);
		void add_sep(const fastdelegate::FastDelegate<void()>& t);
		bool empty();
		void execute_all_nrm();
		bool execute_nrm();
		void execute_or_yield(u32 ms);
		void execute_or_yield_rtp(u32 mcs);
		bool execute_sep();
		int exist(const fastdelegate::FastDelegate<void()>& t, int realtime);
		int exist(void* obj, int realtime);
		void exitworkers();
		int overflows();
		u32 remove(const fastdelegate::FastDelegate<void()>& t, int realtime);
		u32 remove(void* obj, int realtime);
		u32 remove_func(const fastdelegate::FastDelegate<void()>& t, int realtime);
		void spawnworkers();
		void _worker_loop();
		void wait_signal(const semaphore& signal);
		volatile int& workinprogress() { return inprogress; }
	};
}

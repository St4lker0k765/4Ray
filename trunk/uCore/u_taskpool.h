#pragma once

#include "debug.h"

namespace threading
{
	class taskpool
	{
	protected:
		semaphore tasks;
		mutex access;

		circular_buffer<fastdelegate::FastDelegate<void* ()>, 8> queue_r;
		volatile int inprogress = 0;

		circular_buffer<fastdelegate::FastDelegate<void* ()>, 12> queue_n;
		volatile u32 num_waiters = 0;

		circular_buffer<fastdelegate::FastDelegate<void* ()>, 9> queue_s;
		mutex access_s;
		volatile int num_overflows = 0;
		volatile u32 exit_counter = 0;
		int exit_flag = 0;
		tls dbg_lock;
	public:
		taskpool() = default;

		// Enqueues task t into realtime (queue_r) or normal (queue_n) ring buffer, draining on overflow.
		inline void add(fastdelegate::FastDelegate<void* ()>* t, bool realtime)
		{
			R_ASSERT(reinterpret_cast<intptr_t>(dbg_lock.value()) <= 0);

			while (true)
			{
				access.lock();
				const bool enqueued = realtime ? queue_r.write_tail(t) : queue_n.write_tail(t);
				access.unlock();

				if (enqueued)
					break;

				++num_overflows;
				if (queue_r.counter + queue_n.counter)
				{
					execute_nrm();
				}
				else if (queue_s.counter)
				{
					fastdelegate::FastDelegate<void* ()> e;
					access_s.lock();
					const bool has_item = queue_s.read(&e);
					access_s.unlock();
					if (has_item && e)
						e();
				}
				else
				{
					yield(1);
				}
			}

			if (num_waiters)
				tasks.signal();
		}

		void add_sep(fastdelegate::FastDelegate<void* ()>* t);
		bool empty();
		void execute_all_nrm();
		bool execute_nrm();
		void execute_or_yield(DWORD ms);
		void execute_or_yield_rtp(DWORD mcs);
		bool execute_rtp();
		bool execute_sep();
		bool exist(fastdelegate::FastDelegate<void* ()>* t, bool realtime);
		bool exist(bool realtime);
		void exitworkers();
		u32 has_tasks_flag();
		volatile u32 has_tasks_flag_ptr();
		u32 has_tasks_unsafe();
		u32 has_tasks_unsafe_rtp();
		u32 overflows();
		bool remove(fastdelegate::FastDelegate<void* ()>* t, bool realtime);
		bool remove(bool realtime);
		bool remove_func(fastdelegate::FastDelegate<void* ()>* t, bool realtime);
		void signal();
		void spawnworkers();
		void wait_signal(semaphore* signal);
		void wait_signal_impl(void* handle_);
		void wait_var(s32* flag, int flag_value);
		void wait_var(volatile s32* flag, int flag_value, DWORD optional_yield_ms);
		void wait_var(u32* flag, int flag_value);
		void wait_var(volatile u32* flag, int flag_value, DWORD optional_yield_ms);

		inline void worker(void*)
		{
			while (!exit_flag)
			{
				++num_waiters;
				tasks.wait();
				--num_waiters;
				do
				{
					execute_all_nrm();
					while (!(queue_n.counter + queue_r.counter))
					{
						fastdelegate::FastDelegate<void* ()> e;
						access_s.lock();
						if (!queue_s.read(&e))
						{
							access_s.unlock();
							break;
						}
						access_s.unlock();
						if (e)
							e();
					}
				} while (queue_n.counter + queue_r.counter);
			}
			++exit_counter;
		}

		inline volatile int workinprogress() { return inprogress; }
	};
}

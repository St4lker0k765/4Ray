#pragma once

namespace streaming
{
	class UCORE_API wi
	{
	public:
		str_shared fn;
		gtl::intrusive_ptr<vfs::ireader> file;
		u32 file_usize = 0;

		wi(const str_shared& name);
		wi(const wi& other);
		virtual ~wi();
		wi& operator=(const wi& other);

		virtual void _download();
		virtual void _decompress();
		virtual int need_ooo_process();
		virtual void process();
		virtual void commit();

		void _decompress_buf(u8* dst, u32 dst_size);
	};
	static_assert(sizeof(wi) == 32, "streaming::wi must be 32 bytes");

	class UCORE_API wi_callback : public wi
	{
	public:
		typedef fastdelegate::FastDelegate<void(const gtl::intrusive_ptr<vfs::ireader>&, const char*)> callback_t;
		callback_t cb;

		wi_callback(const str_shared& name, callback_t& callback);
		virtual ~wi_callback() override;
		virtual void commit() override;
	};

	template <typename T>
	struct async_queue
	{
		threading::semaphore semaphore;
		threading::mutex access;
		u_vector<T, allocator_t, u16> queue_hi;
		u_vector<T, allocator_t, u16> queue_lo;

		async_queue() : access("streaming_queue") {}

		void push_hi(T item)
		{
			access.lock();
			queue_hi.push_back(item);
			access.unlock();
			semaphore.signal();
		}

		void push_lo(T item)
		{
			access.lock();
			queue_lo.push_back(item);
			access.unlock();
			semaphore.signal();
		}

		T pop(volatile int* inprogress)
		{
			semaphore.wait();
			_InterlockedIncrement(reinterpret_cast<volatile long*>(inprogress));
			access.lock();
			T item = nullptr;
			if (!queue_hi.empty())
			{
				item = queue_hi[0];
				queue_hi.erase(0);
			}
			else if (!queue_lo.empty())
			{
				item = queue_lo[0];
				queue_lo.erase(0);
			}
			access.unlock();
			return item;
		}

		bool empty()
		{
			access.lock();
			const bool res = queue_hi.empty() && queue_lo.empty();
			access.unlock();
			return res;
		}
	};
	static_assert(sizeof(async_queue<wi*>) == 120, "streaming::async_queue must be 120 bytes");

	class UCORE_API server
	{
		void thread_download(void* arg);
		void thread_decompress(void* arg);
		void thread_process(void* arg);

	public:
		async_queue<wi*> task_download;
		async_queue<wi*> task_decompress;
		async_queue<wi*> task_process;
		threading::mutex _commit_access;
		u_vector<wi*, allocator_t, u16> _commit;
		volatile int inprogress = 0;
		volatile bool exit = false;
		volatile int exit_counter = 0;

		server();
		~server();

		void initialize();
		void destroy();
		void add(wi* item);
		void add_hi(wi* item);
		int commit(int count);
		bool empty();
	};
	static_assert(sizeof(server) == 456, "streaming::server must be 456 bytes");
}

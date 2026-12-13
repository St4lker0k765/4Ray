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
		virtual void process();
		virtual int need_ooo_process();
		virtual void commit();

		void _decompress_buf(u8* dst, u32 dst_size);
	};
	static_assert(sizeof(wi) == 32, "streaming::wi must be 32 bytes");

	template <typename T>
	struct async_queue
	{
		threading::semaphore semaphore;
		threading::mutex access;
		u_vector<T, allocator_t, u16> queue_hi;
		u_vector<T, allocator_t, u16> queue_lo;
	};
	static_assert(sizeof(async_queue<wi*>) == 120, "streaming::async_queue must be 120 bytes");

	class UCORE_API server
	{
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

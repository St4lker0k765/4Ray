#include "stdafx.h"
#include "vfs.h"
#include "vfs_buffered_io.h"
#include "u_compressor.h"
#include <io.h>

namespace vfs
{
	class UCORE_API package_cache
	{
	public:
		struct item
		{
			LARGE_INTEGER file_ptr{};
			s64 time = 0;
			void* file_hdl = nullptr;
			str_shared name_orig;
			str_shared name_dest;
			u32 crc = 0;
			u32 size_orig = 0;
			u32 size_dest = 0;
			u32 size_compr = 0;
			epackage_format format = epackage_format_uncompressed;
			fastdelegate::FastDelegate1<const char*, gtl::intrusive_ptr<vfs::ireader>> on_reading;

			void init(const str_shared& nm, epackage_format fmt)
			{
				name_orig = nm;
				format = fmt;
			}
		};

		struct worker
		{
			uintptr_t thread_hdl = 0;
			item* volatile task = nullptr;
			package_cache* owner = nullptr;
			HANDLE file_hdl = INVALID_HANDLE_VALUE;

			void run();
			void compress(item* i);
		};
		static_assert(sizeof(worker) == 32, "vfs::package_cache::worker must be 32 bytes");

	protected:
		threading::semaphore _counter;
		u_vector32<item*, allocator_t, u32> _tasks_queue;
		threading::spin_lock _tasks_lock;
		u_vector<worker*, allocator_t, u16> _workers;
		volatile long _task_count = 0;
		volatile long _task_processed = 0;
		volatile long _worker_count = 0;
		threading::spin_lock _items_lock;
		u_vector32<item*, allocator_t, u32> _items;
		segregated_storage<item, 16384, threading::spin_lock> _items_pool;

	public:
		package_cache() = default;
		package_cache(u32, const char*, u32);
		~package_cache();

		void add(
			const str_shared& nm,
			const str_shared& dst_nm,
			epackage_format fmt,
			bool no_compress,
			fastdelegate::FastDelegate1<const char*, gtl::intrusive_ptr<vfs::ireader>> on_reading);
		item* find(const str_shared& nm, epackage_format fmt);
		void cancel();
	};
}

void vfs::package_cache::worker::run()
{
	while (true)
	{
		owner->_counter.wait();
		owner->_tasks_lock.lock();
		if (owner->_tasks_queue.empty())
		{
			owner->_tasks_lock.unlock();
			break;
		}
		item* task = owner->_tasks_queue.back();
		owner->_tasks_queue.pop_back();
		owner->_tasks_lock.unlock();

		compress(task);
		_InterlockedIncrement(&owner->_task_processed);
	}
}

void vfs::package_cache::worker::compress(item* i)
{
	R_ASSERT(i->size_orig == vfs::file_size_os(i->name_orig.c_str()));

	u32 crc = 0;
	u32 size_dest = 0;
	u32 size_compr = 0;

	if (i->size_orig)
	{
		R_ASSERT(SetFilePointerEx(file_hdl, {}, &i->file_ptr, FILE_CURRENT));

		gtl::intrusive_ptr<vfs::ireader> reader;
		if (i->on_reading)
			reader = i->on_reading(i->name_orig.c_str());

		u32 init = static_cast<u32>(-1);
		if (reader)
		{
			reader->rewind();
			size_dest = reader->length();
			size_compr = size_dest;

			u_vector<u8> buf(65536);
			u32 remaining = size_dest;
			while (remaining > 0)
			{
				const u32 chunk = std::min<u32>(remaining, static_cast<u32>(buf.size()));
				reader->r(buf.data(), static_cast<int>(chunk));
				init = static_cast<u32>(compression::crc32_inc(buf.data(), chunk, init));
				DWORD written = 0;
				R_ASSERT(WriteFile(file_hdl, buf.data(), chunk, &written, nullptr) && chunk == written);
				remaining -= chunk;
			}
			crc = ~init;
		}
		else
		{
			vfs::sb_file sf(i->name_orig, 65536, nullptr, 0);
			R_ASSERT(sf.length() == i->size_orig);
			size_dest = sf.length();
			size_compr = size_dest;

			u_vector<u8> buf(65536);
			u32 remaining = size_dest;
			while (remaining > 0)
			{
				const u32 chunk = std::min<u32>(remaining, static_cast<u32>(buf.size()));
				sf.read(buf.data(), chunk);
				init = static_cast<u32>(compression::crc32_inc(buf.data(), chunk, init));
				DWORD written = 0;
				R_ASSERT(WriteFile(file_hdl, buf.data(), chunk, &written, nullptr) && chunk == written);
				remaining -= chunk;
			}
			crc = ~init;
		}
		R_ASSERT(crc);
	}

	i->size_dest = size_dest;
	i->crc = crc;
	i->file_hdl = file_hdl;
	i->size_compr = size_compr;
}

vfs::package_cache::package_cache(u32, const char*, u32)
{
}

vfs::package_cache::~package_cache()
{
	R_ASSERT(_task_count == _task_processed);

	for (size_t i = 0; i < _workers.size(); ++i)
		_counter.signal();

	R_ASSERT(_tasks_queue.empty());

	for (item* it : _items)
		delete it;
	_items.clear();
}

void vfs::package_cache::add(
	const str_shared& nm,
	const str_shared& dst_nm,
	epackage_format fmt,
	bool no_compress,
	fastdelegate::FastDelegate1<const char*, gtl::intrusive_ptr<vfs::ireader>> on_reading)
{
	_finddata64i32_t fd{};
	const intptr_t h = _findfirst64i32(nm.c_str(), &fd);
	R_ASSERT2(h != -1, nm.c_str());

	_items_lock.lock();
	auto cmp = [](const item* a, const item* b) {
		if (a->format != b->format)
			return a->format < b->format;
		return a->name_orig.c_str() < b->name_orig.c_str();
	};

	item key{};
	key.init(nm, fmt);
	auto it = std::lower_bound(_items.begin(), _items.end(), &key, cmp);

	item* target = nullptr;
	if (it != _items.end() && (*it)->name_orig == nm && (*it)->format == fmt)
	{
		target = *it;
		if (target->size_orig == fd.size && target->time == fd.time_write)
		{
			_items_lock.unlock();
			_findclose(h);
			return;
		}
	}
	else
	{
		target = new item();
		target->init(nm, fmt);
		_items.insert(it, target);
	}

	_InterlockedIncrement(&_task_count);

	const bool skip_compress = no_compress || vfs::test_package_permanent(dst_nm.c_str());
	target->size_compr = skip_compress ? 0 : static_cast<u32>(-1);
	target->size_orig = fd.size;
	target->size_dest = static_cast<u32>(-1);
	target->time = fd.time_write;
	target->name_dest = dst_nm;
	target->on_reading = on_reading;

	_tasks_lock.lock();
	_tasks_queue.push_back(target);
	_counter.signal();
	_tasks_lock.unlock();

	_items_lock.unlock();
	_findclose(h);
}

vfs::package_cache::item* vfs::package_cache::find(const str_shared& nm, epackage_format fmt)
{
	_items_lock.lock();
	item key{};
	key.init(nm, fmt);

	auto cmp = [](const item* a, const item* b) {
		if (a->format != b->format)
			return a->format < b->format;
		return a->name_orig.c_str() < b->name_orig.c_str();
	};

	auto it = std::lower_bound(_items.begin(), _items.end(), &key, cmp);
	R_ASSERT(it != _items.end() && (*it)->format == fmt && (*it)->name_orig == nm);
	item* result = *it;
	_items_lock.unlock();
	return result;
}

void vfs::package_cache::cancel()
{
	_tasks_lock.lock();
	_InterlockedExchangeAdd(&_task_count, -static_cast<long>(_tasks_queue.size()));
	_tasks_queue.clear();
	_tasks_lock.unlock();

	while (_task_processed < _task_count)
		threading::yield(10);
}

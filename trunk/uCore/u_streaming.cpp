#include "stdafx.h"
#include "u_streaming.h"

streaming::wi::wi(const str_shared& name) : fn(name), file_usize(0) {}
streaming::wi::wi(const wi& other) = default;
streaming::wi::~wi() = default;
streaming::wi& streaming::wi::operator=(const wi& other) = default;

void streaming::wi::_download()
{
	auto raw = vfs::ropen_raw(fn.c_str());
	if (raw.first && raw.first->data())
	{
		// Pre-touch memory-mapped pages so IO happens on the download thread.
		const u8* ptr = static_cast<const u8*>(raw.first->data());
		volatile u8 sink = 0;
		for (u32 off = 0; off < raw.first->length(); off += 3072)
			sink ^= ptr[off];
		(void)sink;
	}
	file = raw.first;
	file_usize = raw.second;
}

void streaming::wi::_decompress_buf(u8* dst, u32 dst_size)
{
	R_ASSERT(compression::decompress::lz4_stream(
		static_cast<const char*>(file->data()),
		reinterpret_cast<char*>(dst),
		static_cast<int>(file->length()),
		static_cast<int>(dst_size)));
}

void streaming::wi::_decompress()
{
	if (file_usize)
	{
		R_ASSERT(file.get() != nullptr);
		u8* dst = static_cast<u8*>(memory().main_realloc(nullptr, file_usize, 1, "u8", false));
		_decompress_buf(dst, file_usize);
		vfs::autofree_reader* reader = new vfs::autofree_reader(dst, static_cast<int>(file_usize), 0);
		file = reader;
	}
}

int streaming::wi::need_ooo_process() { return 0; }
void streaming::wi::process() {}
void streaming::wi::commit() {}

streaming::wi_callback::wi_callback(const str_shared& name, callback_t& callback)
	: wi(name), cb(callback)
{
}

streaming::wi_callback::~wi_callback() = default;

void streaming::wi_callback::commit()
{
	if (!cb.empty())
		cb(file, fn.c_str());
}

void streaming::server::thread_download(void* /*arg*/)
{
	for (wi* item = task_download.pop(&inprogress); item; item = task_download.pop(&inprogress))
	{
		item->_download();
		task_decompress.push_hi(item);
		_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	}
	task_decompress.push_lo(nullptr);
	_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	_InterlockedIncrement(reinterpret_cast<volatile long*>(&exit_counter));
}

void streaming::server::thread_decompress(void* /*arg*/)
{
	for (wi* item = task_decompress.pop(&inprogress); item; item = task_decompress.pop(&inprogress))
	{
		item->_decompress();
		if (item->need_ooo_process())
		{
			task_process.push_hi(item);
		}
		else
		{
			item->process();
			_commit_access.lock();
			_commit.push_back(item);
			_commit_access.unlock();
		}
		_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	}
	task_process.push_lo(nullptr);
	_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	_InterlockedIncrement(reinterpret_cast<volatile long*>(&exit_counter));
}

void streaming::server::thread_process(void* /*arg*/)
{
	for (wi* item = task_process.pop(&inprogress); item; item = task_process.pop(&inprogress))
	{
		item->process();
		_commit_access.lock();
		_commit.push_back(item);
		_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
		_commit_access.unlock();
	}
	_InterlockedDecrement(reinterpret_cast<volatile long*>(&inprogress));
	_InterlockedIncrement(reinterpret_cast<volatile long*>(&exit_counter));
}

streaming::server::server() : _commit_access("streaming_commit") {}
streaming::server::~server() {}

void streaming::server::initialize()
{
	exit = false;
	exit_counter = 0;
	threading::spawn(-1, fastdelegate::FastDelegate<void(void*)>(this, &server::thread_download), "IO-download", 0x10000u, nullptr);
	threading::spawn(-1, fastdelegate::FastDelegate<void(void*)>(this, &server::thread_decompress), "IO-decompress", 0x10000u, nullptr);
	threading::spawn(-1, fastdelegate::FastDelegate<void(void*)>(this, &server::thread_process), "IO-process", 0x10000u, nullptr);
}

void streaming::server::destroy()
{
	exit_counter = 0;
	exit = true;
	task_download.push_lo(nullptr);
	while (exit_counter != 3)
		threading::yield(1u);
	commit(0x7FFF);
}

void streaming::server::add(wi* item)
{
	task_download.push_lo(item);
}

void streaming::server::add_hi(wi* item)
{
	task_download.push_hi(item);
}

int streaming::server::commit(int amount)
{
	const int third = static_cast<int>(_commit.size() / 3);
	int count = amount > third ? amount : third;
	if (count <= 0)
		return 0;

	int remaining = 0;
	while (count > 0)
	{
		_commit_access.lock();
		if (_commit.empty())
		{
			_commit_access.unlock();
			return 0;
		}
		remaining = static_cast<int>(_commit.size()) - 1;
		wi* item = _commit[0];
		_commit.erase(0);
		_commit_access.unlock();

		if (item)
		{
			item->commit();
			delete item;
		}
		--count;
	}
	return remaining;
}

bool streaming::server::empty()
{
	if (inprogress != 0)
		return false;
	if (!task_download.empty() || !task_decompress.empty() || !task_process.empty())
		return false;
	_commit_access.lock();
	const bool res = _commit.empty();
	_commit_access.unlock();
	return res;
}

#include "stdafx.h"
#include "vfs.h"

namespace vfs
{
	static volatile long rcount = 0;
	UCORE_API volatile long rtime = 0;
	static int wcount = 0;
}

vfs::ireader* vfs::ropen_os(vfs::ireader* result, char* fn)
{
	vfs::check_file_name(fn);

	if (core.is_io_log())
		rlog("io_log: '%s'", fn);

	LARGE_INTEGER start_pc{};
	QueryPerformanceCounter(&start_pc);
	_InterlockedIncrement(&vfs::rcount);

	vfs::ireader* out = nullptr;
	string_path osname{};
	if (vfs::exists_os_impl(&osname, fn, 1, nullptr))
	{
		vfs::x_reader xr;
		if (xr.open(osname, 1))
		{
			const u32 sz = static_cast<u32>(xr.size());
			u8* buf = nullptr;
			if (sz > 0)
			{
				buf = static_cast<u8*>(u_allocator::alloc(sz));
				if (!buf)
					vfs::critical_io_error(osname, "buf != nullptr", __FILE__, __FUNCTION__, __LINE__);
				if (!xr.read(buf, sz))
					vfs::critical_io_error(osname, "xr.read(buf, sz)", __FILE__, __FUNCTION__, __LINE__);
			}
			xr.close();

			out = result ? result : new vfs::ireader();
			out->init(buf, sz, 0, 0);
		}
	}

	LARGE_INTEGER end_pc{};
	QueryPerformanceCounter(&end_pc);
	if (platform.qpc.per_second)
	{
		const long elapsed_ms = static_cast<long>(1000 * (end_pc.QuadPart - start_pc.QuadPart) / platform.qpc.per_second);
		_InterlockedExchangeAdd(&vfs::rtime, elapsed_ms);
	}

	return out;
}

gtl::intrusive_ptr<vfs::ireader> vfs::ropen_os(const char* fn)
{
	return vfs::ropen_os(nullptr, const_cast<char*>(fn));
}

gtl::intrusive_ptr<vfs::ireader> vfs::ropen(const char* fn)
{
	return vfs::ropen(nullptr, fn);
}

vfs::ireader* vfs::ropen(vfs::ireader* result, const char* fn)
{
	vfs::ireader* opened = vfs::ropen_os(result, const_cast<char*>(fn));
	if (opened)
		vfs::trace.file(fn);
	return opened;
}

vfs::iwriter* vfs::wopen_os(vfs::iwriter* result, const char* fn)
{
	++vfs::wcount;
	(void)result;

	auto* writer = new vfs::file_writer(fn);
	if (!writer->valid())
	{
		delete writer;
		return nullptr;
	}
	return writer;
}

vfs::iwriter* vfs::wopen_safe(vfs::iwriter* result, const char* fn, const int /*__formal*/)
{
	return vfs::wopen_os(result, fn);
}

gtl::intrusive_ptr<vfs::iwriter> vfs::wopen_os(const char* fn)
{
	return vfs::wopen_os(nullptr, fn);
}

vfs::iwriter* vfs::wopen_os_buf(vfs::iwriter* result, const char* fn, u32 /*buf_size*/)
{
	return vfs::wopen_os(result, fn);
}

gtl::intrusive_ptr<vfs::iwriter> vfs::wopen_os_buf(const char* fn, u32 buf_size)
{
	return vfs::wopen_os_buf(nullptr, fn, buf_size);
}

gtl::intrusive_ptr<vfs::iwriter> vfs::wopen_ex(const char* fn)
{
	return reinterpret_cast<vfs::iwriter*>(vfs::wopen_ex(static_cast<intrusive_base*>(nullptr), fn));
}

intrusive_base* vfs::wopen_ex(intrusive_base* result, const char* fn)
{
	string_path err_msg{};
	sz_cpy(err_msg, sizeof(err_msg), "Can't write '");
	sz_cat(err_msg, sizeof(err_msg), fn);
	sz_cat(err_msg, sizeof(err_msg), "'!\n\nPlease remove the write protection!");

	vfs::iwriter* w = nullptr;
	do
	{
		w = vfs::wopen_os(nullptr, fn);
	} while (!w && MessageBoxA(nullptr, err_msg, "Error", MB_RETRYCANCEL | MB_ICONERROR) == IDRETRY);

	(void)result;
	return reinterpret_cast<intrusive_base*>(w);
}

pair<gtl::intrusive_ptr<vfs::ireader>, u32> vfs::ropen_raw(const char* fn)
{
	pair<gtl::intrusive_ptr<vfs::ireader>, u32> res;
	res.second = 0;
	if (!fn || !fn[0])
		return res;
	// Try OS file first (uncompressed).
	res.first = vfs::ropen_os(fn);
	if (res.first)
	{
		vfs::trace.file(fn);
		return res;
	}
	// Fallback to mounted package (possibly LZ4-compressed).
	if (vfs::registry_exists())
	{
		u32 usize = 0;
		vfs::ireader* r = vfs::ropen_package(nullptr, nullptr, fn, true, &usize);
		if (r)
		{
			res.first = r;
			res.second = usize;
			vfs::trace.file(fn);
		}
	}
	return res;
}

vfs::ireader* vfs::ropen_raw(vfs::ireader* result, char* fn)
{
	vfs::ireader* opened = vfs::ropen_os(result, fn);
	if (opened)
		vfs::trace.file(fn);
	return opened;
}

void vfs::rbuffered_os(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb)
{
	if (!cb || !(*cb))
		return;

	vfs::ireader reader_storage;
	vfs::ireader* r = vfs::ropen_os(&reader_storage, const_cast<char*>(fn));
	if (r && r->data())
	{
		(*cb)(const_cast<void*>(r->data()), r->length());
	}
}

void vfs::rbuffered(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb)
{
	vfs::check_file_name(const_cast<char*>(fn));
	R_ASSERT(cb && (*cb));

	vfs::trace.file(fn);
	if (core.is_io_log())
		rlog("io_log: '%s'", fn);

	LARGE_INTEGER start_pc{};
	QueryPerformanceCounter(&start_pc);
	_InterlockedIncrement(&vfs::rcount);

	vfs::rbuffered_os(fn, cb);

	LARGE_INTEGER end_pc{};
	QueryPerformanceCounter(&end_pc);
	if (platform.qpc.per_second)
	{
		const long elapsed_ms = static_cast<long>(1000 * (end_pc.QuadPart - start_pc.QuadPart) / platform.qpc.per_second);
		_InterlockedExchangeAdd(&vfs::rtime, elapsed_ms);
	}
}

void vfs::rbuffered(const char* fn, fastdelegate::FastDelegate<bool (void*&, u64)> cb)
{
	if (!cb)
		return;

	string_path osname{};
	if (!vfs::exists_os_impl(&osname, fn, 1, nullptr))
		return;

	vfs::x_reader xr;
	if (!xr.open(osname, 1))
		return;

	const u64 total = static_cast<u64>(xr.size());
	constexpr u64 CHUNK = 1024ull * 1024ull; // 1 MB chunks
	const u64 buf_sz = (total < CHUNK) ? total : CHUNK;
	if (buf_sz == 0)
	{
		xr.close();
		return;
	}

	void* buf = memory().xmem_realloc(nullptr, static_cast<u32>(buf_sz), 16u, "rbuffered");
	u64 rem = total;
	while (rem > 0)
	{
		const u32 to_read = static_cast<u32>(rem < CHUNK ? rem : CHUNK);
		if (!xr.read(buf, to_read))
			break;
		void* ptr = buf;
		if (!cb(ptr, to_read))
			break;
		rem -= to_read;
	}
	memory().xmem_realloc(reinterpret_cast<char*>(buf), 0, 0, "rbuffered");
	xr.close();
}

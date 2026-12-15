#include "stdafx.h"
#include "vfs.h"
#include "vfs_buffered_io.h"

namespace
{
	constexpr u32 BLKALIGN = 2048;
	threading::mutex s_buffered_vfs_lock("vfs_buffered_lock");

	vfs::x_reader* rblock_init(const char* fn, u32* f_offset, u32* f_size, int /*not_packaged*/)
	{
		vfs::trace.file(fn);
		R_ASSERT(f_offset && f_size);
		*f_offset = 0;
		*f_size = 0;

		string_path osname{};
		if (!vfs::exists_os_impl(&osname, fn, 1, nullptr))
			return nullptr;

		auto* xr = new vfs::x_reader();
		if (!xr->open(osname, 1))
		{
			delete xr;
			return nullptr;
		}

		*f_offset = 0;
		*f_size = static_cast<u32>(xr->size());
		return xr;
	}

	void rblock(
		vfs::x_reader* handle,
		u32 f_size,
		void* buffer,
		u32 buffer_size,
		u32 g_begin_a,
		s32 g_end_a,
		u32 f_offset,
		int /*not_packaged*/,
		const char* dbg_info)
	{
		R_ASSERT(handle);
		if (core.is_io_log())
			rlog("io_log: '%s'", dbg_info);

		const s32 file_end = static_cast<s32>(f_size + f_offset);
		const s32 clamped_end = std::min(g_end_a, file_end);
		const s32 size = clamped_end - static_cast<s32>(g_begin_a);
		R_ASSERT(size >= 0);

		const u32 rsize = std::min(buffer_size, static_cast<u32>(size));
		s_buffered_vfs_lock.lock();
		R_ASSERT(f_offset == 0);
		if (!handle->seek(static_cast<int>(g_begin_a)))
			vfs::critical_io_error(dbg_info, "xr->seek(g_begin_a)", __FILE__, __FUNCTION__, __LINE__);
		if (!handle->read(buffer, rsize))
			vfs::critical_io_error(dbg_info, "xr->read(buffer, rsize)", __FILE__, __FUNCTION__, __LINE__);
		s_buffered_vfs_lock.unlock();
	}
}

vfs::sb_file::sb_file(const str_shared& fname, u32 bufsize, void* buf, int not_packaged)
	: base_buffered_file(fname), _not_packaged(not_packaged)
{
	R_ASSERT(bufsize && (bufsize % BLKALIGN) == 0);

	buffer_mine = (buf == nullptr) ? 1 : 0;
	if (!buf)
		buf = reinterpret_cast<u8*>(memory().xmem_realloc(nullptr, bufsize, 0x80u, "file-buffer"));

	buffer = static_cast<u8*>(buf);
	R_ASSERT(buffer);

	buffer_size = bufsize;
	offset = 0;
	w_offset = 0x7FFFFFFF;
	handle = rblock_init(fn.c_str(), &f_offset, &f_size, _not_packaged);
	if (!handle)
		debug::fail("handle", "file not found", fn.c_str(), __FILE__, __FUNCTION__, __LINE__);

	IO();
}

vfs::sb_file::~sb_file()
{
	if (buffer_mine && buffer)
	{
		memory().xmem_realloc(reinterpret_cast<char*>(buffer), 0, 0, "file-buffer");
		buffer = nullptr;
	}

	if (auto* xr = static_cast<vfs::x_reader*>(handle))
	{
		xr->close();
		delete xr;
		handle = nullptr;
	}
}

void vfs::sb_file::IO()
{
	R_ASSERT((offset < w_offset) || (offset >= (w_offset + buffer_size)));

	const u32 g_begin_a = (f_offset + offset) & ~(BLKALIGN - 1);
	const u32 g_end_a = buffer_size + g_begin_a;
	w_offset = g_begin_a - f_offset;

	rblock(
		static_cast<vfs::x_reader*>(handle),
		f_size,
		buffer,
		buffer_size,
		g_begin_a,
		static_cast<s32>(g_end_a),
		f_offset,
		_not_packaged,
		fn.c_str());
}

void vfs::sb_file::read(void* const dest, u32 size)
{
	R_ASSERT(dest && size);
	R_ASSERT((offset + size) <= f_size);

	auto* dst = static_cast<u8*>(dest);
	u32 remaining = size;
	while (remaining > 0)
	{
		u32 buf_off = offset - w_offset;
		if (buf_off >= buffer_size)
		{
			IO();
			buf_off = offset - w_offset;
		}

		const u32 chunk = std::min(remaining, buffer_size - buf_off);
		std::memcpy(dst, buffer + buf_off, chunk);
		offset += chunk;
		dst += chunk;
		remaining -= chunk;
	}
}

void vfs::db_file::IO()
{
	if (!db_handle || f_size == 0)
		return;
	const u32 aligned = offset & ~(BLKALIGN - 1u);
	w_offset = aligned;
	rblock(
		static_cast<vfs::x_reader*>(db_handle),
		f_size,
		buffer,
		buffer_size,
		aligned,
		static_cast<s32>(aligned + buffer_size),
		f_offset,
		_not_packaged,
		fn.c_str());
	_io_finished = 1;
}

vfs::db_file::db_file(const str_shared& fname, u32 bufsize, int not_packaged)
	: base_buffered_file(fname), _not_packaged(not_packaged)
{
	R_ASSERT(bufsize && (bufsize % BLKALIGN) == 0);
	buffer_size = bufsize;
	buffer = reinterpret_cast<u8*>(memory().xmem_realloc(nullptr, bufsize, 0x80u, "file-buffer"));
	pf_buffer = reinterpret_cast<u8*>(memory().xmem_realloc(nullptr, bufsize, 0x80u, "file-buffer"));
	offset = 0;
	w_offset = 0x7FFFFFFF;
	db_handle = rblock_init(fn.c_str(), &f_offset, &f_size, _not_packaged);
	handle = db_handle;
	if (db_handle)
		IO();
}

vfs::db_file::~db_file()
{
	while (pf_pending)
		threading::yield(1u);
	if (buffer)
	{
		memory().xmem_realloc(reinterpret_cast<char*>(buffer), 0, 0x80u, "file-buffer");
		buffer = nullptr;
	}
	if (pf_buffer)
	{
		memory().xmem_realloc(reinterpret_cast<char*>(pf_buffer), 0, 0x80u, "file-buffer");
		pf_buffer = nullptr;
	}
	if (auto* xr = static_cast<vfs::x_reader*>(db_handle))
	{
		xr->close();
		delete xr;
		db_handle = nullptr;
		handle = nullptr;
	}
}

void vfs::db_file::advance(u32 size)
{
	seek(offset + size);
}

void vfs::db_file::read(void* const dest, u32 size)
{
	if (!size || !db_handle)
		return;
	R_ASSERT(offset + size <= f_size);
	u8* dst = static_cast<u8*>(dest);
	u32 remaining = size;
	while (remaining > 0)
	{
		if (offset < w_offset || offset >= w_offset + buffer_size)
			IO();
		const u32 buf_off = offset - w_offset;
		const u32 chunk = std::min(remaining, buffer_size - buf_off);
		std::memcpy(dst, buffer + buf_off, chunk);
		offset += chunk;
		dst += chunk;
		remaining -= chunk;
	}
}

void vfs::db_file::seek(u32 offset_from_the_beginning)
{
	R_ASSERT(offset_from_the_beginning <= f_size);
	offset = offset_from_the_beginning;
}

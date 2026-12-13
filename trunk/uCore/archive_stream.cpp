#include "stdafx.h"
#include "archive_stream.h"

archive_stream_impl* archive_stream_impl::create(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable)
{
	archive_stream_impl* obj = u_new<archive_stream_impl>();
	obj->read_begin(data, reader, stable);
	return obj;
}

archive_stream_impl* archive_stream_impl::create(vfs::iwriter* w, u8 modes, archive_stable* stable)
{
	archive_stream_impl* obj = u_new<archive_stream_impl>();
	obj->_modes.flags = modes;
	obj->write_begin(w, stable);
	return obj;
}

archive_stream_impl* archive_stream_impl::create(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& parent, u64 fl, const char* key)
{
	archive_stream_impl* obj = u_new<archive_stream_impl>();
	obj->read_begin(arch_chunk_idx, reader, parent, fl, key);
	return obj;
}

archive_stream_impl* archive_stream_impl::create(u32 arch_chunk_idx, vfs::iwriter* w, archive& parent, u64 fl, const char* key)
{
	archive_stream_impl* obj = u_new<archive_stream_impl>();
	obj->write_begin(arch_chunk_idx, w, parent, fl, key);
	return obj;
}

void archive_stream_impl::destroy_me()
{
	archive_stream_impl* self = this;
	u_delete(self);
}

ARCHIVE_PTR create_archive_stream(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable)
{
	return archive_stream_impl::create(data, reader, stable);
}

ARCHIVE_PTR create_archive_stream(vfs::iwriter* w, u8 modes, archive_stable* stable)
{
	return archive_stream_impl::create(w, modes, stable);
}

ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& parent, u64 fl, const char* key)
{
	return archive_stream_impl::create(arch_chunk_idx, reader, parent, fl, key);
}

ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, vfs::iwriter* w, archive& parent, u64 fl, const char* key)
{
	return archive_stream_impl::create(arch_chunk_idx, w, parent, fl, key);
}

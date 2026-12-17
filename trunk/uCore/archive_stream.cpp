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

intrusive_base_pool::intrusive_base_pool() = default;
void* intrusive_base_pool::operator new(size_t size)
{
	return memory().main_realloc(nullptr, size, 8, "C++ new", false);
}

void* intrusive_base_pool::operator new(size_t size, std::align_val_t align)
{
	return memory().main_realloc(nullptr, size, static_cast<u64>(align), "C++ new", false);
}

void intrusive_base_pool::operator delete(void* ptr)
{
	if (ptr)
		memory().main_realloc(ptr, 0, 4, "C++ delete", false);
}

void intrusive_base_pool::operator delete(void* ptr, std::align_val_t) noexcept
{
	if (ptr)
		memory().main_realloc(ptr, 0, 4, "C++ delete", false);
}

intrusive_base_pool::~intrusive_base_pool() = default;

archive_manager* archive_manager::instance = nullptr;
archive_manager::~archive_manager() = default;

archive::archive() = default;
archive::~archive() = default;
void archive::destroy_me()
{
	delete this;
}

void* create_archive_array_stream(u32 size)
{
	return memory().main_realloc(nullptr, size, 0, "archive_array_stream", false);
}

void destroy_archive_array_stream(void* ptr, u32 /*size*/)
{
	if (ptr)
		memory().main_realloc(ptr, 0, 0, "archive_array_stream", false);
}

ARCHIVE_PTR create_archive_stream(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable)
{
	return archive_stream_impl::create(data, reader, stable);
}

UCORE_API ARCHIVE_PTR create_archive_stream(const gtl::intrusive_ptr<vfs::ireader>& data, const vfs::reader_base& reader, archive_stable* stable)
{
	return archive_stream_impl::create(const_cast<vfs::ireader*>(data.get()), reader, stable);
}

ARCHIVE_PTR create_archive_stream(vfs::iwriter* w, u8 modes, archive_stable* stable)
{
	return archive_stream_impl::create(w, modes, stable);
}

UCORE_API ARCHIVE_PTR create_archive_stream(const gtl::intrusive_ptr<vfs::iwriter>& w, u8 modes, archive_stable* stable)
{
	return archive_stream_impl::create(const_cast<vfs::iwriter*>(w.get()), modes, stable);
}

ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& parent, u64 fl, const char* key)
{
	return archive_stream_impl::create(arch_chunk_idx, reader, parent, fl, key);
}

ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, vfs::iwriter* w, archive& parent, u64 fl, const char* key)
{
	return archive_stream_impl::create(arch_chunk_idx, w, parent, fl, key);
}

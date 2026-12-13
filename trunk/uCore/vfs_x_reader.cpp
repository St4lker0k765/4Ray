#include "stdafx.h"
#include "vfs_x_reader.h"
#include <errno.h>
#include <fcntl.h>

vfs::x_reader::x_reader()
{
	_h = -1;
	_pos = 0;
	_size = 0;
	_dbg_path = "";
}

vfs::x_reader::x_reader(const vfs::x_reader* other)
{
	R_ASSERT(other);
	_h = other->_h;
	_pos = other->_pos;
	_size = other->_size;
	_dbg_path = other->_dbg_path;
}

vfs::x_reader::~x_reader()
{
	close();
}

void vfs::x_reader::clear()
{
	_h = -1;
	_pos = 0;
	_size = 0;
	_dbg_path = "";
}

void vfs::x_reader::close()
{
	if (_h != -1)
	{
		_close(_h);
		_h = -1;
		_pos = 0;
		_size = 0;
		_dbg_path = "";
	}
}

bool vfs::x_reader::downloading()
{
	return status() == static_cast<u64>(x_status::downloading);
}

bool vfs::x_reader::invalid()
{
	return _h == -1;
}

u64 vfs::x_reader::open(const char* path, const int sequential)
{
	R_ASSERT(!opened());
	R_ASSERT(path && *path);

	const int flags = _O_RDONLY | _O_BINARY | (sequential ? _O_SEQUENTIAL : 0);
	_h = _open(path, flags);
	if (_h == -1)
	{
		// Brief retry in case another handle is releasing the file
		threading::yield(10);
		_h = _open(path, flags);
	}

	if (_h == -1)
	{
		rlog("_open error '%d' for '%s'", errno, path);
		return 0;
	}

	const long len = _filelength(_h);
	if (len < 0)
	{
		close();
		return 0;
	}

	_size = static_cast<u32>(len);
	_pos = 0;
	_dbg_path = path;
	return 1;
}

bool vfs::x_reader::opened()
{
	return _h != -1;
}

bool vfs::x_reader::read(void* dest, u32 size)
{
	R_ASSERT(opened());

	if (static_cast<u64>(_pos) + static_cast<u64>(size) > static_cast<u64>(_size))
	{
		rlog("_pos = %u, size = %u, _size = %u", _pos, size, _size);
		const char* file_name = _dbg_path.size() ? _dbg_path.c_str() : "unknown file";
		debug::fatal("!!error reading '%s'", file_name);
	}
	R_ASSERT2(dest, _dbg_path.size() ? _dbg_path.c_str() : "unknown file");

	const int bytes_read = _read(_h, dest, size);
	if (bytes_read >= 0)
		_pos += static_cast<u32>(bytes_read);

	R_ASSERT(bytes_read == static_cast<int>(size));
	return bytes_read == static_cast<int>(size);
}

bool vfs::x_reader::seek(int pos)
{
	R_ASSERT(opened());
	R_ASSERT(pos >= 0);

	const long s = _lseek(_h, pos, SEEK_SET);
	if (s != -1)
		_pos = static_cast<u32>(s);

	return s != -1;
}

u64 vfs::x_reader::size()
{
	return _size;
}

u64 vfs::x_reader::status()
{
	return (_h != -1) ? static_cast<u64>(x_status::opened) : 0;
}

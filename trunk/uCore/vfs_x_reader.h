#pragma once

namespace vfs
{
	// Low-level CRT file descriptor reader used by package archives.
	class x_reader
	{
	protected:
		int _h;
		u32 _pos;
		u32 _size;
		str_shared _dbg_path;
	public:
		enum class x_status : u32
		{
			downloading = 0x1,
			opened = 0x2,
		};
		x_reader();
		x_reader(const x_reader* other);
		~x_reader();

		// Resets descriptor state without closing the underlying handle.
		void clear();
		void close();
		// Returns true while the backing package is still downloading (streaming stub).
		bool downloading();
		bool invalid();
		// Opens file at path in binary read-only mode (sequential hint if non-zero); returns non-zero on success.
		u64 open(const char* path, const int sequential);
		bool opened();
		bool read(void* dest, u32 size);
		bool seek(int pos);
		u64 size();
		// Returns current x_status bitmask (opened or 0).
		u64 status();
	};
}

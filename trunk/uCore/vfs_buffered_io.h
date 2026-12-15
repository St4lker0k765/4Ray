#pragma once

namespace vfs
{
	class UCORE_API base_buffered_file
	{
	protected:
		str_shared fn;
		void* handle = nullptr;
		u32 buffer_size = 0;
		u8* buffer = nullptr;
		u32 offset = 0;
		u32 w_offset = 0;
		u32 f_offset = 0;
		u32 f_size = 0;

		explicit base_buffered_file(const str_shared& fname) : fn(fname) {}

	public:
		base_buffered_file(const base_buffered_file&) = default;
		~base_buffered_file() = default;

		u32 tell() const { return offset; }
		u32 length() const { return f_size; }
		int elapsed() const { return static_cast<int>(f_size - offset); }
		int eof() const { return offset >= f_size; }
	};

	class UCORE_API sb_file : public base_buffered_file
	{
	protected:
		int buffer_mine = 0;
		int _not_packaged = 0;

		void IO();

	public:
		sb_file(const str_shared& fname, u32 bufsize, void* buf, int not_packaged);
		sb_file(const sb_file&) = default;
		~sb_file();

		void seek(u32 offset_from_the_beginning)
		{
			R_ASSERT(offset_from_the_beginning <= f_size);
			offset = offset_from_the_beginning;
		}

		void advance(u32 size)
		{
			seek(offset + size);
		}

		void read(void* const dest, u32 size);
	};

	class UCORE_API db_file : public base_buffered_file, public gtl::intrusive_base
	{
	protected:
		void* db_handle = nullptr;
		const int _not_packaged = 0;
		int _io_finished = 0;
		u8* pf_buffer = nullptr;
		u32 pf_begin = 0;
		u32 pf_end = 0;
		volatile int pf_pending = 0;

		void IO();
	public:
		db_file(const str_shared& fname, u32 bufsize, int not_packaged);
		~db_file();

		void advance(u32 size);
		void read(void* const dest, u32 size);
		void seek(u32 offset_from_the_beginning);
	};
	static_assert(sizeof(db_file) == 104, "vfs::db_file must be 104 bytes");
}

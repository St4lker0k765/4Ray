#include "stdafx.h"
#include "vfs.h"
#include <io.h>
#include <mmsystem.h>

namespace vfs
{
	struct file_desc
	{
		str_shared name;
		u32 crc = 0;
		u32 size_real = 0;
		u32 size_compressed = 0;
		u32 ptr = 0;

		void save(vfs::iwriter* data) const
		{
			if (!data)
				return;
			data->w_stringz(name.c_str());
			data->w_u32(ptr);
			data->w_u32(size_real);
			data->w_u32(size_compressed);
			data->w_u32(crc);
		}
	};

	class UCORE_API package_writer
	{
	public:
		struct package
		{
			str_shared name;
			u32 size = 0;
			u32 last_ptr = 0;
			u_vector<file_desc> descs;
			u_vector<file_desc> descs_duplicates;

			void save(vfs::iwriter* data) const;
		};

		struct file
		{
			str_shared src_path;
			u32 crc = 0;
			u32 size_real = 0;
		};

	protected:
		u_vector<file> _non_alias_files;
		u_vector<package> _packs;
		package* _cp = nullptr;
		vfs::iwriter* _fs = nullptr;
		u32 _max_size_bytes = 0;
		u32 _pack_index = 0;
		string_path _pack_path{};
		int _console_log = 0;
		int _append_mode = 0;
		guid _guid{};
		u32 _bytesSRC = 0;
		u32 _bytesDST = 0;
		u32 _filesTOTAL = 0;
		u32 _filesSKIP = 0;
		u32 _filesVFS = 0;
		u32 _filesALIAS = 0;
		u32 _timeStart = 0;
		u_vector<str_shared> _aliases;
		u_vector<str_shared> _writed_files;
		epackage_format _format = epackage_format_uncompressed;
		fastdelegate::FastDelegate1<const char*, void> _on_log;

		void msg(const char* fmt, ...);
		bool open_pack(const char* tgt_folder, int num);
		bool close_pack();
		bool write_file_begin(u32 estimated_size, u32* ptr);
		void write_file_data(const void* data, size_t size_to_write);
		void write_file_end(
			const str_shared& fn,
			u32 ptr,
			u32 size_real,
			u32 size_compressed,
			u32 crc32,
			const char* marker,
			bool dups);
	};
}

void vfs::package_writer::package::save(vfs::iwriter* data) const
{
	if (!data)
		return;

	data->chunk_open(1u);
	for (const auto& d : descs)
		d.save(data);
	data->chunk_close();

	data->chunk_open(2u);
	data->w_u32(static_cast<u32>(descs_duplicates.size()));
	for (const auto& d : descs_duplicates)
		d.save(data);
	data->chunk_close();

	const u64 zero = 0;
	data->w(&zero, static_cast<u32>(sizeof(zero)));
}

void vfs::package_writer::msg(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	char buf[4096]{};
	std::vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	if (_console_log)
		rlog("%s", buf);
	if (_on_log)
		_on_log(buf);
}

bool vfs::package_writer::open_pack(const char* tgt_folder, int num)
{
	R_ASSERT(_fs == nullptr);

	char s_num[24]{};
	_itoa_s(num, s_num, sizeof(s_num), 10);

	string_path fn{};
	sz_cpy(fn, sizeof(fn), tgt_folder);
	sz_cat(fn, sizeof(fn), ".vfs");
	sz_cat(fn, sizeof(fn), s_num);

	_unlink(fn);
	msg("Create pack: %s\n", fn);

	_fs = vfs::wopen_os(nullptr, fn);
	if (!_fs)
		return false;

	_packs.push_back(package{});
	_cp = &_packs.back();

	const char* nm = std::strrchr(fn, '\\');
	R_ASSERT(nm);
	_cp->name = nm + 1;
	_cp->size = static_cast<u32>(-1);
	_non_alias_files.clear();

	_timeStart = timeGetTime();
	_fs->chunk_open(0);
	return true;
}

bool vfs::package_writer::close_pack()
{
	if (!_fs)
		return true;

	_fs->chunk_close();
	if (!_cp->descs.empty())
	{
		_bytesDST = _fs->tell();
		_fs->chunk_write(3u, &_guid, sizeof(_guid));
		_cp->size = _fs->tell();

		msg("\nData size: %d. Desc size: %d.", _bytesDST, 0);
		const u32 elapsed_sec = (timeGetTime() - _timeStart) / 1000;
		const float ratio = _bytesSRC ? (static_cast<float>(_bytesDST) * 100.0f / static_cast<float>(_bytesSRC)) : 0.0f;
		msg(
			"Files total/skipped/VFS/aliased/duplicated: %d/%d/%d/%d/%d\nOveral: %dK/%dK, %3.1f%%\nElapsed time: %02d:%02d\n",
			_filesTOTAL,
			_filesSKIP,
			_filesVFS,
			_filesALIAS,
			static_cast<u32>(_cp->descs_duplicates.size()),
			_bytesDST >> 10,
			_bytesSRC >> 10,
			ratio,
			elapsed_sec / 60,
			elapsed_sec % 60);
	}

	delete _fs;
	_fs = nullptr;
	return true;
}

bool vfs::package_writer::write_file_begin(u32 estimated_size, u32* ptr)
{
	if (_fs->tell() + estimated_size + 1024 >= _max_size_bytes)
	{
		close_pack();
		if (!open_pack(_pack_path, static_cast<int>(_pack_index++)))
			return false;
	}

	*ptr = _fs->tell();
	return true;
}

void vfs::package_writer::write_file_data(const void* data, size_t size_to_write)
{
	_fs->w(data, static_cast<u32>(size_to_write));
}

void vfs::package_writer::write_file_end(
	const str_shared& fn,
	u32 ptr,
	u32 size_real,
	u32 size_compressed,
	u32 crc32,
	const char* marker,
	bool dups)
{
	auto it = std::lower_bound(_writed_files.begin(), _writed_files.end(), fn);

	file_desc desc{};
	desc.name = fn;
	desc.ptr = ptr;
	desc.size_real = size_real;
	desc.size_compressed = size_compressed;
	desc.crc = crc32;

	if (dups)
	{
		_cp->descs_duplicates.push_back(desc);
		if (_console_log)
			rlog("DUPLICATE (%s)", marker);
	}
	else
	{
		_cp->descs.push_back(desc);
		_writed_files.insert(it, fn);
		if (_console_log)
			rlog("%s", marker);
	}

	_cp->last_ptr = ptr;
}

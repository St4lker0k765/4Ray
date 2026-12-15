#include "stdafx.h"
#include "vfs.h"

namespace
{
	vfs::package_registry* s_package_registry = nullptr;
}

vfs::package_registry::package_registry()
{
	_dlc_downloaded = 0;
	max_chunk_id = 0;
	max_downloaded_chunk_id = 0;
	format_ = epackage_format_uncompressed;
	vfs::trace.begin();
	s_package_registry = this;
}

vfs::package_registry::package_registry(const char* /*path*/)
	: package_registry()
{
}

vfs::package_registry::~package_registry()
{
	if (s_package_registry == this)
		s_package_registry = nullptr;
}

void vfs::registry()
{
	if (!s_package_registry)
		s_package_registry = new vfs::package_registry();
}

bool vfs::registry_exists()
{
	return s_package_registry != nullptr;
}

namespace vfs
{
	class package_cache;

	struct file_data_base
	{
		string_path path{};
		iterator_file data;
		int findnext = 0;
	};
	static_assert(sizeof(file_data_base) == 560, "vfs::file_data_base must be 560 bytes");

	struct file_list_os_data : public file_data_base
	{
		intptr_t file = -1;
	};
	static_assert(sizeof(file_list_os_data) == 568, "vfs::file_list_os_data must be 568 bytes");

	static void fill_file_list_os_data(file_list_os_data* fd, const _finddata64i32_t* data)
	{
		strcpy_s(fd->data.name, sizeof(fd->data.name), data->name);
		fd->data.time_write = data->time_write;
		fd->data.size = data->size;
		fd->data.attrib = data->attrib;
	}

	template <typename Impl, typename DataT, int Unused>
	struct file_list_iterator_base;

	class UCORE_API file_list_iterator_os_impl
	{
		typedef file_list_iterator_base<file_list_iterator_os_impl, file_list_os_data, 0> base_t;
		base_t* _base = nullptr;

	private:
		~file_list_iterator_os_impl();
		int find(const char* path, const file_list_os_data* data);
		void findnext(file_list_os_data& data);
		int hidden(const file_list_os_data& data);
		void init(package_registry* reg);
		int subdir(const file_list_os_data& data);
	};
	static_assert(sizeof(file_list_iterator_os_impl) == 8, "vfs::file_list_iterator_os_impl must be 8 bytes");

	template <typename Impl, typename DataT, int Unused>
	struct file_list_iterator_base
	{
		const char* const _path;
		u_vector16<u_string<32>, allocator_t, u16> _masks;
		const int _files;
		const int _folders;
		const int _clamp_ext;
		const int _root_only;
		const fastdelegate::FastDelegate1<iterator_file&, int> _cb;
		u_svector<DataT, 16, u16> _datas;
		Impl _impl;
		u32 _path_len;
	};
	static_assert(sizeof(file_list_iterator_base<file_list_iterator_os_impl, file_list_os_data, 0>) == 9200,
		"vfs::file_list_iterator_base must be 9200 bytes");

	class UCORE_API package_manager
	{
	protected:
		struct package_desc {};
		u_vector<package_desc, allocator_t, u16> _packages;
		package_cache* _cache = nullptr;
		int _console_log = 0;
		str_shared _src_files_path;
		str_shared _dst_files_path;
		volatile int _threads_running = 0;
		volatile int _progress_value = 0;
		volatile int _progress_max = 0;

	public:
		package_manager(package_cache* cache, int flags);
		~package_manager();

		u32 add_package(const char* name, int flags, guid id, epackage_format fmt, package_registry* reg);
		void add_package_files(
			u32 pkg_id,
			const char* root,
			const u_vector32<str_shared, allocator_t, u32>& files,
			u_vector32<bool, allocator_t, u32> flags,
			const u_vector16<str_shared, allocator_t, u16>& aliases);
		void flush_log(u32 pkg_id, const gtl::intrusive_ptr<iwriter>& writer);
		u32 get_package(const char* name);
		int pack(const char* src, const char* dst, int flags);
	};
	static_assert(sizeof(package_manager) == 80, "vfs::package_manager must be 80 bytes");

	package_manager::package_manager(package_cache* cache, int flags) : _cache(cache), _console_log(flags) {}
	package_manager::~package_manager() {}
	u32 package_manager::add_package(const char*, int, guid, epackage_format, package_registry*) { return 0; }
	void package_manager::add_package_files(
		u32,
		const char*,
		const u_vector32<str_shared, allocator_t, u32>&,
		u_vector32<bool, allocator_t, u32>,
		const u_vector16<str_shared, allocator_t, u16>&) {}
	void package_manager::flush_log(u32, const gtl::intrusive_ptr<iwriter>&) {}
	u32 package_manager::get_package(const char*) { return u32(-1); }
	int package_manager::pack(const char*, const char*, int) { return 0; }

	file_list_iterator_os_impl::~file_list_iterator_os_impl()
	{
		if (!_base)
			return;
		const u32 n = _base->_datas.size();
		for (u32 i = 0; i < n; ++i)
		{
			if (_base->_datas[i].file != -1)
				_findclose(_base->_datas[i].file);
		}
	}

	void file_list_iterator_os_impl::init(package_registry* /*reg*/)
	{
		if (_base)
			find(_base->_path, nullptr);
	}

	int file_list_iterator_os_impl::hidden(const file_list_os_data& fd)
	{
		return (fd.data.attrib & 2u) != 0 ? 2 : 0;
	}

	int file_list_iterator_os_impl::subdir(const file_list_os_data& fd)
	{
		return (fd.data.attrib & 0x10u) != 0 ? 0x10 : 0;
	}

	int file_list_iterator_os_impl::find(const char* path, const file_list_os_data* /*parent*/)
	{
		char pattern[272]{};
		strcpy_s(pattern, 0x104u, path);
		strcat_s(pattern, 0x104u, "*.*");
		_finddata64i32_t data{};
		const intptr_t h = _findfirst64i32(pattern, &data);
		if (h == -1)
			return 0;

		file_list_os_data& entry = _base->_datas.push_back();
		entry.file = h;
		strcpy_s(entry.path, sizeof(entry.path), path);
		fill_file_list_os_data(&entry, &data);
		return 1;
	}

	void file_list_iterator_os_impl::findnext(file_list_os_data& fd)
	{
		_finddata64i32_t data{};
		if (_findnext64i32(fd.file, &data))
		{
			_findclose(_base->_datas.back().file);
			_base->_datas.pop_back();
		}
		else
		{
			fill_file_list_os_data(&fd, &data);
		}
	}
}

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
	struct file_list_os_data;

	class UCORE_API package_manager
	{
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

	package_manager::package_manager(package_cache*, int) {}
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

	class UCORE_API file_list_iterator_os_impl
	{
	private:
		~file_list_iterator_os_impl();
		int find(const char* path, const file_list_os_data* data);
		void findnext(file_list_os_data& data);
		int hidden(const file_list_os_data& data);
		void init(package_registry* reg);
		int subdir(const file_list_os_data& data);
	};

	file_list_iterator_os_impl::~file_list_iterator_os_impl() {}
	int file_list_iterator_os_impl::find(const char*, const file_list_os_data*) { return 0; }
	void file_list_iterator_os_impl::findnext(file_list_os_data&) {}
	int file_list_iterator_os_impl::hidden(const file_list_os_data&) { return 0; }
	void file_list_iterator_os_impl::init(package_registry*) {}
	int file_list_iterator_os_impl::subdir(const file_list_os_data&) { return 0; }
}

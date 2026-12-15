#pragma once

#include "vfs_streams.h"
namespace vfs 
{
	struct iterator_file;
	class package_registry;

	enum epackage_format : u32
	{
		epackage_format_uncompressed = 0,
		epackage_format_invalid,
		epackage_format_lz4,
		epackage_format_count,
	};
	enum resourse_type : u32
	{
		rt_file = 0,
		rt_track,
		rt_model,
		rt_mesh,
		rt_cform,
		rt_physx,
		rt_physx_cloth,
		rt_tex,
		rt_sound,
		rt_sound_pf,
		rt_shader,
		rt_video,
		rt_config_bin,
		rt_fxa,
		rt_stable,
		rt_font,
		rt_cc,
		rt_motion,
		rt_system,
		rt_modifier,
		rt_effect,
		rt_music,
		rt_loc_str,
		rt_identifier,
		rt_env,
		rt_group,
		rt_count,
		rt_invalid = u32(-1)
	};
	class db_file;
	struct file 
	{
		u_string<36> name;
		u64 time_write;
		u64 size;
		u32 attrib;
	};
	static_assert(sizeof(file) == 72, "vfs::file must be 72 bytes");
	struct UCORE_API iterator_file
	{
		string_path name{};
		s64 time_write = 0;
		s64 size = 0;
		u32 attrib = 0;

		iterator_file() = default;
		iterator_file& operator=(iterator_file& other)
		{
			std::memcpy(this, &other, sizeof(*this));
			return *this;
		}
		int is_folder() { return (attrib & 0x10u) != 0; }
	};
	// Appends a Win32 filter pair ("info (ext)\0ext\0") at *dst and accumulates ext into exts.
	UCORE_API void add_extension(char** dst, string1024* exts, const char* info, char* ext);
	UCORE_API u_string<32> append_name_prefix(const char* fn);
	UCORE_API u_string<32> append_name_prefix(u_string<32> result, const char* fn);
	UCORE_API void check_file_name(char* fn);
	// Validates a package archive header/payload in memory and returns non-zero on success.
	UCORE_API u64 check_package(const char* filename, const void* data, u32 size);
	UCORE_API void commit_copying(u_vector<str_shared>* list);
	UCORE_API void copy_resource(resourse_type type, const char* res_name);
	// Reports a fatal I/O failure with path, failed expression, and source location.
	UCORE_API void critical_io_error(const char* path, const char* expr, const char* file, const char* func, int line);
	// Resolves an exported function pointer from DLL module hm by name.
	UCORE_API void dll_get_func(
		void* (** func)(void*, u32, u32, u32),
		HMODULE hm,
		const char* func_name);
	UCORE_API HMODULE dll_load(const char* name);
	// Checks whether OS path exists as a file (file != 0) or directory (file == 0); optionally returns size and returns mtime.
	UCORE_API u64 exist_os_path(const char* path, const int file, u32* size);
	UCORE_API int exists(const char* fn);
	UCORE_API int exists_os(const char* fn);
	UCORE_API bool exists_os(const char* fn, string_path* path);
	// Resolves virtual/OS path into out path, checks existence as file or directory, and optionally outputs size.
	UCORE_API bool exists_os_impl(string_path* path, const char* _fn, int file, u32* size);
	UCORE_API u64 file_age_os(const char* fn);
	UCORE_API void file_age_os(const char* nm, u64 age);
	UCORE_API void file_backup_os(const char* fn);
	UCORE_API u64 file_copy(const char* src, const char* dest);
	// Copies OS file src to dest, optionally overwriting existing target when overwrite is non-zero.
	UCORE_API int file_copy_os(const char* src, const char* dest, const int overwrite);
	UCORE_API s64 file_create_time_os(const char* fn);
	UCORE_API int file_delete_ex(const char* fn);
	UCORE_API int file_delete_os(const char* fn);
	// Enumerates OS files/folders matching mask under path into dest and invokes optional callback cb.
	UCORE_API u32 file_list(u_vector32<vfs::file, allocator_t, u32>& dest, const char* path, const char* mask, int b_files, int b_folders, int b_clamp_ext, int b_root_only, fastdelegate::FastDelegate1<vfs::iterator_file&, int> cb);
	UCORE_API u64 file_list(u_vector<vfs::file>& dest, const char* path, const char* mask, bool b_files, bool b_folders, bool b_clamp_ext, bool b_root_only, fastdelegate::FastDelegate1<vfs::iterator_file&, int>* cb);
	// Enumerates all entries from a mounted package_registry into dest.
	UCORE_API u64 file_list(u_vector<vfs::file>& dest, vfs::package_registry* package);
	UCORE_API int file_readonly_os(const char* fn);
	// Renames/moves OS file src to dest with optional overwrite and retry-wait flags.
	UCORE_API void file_rename_os(const char* src, const char* dest, const int overwrite, const int wait);
	UCORE_API u64 file_size(const char* fn);
	UCORE_API u64 file_size_os(const char* fn);
	UCORE_API int folder_exists_os(const char* fn);
	// Shows Win32 Open File dialog and writes selected path(s) in lowercase into buffer.
	UCORE_API int get_open_filename(const char* title, const char* init_dir, char* buffer, int sz_buffer, const char* mask, bool bMulti);
	// Shows Win32 Save File dialog and writes selected path in lowercase into buffer.
	UCORE_API u64 get_save_filename(const char* title, const char* init_dir, char* buffer, int sz_buffer, const char* mask);
	UCORE_API bool is_term(char a);
	UCORE_API __time64_t local_time();
	UCORE_API void log_file(const char* type, const char* name);
	// Logs an accessed resource of category type (with optional extra info) to the active trace.
	UCORE_API void log_resource(const str_shared* type, const char* name, bool force_trace_allowed, const char* info);
	// Builds a Win32 double-null-terminated OPENFILENAME filter string from semicolon-separated ext.
	UCORE_API const char* make_filter(string1024* dest, const char* info, char* ext);
	UCORE_API void make_path(string_path* path, const char* fn);
	inline void mark(const char* name) {}
	UCORE_API u64 package_version();
	UCORE_API void path_build_os(const char* path);
	// Streams file fn in chunks to callback cb (checks OS/packages).
	UCORE_API void rbuffered(const char* fn, fastdelegate::FastDelegate<bool (void*&, u64)> cb);
	UCORE_API void rbuffered(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb);
	// Streams an OS file fn in chunks to callback cb.
	UCORE_API void rbuffered_os(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb);
	// Streams file fn from package to callback cb; force_raw bypasses decompression if non-zero.
	UCORE_API void rbuffered_package(vfs::package_registry* package, const char* fn, const fastdelegate::FastDelegate<bool(void*, u64)>* cb, const int force_raw);
	UCORE_API void registry();
	UCORE_API bool registry_exists();
	// Opens file fn for reading (OS or mounted packages) into result.
	UCORE_API gtl::intrusive_ptr<vfs::ireader> ropen(const char* fn);
	UCORE_API vfs::ireader* ropen(vfs::ireader* result, const char* fn);
	// Opens an OS file fn directly into result.
	UCORE_API gtl::intrusive_ptr<vfs::ireader> ropen_os(const char* fn);
	UCORE_API vfs::ireader* ropen_os(vfs::ireader* result, char* fn);
	// Opens file fn from package into result; optionally skips decompression (force_raw) and outputs uncompressed_size.
	UCORE_API vfs::ireader* ropen_package(vfs::ireader* result, vfs::package_registry* package, const char* fn, bool force_raw, u32* uncompressed_size);
	// Opens raw OS/package file without decompression; returns {reader, uncompressed_size}.
	UCORE_API pair<gtl::intrusive_ptr<vfs::ireader>, u32> ropen_raw(const char* fn);
	UCORE_API vfs::ireader* ropen_raw(vfs::ireader* result, char* fn);
	UCORE_API u64 test_package_permanent(const char* fn);
	UCORE_API __time64_t to_time_t(const _SYSTEMTIME* st);
	// Opens file fn for writing with reference-counted lifetime.
	UCORE_API gtl::intrusive_ptr<vfs::iwriter> wopen_ex(const char* fn);
	UCORE_API intrusive_base* wopen_ex(intrusive_base* result, const char* fn);
	// Opens OS file fn for unbuffered writing into result.
	UCORE_API gtl::intrusive_ptr<vfs::iwriter> wopen_os(const char* fn);
	UCORE_API vfs::iwriter* wopen_os(vfs::iwriter* result, const char* fn);
	// Opens OS file fn for buffered writing with buf_size buffer into result.
	UCORE_API gtl::intrusive_ptr<vfs::iwriter> wopen_os_buf(const char* fn, u32 buf_size);
	UCORE_API vfs::iwriter* wopen_os_buf(vfs::iwriter* result, const char* fn, u32 buf_size);
	// Opens OS file fn for atomic/safe writing (writes temp file and replaces target).
	UCORE_API vfs::iwriter* wopen_safe(vfs::iwriter* result, const char* fn, const int __formal);

}

#include "vfs_x_reader.h"
#include "vfs_package_registry.h"
#include "vfs_trace.h"
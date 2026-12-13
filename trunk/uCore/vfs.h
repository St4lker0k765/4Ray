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
	// Buffered/prefetch handle state for an open VFS or packaged file.
	struct db_file
	{
		void* handle;
		const int _not_packaged;
		int _io_finished;
		u8* pf_buffer;
		u32 pf_begin;
		u32 pf_end;
		u32 pf_pending;
	};
	struct file 
	{
		u_string name;
		u64 time_write;
		u64 size;
		u32 attrib;
	};
	struct iterator_file
	{
		string_path name{};
		s64 time_write = 0;
		s64 size = 0;
		u32 attrib = 0;
	};
	// Appends a Win32 filter pair ("info (ext)\0ext\0") at *dst and accumulates ext into exts.
	void add_extension(char** dst, string1024* exts, const char* info, char* ext);
	u_string append_name_prefix(u_string result, const char* fn);
	void check_file_name(char* fn);
	// Validates a package archive header/payload in memory and returns non-zero on success.
	u64 check_package(const char* filename, const void* data, u32 size);
	void commit_copying(u_vector<str_shared>* list);
	void copy_resource(resourse_type type, const char* res_name);
	// Reports a fatal I/O failure with path, failed expression, and source location.
	void critical_io_error(const char* path, const char* expr, const char* file, const char* func, int line);
	// Resolves an exported function pointer from DLL module hm by name.
	void dll_get_func(
		void* (** func)(void*, u32, u32, u32),
		HMODULE hm,
		const char* func_name);
	HMODULE dll_load(const char* name);
	// Checks whether OS path exists as a file (file != 0) or directory (file == 0); optionally returns size and returns mtime.
	u64 exist_os_path(const char* path, const int file, u32* size);
	bool exists(const char* fn);
	bool exists_os(const char* fn);
	bool exists_os(const char* fn, string_path* path);
	// Resolves virtual/OS path into out path, checks existence as file or directory, and optionally outputs size.
	bool exists_os_impl(string_path* path, const char* _fn, int file, u32* size);
	u64 file_age_os(const char* fn);
	void file_age_os(const char* nm, u64 age);
	void file_backup_os(const char* fn);
	u64 file_copy(const char* src, const char* dest);
	// Copies OS file src to dest, optionally overwriting existing target when overwrite is non-zero.
	bool file_copy_os(const char* src, const char* dest, const int overwrite);
	u64 file_create_time_os(const char* fn);
	u64 file_delete_ex(const char* fn);
	u32 file_delete_os(const char* fn);
	// Enumerates OS files/folders matching mask under path into dest and invokes optional callback cb.
	u64 file_list(u_vector<vfs::file> dest, const char* path, const char* mask, bool b_files, bool b_folders, bool b_clamp_ext, bool b_root_only, fastdelegate::FastDelegate1<vfs::iterator_file&, int>* cb);
	// Enumerates all entries from a mounted package_registry into dest.
	u64 file_list(u_vector<vfs::file> dest, vfs::package_registry* package);
	bool file_readonly_os(const char* fn);
	// Renames/moves OS file src to dest with optional overwrite and retry-wait flags.
	void file_rename_os(const char* src, const char* dest, const int overwrite, const int wait);
	u64 file_size(const char* fn);
	u64 file_size_os(const char* fn);
	bool folder_exists_os(const char* fn);
	// Shows Win32 Open File dialog and writes selected path(s) in lowercase into buffer.
	u64 get_open_filename(const char* title, const char* init_dir, char* buffer, int sz_buffer, const char* mask, bool bMulti);
	// Shows Win32 Save File dialog and writes selected path in lowercase into buffer.
	u64 get_save_filename(const char* title, const char* init_dir, char* buffer, int sz_buffer, const char* mask);
	bool is_term(char a);
	__time64_t local_time();
	void log_file(const char* type, const char* name);
	// Logs an accessed resource of category type (with optional extra info) to the active trace.
	void log_resource(const str_shared* type, const char* name, bool force_trace_allowed, const char* info);
	// Builds a Win32 double-null-terminated OPENFILENAME filter string from semicolon-separated ext.
	const char* make_filter(string1024* dest, const char* info, char* ext);
	void make_path(string_path* path, const char* fn);
	inline void mark(const char* name) {}
	u64 package_version();
	void path_build_os(const char* path);
	// Streams file fn in chunks to callback cb (checks OS/packages).
	void rbuffered(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb);
	// Streams an OS file fn in chunks to callback cb.
	void rbuffered_os(const char* fn, const fastdelegate::FastDelegate<bool (void*, u64)>* cb);
	// Streams file fn from package to callback cb; force_raw bypasses decompression if non-zero.
	void rbuffered_package(vfs::package_registry* package, const char* fn, const fastdelegate::FastDelegate<bool(void*, u64)>* cb, const int force_raw);
	void registry();
	bool registry_exists();
	// Opens file fn for reading (OS or mounted packages) into result.
	vfs::ireader* ropen(vfs::ireader* result, const char* fn);
	// Opens an OS file fn directly into result.
	vfs::ireader* ropen_os(vfs::ireader* result, char* fn);
	// Opens file fn from package into result; optionally skips decompression (force_raw) and outputs uncompressed_size.
	vfs::ireader* ropen_package(vfs::ireader* result, vfs::package_registry* package, const char* fn, bool force_raw, u32* uncompressed_size);
	// Opens raw OS file without virtual path resolution into result.
	vfs::ireader* ropen_raw(vfs::ireader* result, char* fn);
	u64 test_package_permanent(const char* fn);
	__time64_t to_time_t(const _SYSTEMTIME* st);
	// Opens file fn for writing with reference-counted lifetime.
	intrusive_base* wopen_ex(intrusive_base* result, const char* fn);
	// Opens OS file fn for unbuffered writing into result.
	vfs::iwriter* wopen_os(vfs::iwriter* result, const char* fn);
	// Opens OS file fn for buffered writing with buf_size buffer into result.
	vfs::iwriter* wopen_os_buf(vfs::iwriter* result, const char* fn, u32 buf_size);
	// Opens OS file fn for atomic/safe writing (writes temp file and replaces target).
	vfs::iwriter* wopen_safe(vfs::iwriter* result, const char* fn, const int __formal);

}

#include "vfs_x_reader.h"
#include "vfs_package_registry.h"
#include "vfs_trace.h"
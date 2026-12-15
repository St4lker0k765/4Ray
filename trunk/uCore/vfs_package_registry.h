#pragma once

namespace vfs
{
	// Registry of mounted VFS package archives (.vfx) across up to 8 priority layers.
	class UCORE_API package_registry
	{
	public:
		struct file
		{
			str_shared name;

			union { u64 flags; u64 flags_; };
			union { u64 size_real; u64 count; };
			union { u64 package; u64 _; };
			union { u64 size_compressed; u64 start; };
			union { u32 ptr; u32 link_file; };
			union { u32 duplicates; u32 link_layer; };
		};
		static_assert(sizeof(file) == 48, "vfs::package_registry::file must be 48 bytes");
		struct package
		{
			str_shared name;
			str_shared path;
			u_vector<str_shared> levels;
			x_reader handle;
			u32 id;

			x_reader& get_handle();
		};
		struct pointer
		{
			u32 package;
			u32 offset;
		};
	protected:
		u_vector32<file, allocator_t, u32> files[8];
		u_vector32<file, allocator_t, u32> duplicates;
		pointer pointers[8];

		u32 _dlc_downloaded;
		u_svector<package, 127, u16> packages;
		u32 max_chunk_id;
		volatile u32 max_downloaded_chunk_id;
		guid guid_;
		epackage_format format_;
	public:
		package_registry();
		package_registry(const char* path);
		package_registry(const package_registry* other);
		~package_registry();

		u64 dlc_downloaded();
		u64 format() { return format_; }
		u64 level_downloaded(const char* name);

		// Reads a single file entry descriptor from istream, resolving name and package base_id.
		void load_filedesc(file* F, u64* name, vfs::ireader* istream, u32* base_id);
		// Decodes a file/folder name of size bytes from istream and verifies its 8-bit CRC.
		void load_name(u64* dest, vfs::ireader* istream, u16 size, u8 crc);
		// Mounts a patch/archive file at path into the given priority layer.
		u64 load_patch(const char* path, u32 layer);
		// Scans and loads the package tree from the root directory path.
		void load_tree(char* path);

		guid* package_guid(guid* result);

		// Opens and initializes metadata/levels for package P from path.
		void prepare_package(package* P, const char* path);
		// Debug function
		void reopen_packages() {}
		vfs::ireader ropen(vfs::ireader* result, const char* fn);

		// Finds a file entry by path at or above the nearest layer threshold, optionally returning its layer.
		file* find(const char* path, u32 nearest, u32* layer);
		file* find(str_shared path, u32 nearest);
		// Recursive/layered lookup starting at layer and file node current for path.
		file* find(u32 layer, file* current, const char* path, u32 nearest, u32* _layer);
		// Walks linked entries to find the closest override at or above nearest layer.
		file* find_nearest(u32 layer, file* F, u32 nearest);
		// Follows duplicate/override links from F to the final (oldest) entry.
		file* find_tail(file* F);
	};
}

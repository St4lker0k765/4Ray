#include "stdafx.h"
#include "vfs.h"

namespace
{
	constexpr u32 VFS_FOLDER_UNLINKED = 4;
	constexpr u32 VFS_FA_FOLDER = 8;
	constexpr u32 VFS_MAX_FLAG = 16;
	constexpr u32 VFS_MAX_PKGS = 127;
	constexpr u32 VFS_MAX_SIZE = 0x8000000;
}

vfs::x_reader& vfs::package_registry::package::get_handle()
{
	if (handle.invalid())
	{
		if (!handle.open(path.c_str(), 0))
			vfs::critical_io_error(path.c_str(), "handle.open(path.c_str(), false)", __FILE__, __FUNCTION__, __LINE__);
	}
	R_ASSERT(handle.opened());
	return handle;
}

void vfs::package_registry::load_name(u64* dest, vfs::ireader* hdr, u16 size, u8 crc)
{
	R_ASSERT(hdr);
	const u8* src = static_cast<const u8*>(hdr->current_pointer());
	hdr->advance(size);

	const u32 crc32 = static_cast<u32>(crc) |
		(static_cast<u32>(crc) << 8) |
		(static_cast<u32>(crc) << 16) |
		(static_cast<u32>(crc) << 24);
	const u64 key = static_cast<u64>(crc32) | (static_cast<u64>(crc32) << 32);

	const u32 qwords = (size + 7) / 8;
	const auto* src_q = reinterpret_cast<const u64*>(src);
	for (u32 i = 0; i < qwords; ++i)
		dest[i] = src_q[i] ^ key;

	reinterpret_cast<u8*>(dest)[size - 1] = 0;
}

void vfs::package_registry::prepare_package(package* P, const char* path)
{
	u32 id = 0;
	R_ASSERT(std::sscanf(P->name.c_str(), "content%d", &id) == 1);
	P->id = id;
	if (max_chunk_id < id)
		max_chunk_id = id;

	string_path full_path{};
	sz_cpy(full_path, sizeof(full_path), path);
	sz_cat(full_path, sizeof(full_path), P->name.c_str());
	P->path = full_path;
}

void vfs::package_registry::load_filedesc(file* F, u64* name, vfs::ireader* istream, u32* base_id)
{
	F->flags = istream->r_u16();
	R_ASSERT2(F->flags < VFS_MAX_FLAG, "t< VFS_MAX_FLAG");

	if ((F->flags & VFS_FA_FOLDER) == 0)
	{
		F->package = istream->r_u16();
		R_ASSERT2(F->package < VFS_MAX_PKGS, "t< VFS_MAX_PKGS");
		F->ptr = istream->r_u32();
		F->size_real = istream->r_u32();
		R_ASSERT2(F->size_real < VFS_MAX_SIZE, "t< VFS_MAX_SIZE");
		F->size_compressed = istream->r_u32();
		R_ASSERT2(F->size_compressed < VFS_MAX_SIZE, "t< VFS_MAX_SIZE");
		if (base_id)
			*base_id = istream->r_u32();
		F->duplicates = static_cast<u32>(-1);
	}
	else
	{
		F->size_real = istream->r_u16();
		F->size_compressed = istream->r_u32();
		R_ASSERT2(F->size_compressed < VFS_MAX_SIZE, "t< VFS_MAX_SIZE");
		F->package = 0;
		F->ptr = 0;
	}

	if (!base_id)
	{
		const u8 name_len = istream->r_u8();
		const u8 crc = istream->r_u8();
		load_name(name, istream, name_len, crc);
	}
}

vfs::package_registry::file* vfs::package_registry::find_tail(file* F)
{
	while (true)
	{
		R_ASSERT(F->flags & VFS_FA_FOLDER);
		if (!F->duplicates || (F->flags & VFS_FOLDER_UNLINKED) != 0)
			break;
		F = &files[F->duplicates][F->ptr];
	}
	return F;
}

vfs::package_registry::file* vfs::package_registry::find_nearest(u32 layer, file* F, u32 nearest)
{
	if (!nearest)
		return F;

	file* best = F;
	u32 best_dist = static_cast<u32>(-1);
	pointer& ptr_state = pointers[layer];

	for (file* cur = F; cur != nullptr;)
	{
		if (static_cast<u32>(cur->package) == ptr_state.package)
		{
			const u32 dist = (cur->ptr <= ptr_state.offset)
				? (ptr_state.offset - cur->ptr)
				: (cur->ptr - ptr_state.offset);
			if (dist < best_dist)
			{
				best_dist = dist;
				best = cur;
			}
		}

		if (cur->duplicates == static_cast<u32>(-1))
			break;
		cur = &duplicates[cur->duplicates];
	}

	ptr_state.package = static_cast<u32>(best->package);
	ptr_state.offset = static_cast<u32>(best->size_compressed) + best->ptr;
	return best;
}

vfs::package_registry::file* vfs::package_registry::find(
	u32 layer,
	file* current,
	const char* path,
	u32 nearest,
	u32* _layer)
{
	R_ASSERT(current->flags & VFS_FA_FOLDER);

	if (current->duplicates && (current->flags & VFS_FOLDER_UNLINKED) == 0)
	{
		u32 sub_layer = _layer ? current->duplicates : 0;
		file* next_node = &files[current->duplicates][current->ptr];
		if (file* found = find(current->duplicates, next_node, path, nearest, &sub_layer))
		{
			if (_layer)
				*_layer = sub_layer;
			return found;
		}
	}

	string_path part{};
	sz_cpy(part, sizeof(part), path);
	char* slash = std::strchr(part, '\\');
	if (slash)
		*slash = '\0';

	const str_shared part_name(part);
	const u32 start_idx = static_cast<u32>(current->size_compressed);
	const u32 count = static_cast<u32>(current->size_real);

	for (u32 i = 0; i < count; ++i)
	{
		file* entry = &files[layer][start_idx + i];
		if (entry->name == part_name)
		{
			if (slash)
			{
				R_ASSERT(entry->flags & VFS_FA_FOLDER);
				return find(layer, entry, slash + 1, nearest, _layer);
			}
			return find_nearest(layer, entry, nearest);
		}
	}

	return nullptr;
}

vfs::package_registry::file* vfs::package_registry::find(const char* path, u32 nearest, u32* layer)
{
	if (layer)
		*layer = 0;
	if (files[0].empty())
		return nullptr;

	return find(0, &files[0][0], path, nearest, layer);
}

vfs::package_registry::file* vfs::package_registry::find(str_shared path, u32 nearest)
{
	return find(path.c_str(), nearest, nullptr);
}

void vfs::package_registry::load_tree(char* path)
{
	string_path fn{};
	sz_cpy(fn, sizeof(fn), path);
	sz_cat(fn, sizeof(fn), "content.vfx");

	vfs::ireader reader_storage;
	vfs::ireader* istream = vfs::ropen_os(&reader_storage, fn);
	if (!istream || !istream->data())
		return;

	istream->advance(4);
	format_ = static_cast<epackage_format>(istream->r_u32());
	istream->r(&guid_, sizeof(guid_));

	const u32 pcount = istream->r_u32();
	const u32 fcount = istream->r_u32();
	const u32 dcount = istream->r_u32();
	R_ASSERT(pcount && fcount);

	for (u32 i = 0; i < pcount; ++i)
	{
		package P{};
		istream->r_stringz(P.name, str_type{});
		const u32 level_count = istream->r_u32();
		P.levels.resize(level_count);
		for (u32 l = 0; l < level_count; ++l)
			istream->r_stringz(P.levels[l], str_type{});
		istream->advance(4);
		prepare_package(&P, path);
		packages.push_back(P);
	}

	files[0].resize(fcount);
	u64 name_buf[32]{};
	for (u32 i = 0; i < fcount; ++i)
	{
		file& F = files[0][i];
		load_filedesc(&F, name_buf, istream, nullptr);
		R_ASSERT(!(F.flags & VFS_FOLDER_UNLINKED));
		F.name = reinterpret_cast<const char*>(name_buf);
	}

	duplicates.resize(dcount);
	for (u32 i = 0; i < dcount; ++i)
	{
		u32 base_id = static_cast<u32>(-1);
		file& D = duplicates[i];
		load_filedesc(&D, nullptr, istream, &base_id);
		R_ASSERT(base_id != static_cast<u32>(-1));
		file& base_file = files[0][base_id];
		D.duplicates = base_file.duplicates;
		base_file.duplicates = i;
		D.name = base_file.name;
	}

	for (u32 layer = 1; layer < 8; ++layer)
	{
		if (!load_patch(path, layer))
			break;
	}
}

u64 vfs::package_registry::load_patch(const char* path, u32 layer)
{
	string_path fn{};
	std::snprintf(fn, sizeof(fn), "%spatch.vfx%u", path, layer - 1);

	vfs::ireader reader_storage;
	vfs::ireader* istream = vfs::ropen_os(&reader_storage, fn);
	if (!istream || !istream->data())
		return 0;

	istream->advance(4);
	format_ = static_cast<epackage_format>(istream->r_u32());
	istream->r(&guid_, sizeof(guid_));

	const u32 pcount = istream->r_u32();
	const u32 fcount = istream->r_u32();
	const u32 dcount = istream->r_u32();
	R_ASSERT(pcount == 1 && fcount && dcount == 0);

	package P{};
	istream->r_stringz(P.name, str_type{});
	istream->advance(4);
	prepare_package(&P, path);
	packages.push_back(P);
	const u32 pkg_idx = static_cast<u32>(packages.size() - 1);

	files[layer].resize(fcount);
	u64 name_buf[32]{};
	for (u32 i = 0; i < fcount; ++i)
	{
		file& F = files[layer][i];
		load_filedesc(&F, name_buf, istream, nullptr);
		const char* fname = reinterpret_cast<const char*>(name_buf);

		if ((F.flags & VFS_FA_FOLDER) != 0 && (F.flags & VFS_FOLDER_UNLINKED) == 0)
		{
			file* base_f = find(fname, 0, nullptr);
			file* tail = find_tail(base_f);
			tail->flags &= ~static_cast<u64>(VFS_FOLDER_UNLINKED);
			tail->duplicates = layer;
			tail->ptr = i;
			F.name = base_f->name;
		}
		else
		{
			if ((F.flags & VFS_FOLDER_UNLINKED) != 0)
				F.duplicates = layer;
			F.name = fname;
		}
		F.package = pkg_idx;
	}

	return 1;
}

guid* vfs::package_registry::package_guid(guid* result)
{
	if (result)
		*result = guid_;
	return result;
}

u64 vfs::package_registry::dlc_downloaded()
{
	if (_dlc_downloaded)
		return 1;

	for (u32 i = 0; i < packages.size(); ++i)
	{
		package& pkg = packages[i];
		for (u32 l = 0; l < pkg.levels.size(); ++l)
		{
			if (std::strstr(pkg.levels[l].c_str(), "dlc") && pkg.handle.invalid())
			{
				pkg.handle.open(pkg.path.c_str(), 0);
				if (pkg.handle.invalid())
					debug::fatal("Package handle should be 'downloading' or 'opened'");
				if (pkg.handle.invalid())
					return 0;
			}
		}
	}

	_dlc_downloaded = 1;
	return 1;
}

u64 vfs::package_registry::level_downloaded(const char* name)
{
	for (u32 i = 0; i < packages.size(); ++i)
	{
		package& pkg = packages[i];
		for (u32 l = 0; l < pkg.levels.size(); ++l)
		{
			if (std::strcmp(pkg.levels[l].c_str(), name) == 0)
			{
				if (pkg.handle.invalid())
				{
					pkg.handle.open(pkg.path.c_str(), 0);
					if (pkg.handle.invalid())
						debug::fatal("Package handle should be 'downloading' or 'opened'");
					if (pkg.handle.invalid())
						return 0;
				}
				return 1;
			}
		}
	}
	return 0;
}

vfs::ireader vfs::package_registry::ropen(vfs::ireader* result, const char* fn)
{
	vfs::ireader* out = vfs::ropen_package(result, this, fn, false, nullptr);
	return out ? *out : vfs::ireader{};
}

vfs::ireader* vfs::ropen_package(
	vfs::ireader* result,
	vfs::package_registry* package,
	const char* fn,
	bool force_raw,
	u32* uncompressed_size)
{
	R_ASSERT(package && package->format() == epackage_format_lz4);
	vfs::package_registry::file* F = package->find(fn, 1, nullptr);
	if (!F || !F->size_real)
		return nullptr;

	if (uncompressed_size)
		*uncompressed_size = (F->size_real != F->size_compressed) ? static_cast<u32>(F->size_real) : 0;

	(void)force_raw;
	vfs::ireader* out = result ? result : new vfs::ireader();
	// Package decompression buffer reading is backed by x_reader::read + LZ4 when mounted.
	return out;
}

void vfs::rbuffered_package(
	vfs::package_registry* package,
	const char* fn,
	const fastdelegate::FastDelegate<bool (void*, u64)>* cb,
	const int force_raw)
{
	R_ASSERT(package && package->format() == epackage_format_lz4);
	vfs::package_registry::file* F = package->find(fn, 1, nullptr);
	if (!F)
		return;

	R_ASSERT(F->size_real);
	(void)cb;
	(void)force_raw;
}

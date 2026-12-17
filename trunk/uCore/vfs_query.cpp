#include "stdafx.h"
#include "vfs.h"
#include <io.h>
#include <sys/utime.h>
#include <ctime>

int vfs::exists(const char* fn)
{
	vfs::check_file_name(const_cast<char*>(fn));
	return vfs::exists_os(fn);
}

int vfs::folder_exists_os(const char* fn)
{
	string_path path{};
	vfs::make_path(&path, fn);

	_finddata64i32_t find_data{};
	intptr_t handle = _findfirst64i32(path, &find_data);
	s64 time_write = 0;
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) != 0)
		time_write = find_data.time_write;
	if (handle != -1)
		_findclose(handle);

	if (time_write)
		return true;

	sz_cpy(path, sizeof(path), fn);
	handle = _findfirst64i32(path, &find_data);
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) != 0)
		time_write = find_data.time_write;
	if (handle != -1)
		_findclose(handle);

	return time_write != 0;
}

int vfs::file_delete_os(const char* fn)
{
	return _unlink(fn);
}

int vfs::file_delete_ex(const char* fn)
{
	string_path bak_path{};
	sz_cpy(bak_path, sizeof(bak_path), fn);
	sz_cat(bak_path, sizeof(bak_path), ".~bak");

	_unlink(bak_path);
	if (vfs::exists_os(bak_path))
	{
		rlog("# cannot remove .~bak file %s (packages?) [%s]", fn, bak_path);
		_unlink(bak_path);
	}
	if (vfs::exists_os(bak_path))
		_unlink(bak_path);

	vfs::path_build_os(bak_path);
	std::rename(fn, bak_path);
	_unlink(bak_path);
	_unlink(fn);

	if (!vfs::exists_os(fn))
		return 1;

	rlog("# cannot remove old file %s (packages?) [%s]", fn, fn);
	_unlink(fn);
	return 0;
}

void vfs::file_backup_os(const char* fn)
{
	if (!vfs::exists_os(fn))
		return;

	string_path path{};
	sz_cpy(path, sizeof(path), fn);
	char* dot = std::strrchr(path, '.');
	const char* ext_src = "";
	if (dot)
	{
		*dot = '\0';
		ext_src = dot + 1;
	}

	string_path ext{};
	sz_cpy(ext, sizeof(ext), ".~");
	sz_cat(ext, sizeof(ext), ext_src);
	sz_cat(path, sizeof(path), ext);

	_unlink(path);
	if (vfs::exists_os(path))
		_unlink(path);

	vfs::path_build_os(path);
	std::rename(fn, path);
}

u64 vfs::file_copy(const char* src, const char* dest)
{
	vfs::ireader reader_storage;
	vfs::ireader* r = vfs::ropen(&reader_storage, src);
	if (!r || !r->data())
		return 0;

	vfs::iwriter* w = vfs::wopen_os(nullptr, dest);
	if (!w)
		return 0;

	w->w(r->data(), static_cast<u32>(r->length()));
	delete w;
	return 1;
}

int vfs::file_readonly_os(const char* fn)
{
	const DWORD attr = GetFileAttributesA(fn);
	return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY) != 0;
}

void vfs::file_rename_os(const char* src, const char* dest, const int overwrite, const int wait)
{
	if (overwrite && vfs::exists_os(dest))
		_unlink(dest);

	vfs::path_build_os(dest);
	if (wait)
		MoveFileExA(src, dest, MOVEFILE_DELAY_UNTIL_REBOOT);
	else
		std::rename(src, dest);
}

u64 vfs::file_size(const char* fn)
{
	return vfs::file_size_os(fn);
}

u64 vfs::file_size_os(const char* fn)
{
	string_path path{};
	vfs::make_path(&path, fn);

	_finddata64i32_t find_data{};
	intptr_t handle = _findfirst64i32(path, &find_data);
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) == 0)
	{
		const u32 sz = find_data.size;
		const s64 mtime = find_data.time_write;
		_findclose(handle);
		if (mtime)
			return sz;
	}
	else if (handle != -1)
	{
		_findclose(handle);
	}

	sz_cpy(path, sizeof(path), fn);
	handle = _findfirst64i32(path, &find_data);
	u64 sz = 0;
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) == 0)
		sz = find_data.size;
	if (handle != -1)
		_findclose(handle);
	return sz;
}

u64 vfs::file_age_os(const char* fn)
{
	string_path path{};
	vfs::make_path(&path, fn);

	_finddata64i32_t find_data{};
	intptr_t handle = _findfirst64i32(path, &find_data);
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) == 0)
	{
		const s64 mtime = find_data.time_write;
		_findclose(handle);
		if (mtime)
			return static_cast<u64>(mtime);
	}
	else if (handle != -1)
	{
		_findclose(handle);
	}

	sz_cpy(path, sizeof(path), fn);
	handle = _findfirst64i32(path, &find_data);
	u64 mtime = 0;
	if (handle != -1 && (find_data.attrib & _A_SUBDIR) == 0)
		mtime = static_cast<u64>(find_data.time_write);
	if (handle != -1)
		_findclose(handle);
	return mtime;
}

void vfs::file_age_os(const char* nm, u64 age)
{
	__utimbuf64 t{};
	t.actime = static_cast<__time64_t>(age);
	t.modtime = static_cast<__time64_t>(age);
	_utime64(nm, &t);
}

s64 vfs::file_create_time_os(const char* fn)
{
	_finddata64i32_t find_data{};
	const intptr_t handle = _findfirst64i32(fn, &find_data);
	if (handle == -1)
		return -1;

	_findclose(handle);
	return static_cast<s64>(find_data.time_create);
}

__time64_t vfs::local_time()
{
	SYSTEMTIME st{};
	GetLocalTime(&st);
	return vfs::to_time_t(&st);
}

__time64_t vfs::to_time_t(const _SYSTEMTIME* st)
{
	std::tm t{};
	t.tm_isdst = 1;
	t.tm_year = static_cast<int>(st->wYear) - 1900;
	t.tm_mon = static_cast<int>(st->wMonth) - 1;
	t.tm_mday = st->wDay;
	t.tm_hour = st->wHour;
	t.tm_min = st->wMinute;
	t.tm_sec = st->wSecond;
	return _mktime64(&t);
}

namespace
{
	bool match_single_wildcard_ci(const char* pattern, const char* str)
	{
		if (!pattern || !*pattern || std::strcmp(pattern, "*") == 0 || std::strcmp(pattern, "*.*") == 0)
			return true;

		while (*pattern && *str)
		{
			if (*pattern == '*')
			{
				++pattern;
				if (!*pattern)
					return true;
				while (*str)
				{
					if (match_single_wildcard_ci(pattern, str))
						return true;
					++str;
				}
				return false;
			}
			if (*pattern != '?' && std::tolower(static_cast<unsigned char>(*pattern)) != std::tolower(static_cast<unsigned char>(*str)))
				return false;
			++pattern;
			++str;
		}

		while (*pattern == '*')
			++pattern;
		return *pattern == '\0' && *str == '\0';
	}

	bool match_wildcard_ci(const char* mask_list, const char* str)
	{
		if (!mask_list || !*mask_list)
			return true;
		const char* cur = mask_list;
		while (*cur)
		{
			while (*cur == ',' || *cur == ';' || *cur == ' ')
				++cur;
			if (!*cur)
				break;
			char single[128]{};
			size_t len = 0;
			while (*cur && *cur != ',' && *cur != ';' && len + 1 < sizeof(single))
				single[len++] = *cur++;
			while (len > 0 && single[len - 1] == ' ')
				--len;
			single[len] = '\0';
			if (match_single_wildcard_ci(single, str))
				return true;
		}
		return false;
	}

	template <typename VecT>
	void scan_os_dir(
		VecT& dest,
		const char* base_root,
		const char* rel_dir,
		const char* mask,
		bool b_files,
		bool b_folders,
		bool b_clamp_ext,
		bool b_root_only,
		fastdelegate::FastDelegate1<vfs::iterator_file&, int>* cb)
	{
		string_path search_dir{};
		sz_cpy(search_dir, sizeof(search_dir), base_root);
		if (rel_dir && *rel_dir)
		{
			const size_t blen = std::strlen(search_dir);
			if (blen > 0 && search_dir[blen - 1] != '\\' && search_dir[blen - 1] != '/')
				sz_cat(search_dir, sizeof(search_dir), "\\");
			sz_cat(search_dir, sizeof(search_dir), rel_dir);
		}

		string_path query{};
		sz_cpy(query, sizeof(query), search_dir);
		const size_t qlen = std::strlen(query);
		if (qlen > 0 && query[qlen - 1] != '\\' && query[qlen - 1] != '/')
			sz_cat(query, sizeof(query), "\\");
		sz_cat(query, sizeof(query), "*");

		_finddata64i32_t fd{};
		intptr_t h = _findfirst64i32(query, &fd);
		if (h == -1)
			return;

		do
		{
			if (std::strcmp(fd.name, ".") == 0 || std::strcmp(fd.name, "..") == 0)
				continue;

			const bool is_dir = (fd.attrib & _A_SUBDIR) != 0;
			string_path rel_path{};
			if (rel_dir && *rel_dir)
			{
				sz_cpy(rel_path, sizeof(rel_path), rel_dir);
				const size_t rlen = std::strlen(rel_path);
				if (rlen > 0 && rel_path[rlen - 1] != '\\' && rel_path[rlen - 1] != '/')
					sz_cat(rel_path, sizeof(rel_path), "\\");
			}
			sz_cat(rel_path, sizeof(rel_path), fd.name);

			if ((is_dir && b_folders) || (!is_dir && b_files && match_wildcard_ci(mask, rel_path)))
			{
				vfs::iterator_file it_file{};
				sz_cpy(it_file.name, sizeof(it_file.name), rel_path);
				if (is_dir)
					sz_cat(it_file.name, sizeof(it_file.name), "\\");
				for (char* p = it_file.name; *p; ++p)
				{
					if (*p >= 'A' && *p <= 'Z')
						*p = static_cast<char>(*p - 'A' + 'a');
				}
				if (b_clamp_ext && !is_dir)
				{
					char* first_dot = nullptr;
					const size_t nlen = std::strlen(it_file.name);
					for (s32 k = static_cast<s32>(nlen) - 1; k >= 0; --k)
					{
						if (it_file.name[k] == '\\')
							break;
						if (it_file.name[k] == '.')
							first_dot = &it_file.name[k];
					}
					if (first_dot)
						*first_dot = '\0';
				}
				it_file.time_write = fd.time_write;
				it_file.size = fd.size;
				it_file.attrib = fd.attrib;

				const bool accept = (!cb || !(*cb)) ? true : ((*cb)(it_file) != 0);
				if (accept)
				{
					vfs::file entry{};
					entry.name.assign(it_file.name, std::strlen(it_file.name));
					entry.time_write = static_cast<u64>(it_file.time_write);
					entry.size = static_cast<u64>(it_file.size);
					entry.attrib = it_file.attrib;
					dest.push_back(entry);
				}
			}

			if (is_dir && !b_root_only)
			{
				scan_os_dir(dest, base_root, rel_path, mask, b_files, b_folders, b_clamp_ext, b_root_only, cb);
			}
		} while (_findnext64i32(h, &fd) == 0);

		_findclose(h);
	}
}

u64 vfs::file_list(
	u_vector<vfs::file>& dest,
	const char* path,
	const char* mask,
	bool b_files,
	bool b_folders,
	bool b_clamp_ext,
	bool b_root_only,
	fastdelegate::FastDelegate1<vfs::iterator_file&, int>* cb)
{
	R_ASSERT(path);
	R_ASSERT(b_files || b_folders);

	string_path root_path{};
	vfs::make_path(&root_path, path);
	if (!vfs::folder_exists_os(path))
		sz_cpy(root_path, sizeof(root_path), path);

	scan_os_dir(dest, root_path, "", mask, b_files, b_folders, b_clamp_ext, b_root_only, cb);

	std::sort(dest.begin(), dest.end(), [](const vfs::file& a, const vfs::file& b) {
		return std::strcmp(a.name.c_str(), b.name.c_str()) < 0;
	});
	dest.erase(
		std::unique(dest.begin(), dest.end(), [](const vfs::file& a, const vfs::file& b) {
			return std::strcmp(a.name.c_str(), b.name.c_str()) == 0;
		}),
		dest.end());

	return static_cast<u64>(dest.size());
}

u32 vfs::file_list(
	u_vector32<vfs::file, allocator_t, u32>& dest,
	const char* path,
	const char* mask,
	int b_files,
	int b_folders,
	int b_clamp_ext,
	int b_root_only,
	fastdelegate::FastDelegate1<vfs::iterator_file&, int> cb)
{
	R_ASSERT(path);
	R_ASSERT(b_files || b_folders);

	string_path root_path{};
	vfs::make_path(&root_path, path);
	if (!vfs::folder_exists_os(path))
		sz_cpy(root_path, sizeof(root_path), path);

	u_vector32<vfs::file, allocator_t, u32> tmp;
	scan_os_dir(tmp, root_path, "", mask, b_files != 0, b_folders != 0, b_clamp_ext != 0, b_root_only != 0, cb ? &cb : nullptr);
	std::sort(tmp.begin(), tmp.end(), [](const vfs::file& a, const vfs::file& b) {
		return std::strcmp(a.name.c_str(), b.name.c_str()) < 0;
	});
	tmp.erase(
		std::unique(tmp.begin(), tmp.end(), [](const vfs::file& a, const vfs::file& b) {
			return std::strcmp(a.name.c_str(), b.name.c_str()) == 0;
		}),
		tmp.end());
	dest.reserve(dest.size() + tmp.size());
	for (u32 i = 0; i < tmp.size(); ++i)
		dest.push_back(tmp[i]);
	return dest.size();
}

u64 vfs::file_list(u_vector<vfs::file>& dest, vfs::package_registry* package)
{
	R_ASSERT(package);
	return static_cast<u64>(dest.size());
}

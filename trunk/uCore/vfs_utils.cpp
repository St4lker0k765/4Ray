#include "stdafx.h"
#include "vfs.h"
#include <direct.h>

bool vfs::is_term(char a)
{
	return a == '\r' || a == '\n';
}

void vfs::critical_io_error(const char* path, const char* expr, const char* file, const char* func, int line)
{
	rlog("!!Critical IO Error on '%s'", path);
	rlog("%s", expr);
	rlog("file: %s", file);
	rlog("func: %s", func);
	rlog("line: %d", line);
	debug::fatal(expr);
}

void vfs::check_file_name(char* fn)
{
	if (!fn)
		return;

	bool valid = (std::strchr(fn, '/') == nullptr);
	if (valid)
	{
		for (const char* p = fn; *p; ++p)
		{
			if (*p >= 'A' && *p <= 'Z')
			{
				valid = false;
				break;
			}
		}
	}

	if (!valid)
		debug::fail("!sz_chr(fn, '/') && sz_test_lwr(fn)", "Invalid file name", fn, __FILE__, __FUNCTION__, __LINE__);
}

void vfs::make_path(string_path* path, const char* fn)
{
	sz_cpy(*path, sizeof(*path), core.root().c_str());
	sz_cat(*path, sizeof(*path), fn);
}

bool vfs::exists_os_impl(string_path* path, const char* _fn, int file, u32* size)
{
	vfs::make_path(path, _fn);
	if (vfs::exist_os_path(*path, file, size))
		return true;

	sz_cpy(*path, sizeof(*path), _fn);
	return vfs::exist_os_path(*path, file, size) != 0;
}

int vfs::exists_os(const char* fn)
{
	string_path path{};
	return vfs::exists_os_impl(&path, fn, 1, nullptr);
}

bool vfs::exists_os(const char* fn, string_path* path)
{
	return vfs::exists_os_impl(path, fn, 1, nullptr);
}

void vfs::path_build_os(const char* path)
{
	if (!path || !*path)
		return;

	char temp[1024]{};
	for (size_t i = 0; path[i] != '\0'; ++i)
	{
		if ((path[i] == '\\' || path[i] == '/') && i > 0)
		{
			if (i >= sizeof(temp))
				break;
			std::memcpy(temp, path, i);
			temp[i] = '\0';
			_mkdir(temp);
		}
	}
}

int vfs::file_copy_os(const char* src, const char* dest, const int overwrite)
{
	vfs::path_build_os(dest);
	return CopyFileA(src, dest, overwrite == 0) != FALSE;
}

u_string<32> vfs::append_name_prefix(const char* fn)
{
	return u_string<32>(fn ? fn : "");
}

u64 vfs::package_version()
{
	return 1;
}

namespace
{
	bool match_wildcard_ci_utils(const char* str, const char* pattern)
	{
		if (!pattern || !*pattern)
			return !str || !*str;
		while (*pattern && *str)
		{
			if (*pattern == '*')
			{
				++pattern;
				if (!*pattern)
					return true;
				while (*str)
				{
					if (match_wildcard_ci_utils(str, pattern))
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
}

u64 vfs::test_package_permanent(const char* fn)
{
	static constexpr const char* kPermanentMasks[] = {
		"*.ogv", "*.ogg", "*.bik", "*.dds", "*.vfx",
		"*.patch*", "*.bin", "*.avi", "*.mp4", "*.wav"
	};

	if (!fn)
		return 0;

	for (const char* mask : kPermanentMasks)
	{
		if (match_wildcard_ci_utils(fn, mask))
			return 1;
	}
	return 0;
}

u64 vfs::check_package(const char* filename, const void* data, u32 size)
{
	if (!filename || !*filename)
		return 0;

	const char* ext = std::strrchr(filename, '.');
	if (!ext || (_stricmp(ext, ".vfx") != 0 && _strnicmp(ext, ".patch", 5) != 0))
		return 0;

	vfs::ireader reader_storage;
	vfs::ireader* r = nullptr;
	if (data)
	{
		reader_storage.init(static_cast<const u8*>(data), size, 0, 0);
		r = &reader_storage;
	}
	else
	{
		r = vfs::ropen_os(&reader_storage, const_cast<char*>(filename));
	}

	if (!r || r->length() < 8)
		return 0;

	if (r->r_u32() != 1)
		return 0;

	return r->r_u32();
}

HMODULE vfs::dll_load(const char* name)
{
	rlog("[DLL] Loading %s", name);
	HMODULE hm = LoadLibraryA(name);
	if (!hm)
	{
		const DWORD err = GetLastError();
		if (static_cast<s32>(err) < 0)
			debug::error(err, "GetLastError()", __FILE__, __FUNCTION__, __LINE__);
		debug::fail("result", "cannot load dll", name, __FILE__, __FUNCTION__, __LINE__);
	}
	return hm;
}

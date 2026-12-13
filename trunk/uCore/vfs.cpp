#include "stdafx.h"
#include "vfs.h"

#ifndef EXTENSION_DESCRIPTION
#define EXTENSION_DESCRIPTION "Files"
#endif

u64 vfs::exist_os_path(const char* path, const int file, u32* size)
{
	if (!path || !*path)
		return 0;
	R_ASSERT(file || !size); // Size output is only valid for file queries

	_finddata_t r{};
	const intptr_t ff = _findfirst(path, &r);
	u64 time_write = 0;

	if (ff != -1)
	{
		const bool is_file = (r.attrib & _A_SUBDIR) == 0;
		if ((file != 0) == is_file)
		{
			if (size)
				*size = r.size;
			time_write = static_cast<u64>(r.time_write);
		}
		_findclose(ff);
	}

	return time_write;
}

void vfs::add_extension(char** dst, string1024* exts, const char* info, char* ext)
{
	R_ASSERT(dst && *dst && info && ext);

	// Win32 OPENFILENAME filter entry: "Description (ext)\0ext\0", double-null terminated.
	char* out = *dst;
	const int desc_len = sprintf(out, "%s (%s)", info, ext);
	if (desc_len >= 0)
		out += desc_len + 1;

	const size_t ext_len = strlen(ext);
	memcpy(out, ext, ext_len + 1);
	out += ext_len + 1;
	*out = '\0';
	*dst = out;

	if (exts && strcmp(ext, "*.*") != 0)
	{
		if (sz_len(*exts) != 0)
			sz_cat(*exts, sizeof(*exts), ";");
		sz_cat(*exts, sizeof(*exts), ext);
	}
}

const char* vfs::make_filter(string1024* dest, const char* info, char* ext)
{
	R_ASSERT(dest && info);

	(*dest)[0] = '\0';
	if (!ext || !*ext)
		return *dest;

	char* cursor = *dest;
	const char* cur = ext;
	string1024 exts{};
	string1024 token{};

	while (*cur)
	{
		const char* sep = strchr(cur, ';');
		const size_t raw_len = sep ? static_cast<size_t>(sep - cur) : strlen(cur);
		const size_t copy_len = (raw_len < sizeof(token) - 1) ? raw_len : (sizeof(token) - 1);

		memcpy(token, cur, copy_len);
		token[copy_len] = '\0';

		if (copy_len > 0)
		{
			const size_t used = static_cast<size_t>(cursor - *dest);
			const size_t needed = strlen(info) + (copy_len * 2) + 6;
			if (used + needed < sizeof(*dest))
				vfs::add_extension(&cursor, &exts, info, token);
		}

		if (!sep)
			break;
		cur = sep + 1;
	}

	if (exts[0] != '\0')
	{
		const size_t used = static_cast<size_t>(cursor - *dest);
		const size_t needed = sizeof("All Formats") + (strlen(exts) * 2) + 6;
		if (used + needed < sizeof(*dest))
			vfs::add_extension(&cursor, nullptr, "All Formats", exts);
	}

	return *dest;
}

int vfs::get_open_filename(
	const char* title,
	const char* init_dir,
	char* buffer,
	int sz_buffer,
	const char* mask,
	bool bMulti)
{
	R_ASSERT(buffer && (sz_buffer > 0));

	string1024 flt{};
	vfs::make_filter(&flt, EXTENSION_DESCRIPTION, const_cast<char*>(mask));

	OPENFILENAMEA ofn{};
	ofn.lStructSize = sizeof(OPENFILENAMEA);
	ofn.hwndOwner = GetForegroundWindow();
	ofn.lpstrDefExt = mask;
	ofn.lpstrFile = buffer;
	ofn.lpstrFilter = flt;
	ofn.nMaxFile = static_cast<DWORD>(sz_buffer);
	ofn.nFilterIndex = (mask ? sz_item_count(mask, ';') : 0) + 1;
	ofn.lpstrTitle = title;
	ofn.lpstrInitialDir = init_dir;
	ofn.FlagsEx = OFN_EX_NOPLACESBAR;
	ofn.Flags = (bMulti ? (OFN_EXPLORER | OFN_ALLOWMULTISELECT) : 0) | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_NOVALIDATE;

	const BOOL ok = GetOpenFileNameA(&ofn);
	if (!ok)
		rlog("GetOpenFileName failed: %d", CommDlgExtendedError());
	else
		_strlwr(buffer);

	return static_cast<u64>(ok);
}

u64 vfs::get_save_filename(
	const char* title,
	const char* init_dir,
	char* buffer,
	int sz_buffer,
	const char* mask)
{
	R_ASSERT(buffer && (sz_buffer > 0));

	string1024 flt{};
	vfs::make_filter(&flt, EXTENSION_DESCRIPTION, const_cast<char*>(mask));

	OPENFILENAMEA ofn{};
	ofn.lStructSize = sizeof(OPENFILENAMEA);
	ofn.hwndOwner = GetForegroundWindow();
	ofn.lpstrDefExt = nullptr;
	ofn.lpstrFile = buffer;
	ofn.lpstrFilter = flt;
	ofn.nMaxFile = static_cast<DWORD>(sz_buffer);
	ofn.lpstrTitle = title;
	ofn.lpstrInitialDir = init_dir;
	ofn.nFilterIndex = mask ? sz_item_count(mask, ';') : 0;
	ofn.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT;
	ofn.FlagsEx = OFN_EX_NOPLACESBAR;

	const BOOL ok = GetSaveFileNameA(&ofn);
	if (!ok)
		rlog("GetSaveFileName failed: %d", CommDlgExtendedError());
	else
		_strlwr(buffer);

	return static_cast<u64>(ok);
}

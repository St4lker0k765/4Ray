#include "stdafx.h"
#include "libstr.h"

#include <cstdarg>
#include <cstdio>
#include <ctime>

void sz_display_path(char* dst, size_t dst_sz, const char* src, u32 max_len, char sep)
{
	if (!dst || !dst_sz)
		return;
	if (!src)
	{
		dst[0] = '\0';
		return;
	}
	const size_t len = std::strlen(src);
	if (len <= max_len || max_len < 4)
	{
		strncpy_s(dst, dst_sz, src, _TRUNCATE);
		return;
	}
	const char* tail = std::strrchr(src, sep);
	if (!tail)
		tail = src + (len - (max_len - 3));
	snprintf(dst, dst_sz, "...%s", tail);
}

const char* sz_item_it(const char*& src, char sep, str_shared& dst, bool trim)
{
	if (!src || !*src)
	{
		dst.clear();
		return nullptr;
	}
	string4096 buf{};
	const char* next = sz_item_it(src, sep, buf, sizeof(buf), trim);
	dst = buf;
	return next;
}

const char* sz_item_it(const char*& src, char sep, char* dst, u32 dst_sz, bool trim)
{
	if (!src || !*src)
	{
		if (dst && dst_sz)
			dst[0] = '\0';
		return nullptr;
	}
	const char* p = std::strchr(src, sep);
	const size_t n = p ? static_cast<size_t>(p - src) : std::strlen(src);
	if (dst && dst_sz)
	{
		const size_t copy_n = (n < dst_sz) ? n : (dst_sz - 1);
		std::memcpy(dst, src, copy_n);
		dst[copy_n] = '\0';
		if (trim)
			sz_trim(dst);
	}
	src = p ? (p + 1) : (src + n);
	return src;
}

int sz_mb2wc(wchar_t* dst, size_t dst_sz, const char* src, size_t src_len, int codepage)
{
	return MultiByteToWideChar(static_cast<UINT>(codepage), 0, src, static_cast<int>(src_len), dst, static_cast<int>(dst_sz));
}

int sz_wc2mb(char* dst, size_t dst_sz, const wchar_t* src, size_t src_len, int codepage)
{
	return WideCharToMultiByte(static_cast<UINT>(codepage), 0, src, static_cast<int>(src_len), dst, static_cast<int>(dst_sz), nullptr, nullptr);
}

bool sz_pattern_match(const char* str, const char* pattern)
{
	if (!str || !pattern)
		return false;
	while (*pattern)
	{
		if (*pattern == '*')
		{
			while (*pattern == '*')
				++pattern;
			if (!*pattern)
				return true;
			while (*str)
			{
				if (sz_pattern_match(str, pattern))
					return true;
				++str;
			}
			return false;
		}
		if (*pattern == '?' || std::tolower(static_cast<unsigned char>(*pattern)) == std::tolower(static_cast<unsigned char>(*str)))
		{
			if (!*str)
				return false;
			++str;
			++pattern;
		}
		else
		{
			return false;
		}
	}
	return *str == '\0';
}

char* __cdecl sz_printf(char* dst, size_t dst_sz, const char* format, ...)
{
	if (!dst || !dst_sz)
		return dst;
	va_list va;
	va_start(va, format);
	std::vsnprintf(dst, dst_sz, format, va);
	va_end(va);
	dst[dst_sz - 1] = '\0';
	return dst;
}

u_string<32> sz_replace_file_ext(const char* src, const char* ext)
{
	u_string<32> res;
	res.sz_replace_file_ext(src, ext);
	return res;
}

void sz_splitpath(const char* path, char* drive, u32 drive_sz, char* dir, u32 dir_sz, char* fname, u32 fname_sz, char* ext, u32 ext_sz)
{
	_splitpath_s(path ? path : "", drive, drive_sz, dir, dir_sz, fname, fname_sz, ext, ext_sz);
}

char* sz_timestamp(char* dst, u32 dst_sz)
{
	if (!dst || !dst_sz)
		return dst;
	const std::time_t now = std::time(nullptr);
	std::tm tm_now{};
	localtime_s(&tm_now, &now);
	std::strftime(dst, dst_sz, "%Y%m%d_%H%M%S", &tm_now);
	return dst;
}

char* sz_trim_right(char* s)
{
	if (!s)
		return nullptr;
	size_t len = std::strlen(s);
	while (len > 0 && std::isspace(static_cast<unsigned char>(s[len - 1])))
		s[--len] = '\0';
	return s;
}

void wsz_replace(wchar_t* dst, wchar_t* src, size_t dst_sz, const wchar_t* what, wchar_t* with)
{
	if (!dst || !dst_sz || !src)
		return;
	if (!what || !*what)
	{
		wcsncpy_s(dst, dst_sz, src, _TRUNCATE);
		return;
	}
	const size_t what_len = std::wcslen(what);
	const size_t with_len = with ? std::wcslen(with) : 0;
	size_t out_pos = 0;
	const wchar_t* cur = src;
	while (*cur && out_pos + 1 < dst_sz)
	{
		const wchar_t* hit = std::wcsstr(cur, what);
		const size_t chunk = hit ? static_cast<size_t>(hit - cur) : std::wcslen(cur);
		const size_t copy_chunk = (out_pos + chunk < dst_sz) ? chunk : (dst_sz - 1 - out_pos);
		std::wmemcpy(dst + out_pos, cur, copy_chunk);
		out_pos += copy_chunk;
		if (!hit)
			break;
		if (with && with_len && out_pos + 1 < dst_sz)
		{
			const size_t copy_with = (out_pos + with_len < dst_sz) ? with_len : (dst_sz - 1 - out_pos);
			std::wmemcpy(dst + out_pos, with, copy_with);
			out_pos += copy_with;
		}
		cur = hit + what_len;
	}
	dst[out_pos] = L'\0';
}

template <typename Vec>
static u_string<32> list_to_stream_impl(const Vec& list, char sep)
{
	u_string<32> out;
	for (typename Vec::size_type i = 0; i < list.size(); ++i)
	{
		if (i > 0)
			out.push_back(sep);
		out.append(list[i].c_str());
	}
	return out;
}

u_string<32> sz_list_to_stream(const u_vector16<u_string<32>, allocator_t, u16>& list, char sep) { return list_to_stream_impl(list, sep); }
u_string<32> sz_list_to_stream(const u_vector16<str_shared, allocator_t, u16>& list, char sep) { return list_to_stream_impl(list, sep); }
u_string<32> sz_list_to_stream(const u_vector32<u_string<32>, allocator_t, u32>& list, char sep) { return list_to_stream_impl(list, sep); }
u_string<32> sz_list_to_stream(const u_vector32<str_shared, allocator_t, u32>& list, char sep) { return list_to_stream_impl(list, sep); }

void sz_stream_to_list(u_vector16<const char*, allocator_t, u16>& list, char* src, char sep)
{
	list.clear();
	if (!src || !*src)
		return;
	char* cur = src;
	while (cur && *cur)
	{
		char* next = std::strchr(cur, sep);
		if (next)
			*next = '\0';
		list.push_back(cur);
		cur = next ? (next + 1) : nullptr;
	}
}

template <typename Vec>
static void stream_to_list_impl(Vec& list, const char* src, char sep)
{
	list.clear();
	if (!src || !*src)
		return;
	const char* cur = src;
	string4096 item{};
	while (sz_item_it(cur, sep, item, sizeof(item), false))
		list.push_back(item);
}

void sz_stream_to_list(u_vector16<u_string<32>, allocator_t, u16>& list, const char* src, char sep) { stream_to_list_impl(list, src, sep); }
void sz_stream_to_list(u_vector16<str_shared, allocator_t, u16>& list, const char* src, char sep) { stream_to_list_impl(list, src, sep); }
void sz_stream_to_list(u_vector32<u_string<32>, allocator_t, u32>& list, const char* src, char sep) { stream_to_list_impl(list, src, sep); }
void sz_stream_to_list(u_vector32<str_shared, allocator_t, u32>& list, const char* src, char sep) { stream_to_list_impl(list, src, sep); }

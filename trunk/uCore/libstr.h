#pragma once

#include <cctype>
#include <cstring>

class str_shared;

inline size_t sz_len(const char* S)
{
	return S ? strlen(S) : 0;
}

inline char* sz_cat(char* dest, rsize_t sz, const char* S1)
{
	VERIFY(0 == strcat_s(dest, sz, S1));
	return dest;
}

inline char* sz_cpy(char* dest, rsize_t sz, const char* src)
{
	VERIFY(0 == strcpy_s(dest, sz, src));
	return dest;
}

inline char* sz_ncpy(char* dest, rsize_t sz, const char* src, unsigned int count)
{
	VERIFY(0 == strncpy_s(dest, sz, src, static_cast<size_t>(count)));
	return dest;
}

inline UCORE_API char* sz_trim(char* s)
{
	if (!s || !*s)
		return s;

	char* start = s;
	while (*start && std::isspace(static_cast<unsigned char>(*start)))
		++start;

	const size_t len = strlen(start);
	if (start != s)
		memmove(s, start, len + 1);

	size_t end = len;
	while (end > 0 && std::isspace(static_cast<unsigned char>(s[end - 1])))
		--end;
	s[end] = '\0';
	return s;
}

inline u_string<32> sz_trim(u_string<32> src)
{
	return src.trim();
}

inline UCORE_API void sz_change_symbol(char* name, char src, char dst)
{
	for (; *name; ++name)
	{
		if (*name == src)
			*name = dst;
	}
}

inline char* sz_chr(char* S, char C)
{
	return strchr(S, C);
}

inline const char* sz_chr(const char* S, char C)
{
	return strchr(S, C);
}

inline UCORE_API const char* sz_item_pos(const char* src, u32 pos, char separator)
{
	const char* res = src;
	u32 p = 0;
	while ((p < pos) && (nullptr != (res = strchr(res, separator))))
	{
		res++;
		p++;
	}
	return res;
}

inline const char* sz_copy_first(const char* src, char* dst, rsize_t dst_sz, char separator)
{
	const char* p = strchr(src, separator);
	const size_t n = p ? static_cast<size_t>(p - src) : sz_len(src);
	sz_ncpy(dst, dst_sz, src, static_cast<unsigned int>(n));
	dst[n] = '\0';
	return dst;
}

inline UCORE_API char* sz_item(const char* src, int index, char* dst, int dst_sz, char separator, const char* def, bool trim)
{
	const char* ptr = sz_item_pos(src, index, separator);
	if (ptr)
		sz_copy_first(ptr, dst, static_cast<rsize_t>(dst_sz), separator);
	else
		strcpy_s(dst, static_cast<rsize_t>(dst_sz), def ? def : "");
	if (trim)
		sz_trim(dst);
	return dst;
}

inline const char* sz_token_name(const u_token* tokens, int key)
{
	for (int k = 0; tokens[k].name; k++)
	{
		if (key == tokens[k].id)
			return tokens[k].name;
	}
	return nullptr;
}

inline UCORE_API int sz_item_count(const char* src, char separator)
{
	size_t cnt = 0;
	if (src && src[0])
	{
		const char* res = src;
		const char* last_res = res;
		while (nullptr != (res = strchr(res, separator)))
		{
			res++;
			last_res = res;
			cnt++;
			if (res[0] == separator)
				break;
		}
		if (sz_len(last_res))
			cnt++;
	}
	return static_cast<int>(cnt);
}

UCORE_API void sz_display_path(char* dst, size_t dst_sz, const char* src, u32 max_len, char sep);
UCORE_API const char* sz_item_it(const char*& src, char sep, str_shared& dst, bool trim);
UCORE_API const char* sz_item_it(const char*& src, char sep, char* dst, u32 dst_sz, bool trim);
UCORE_API int sz_mb2wc(wchar_t* dst, size_t dst_sz, const char* src, size_t src_len, int codepage);
UCORE_API int sz_wc2mb(char* dst, size_t dst_sz, const wchar_t* src, size_t src_len, int codepage);
UCORE_API bool sz_pattern_match(const char* str, const char* pattern);
UCORE_API char* __cdecl sz_printf(char* dst, size_t dst_sz, const char* format, ...);
UCORE_API u_string<32> sz_replace_file_ext(const char* src, const char* ext);
UCORE_API void sz_splitpath(const char* path, char* drive, u32 drive_sz, char* dir, u32 dir_sz, char* fname, u32 fname_sz, char* ext, u32 ext_sz);
UCORE_API char* sz_timestamp(char* dst, u32 dst_sz);
UCORE_API char* sz_trim_right(char* s);
UCORE_API void wsz_replace(wchar_t* dst, wchar_t* src, size_t dst_sz, const wchar_t* what, wchar_t* with);

UCORE_API u_string<32> sz_list_to_stream(const u_vector16<u_string<32>, allocator_t, u16>& list, char sep);
UCORE_API u_string<32> sz_list_to_stream(const u_vector16<str_shared, allocator_t, u16>& list, char sep);
UCORE_API u_string<32> sz_list_to_stream(const u_vector32<u_string<32>, allocator_t, u32>& list, char sep);
UCORE_API u_string<32> sz_list_to_stream(const u_vector32<str_shared, allocator_t, u32>& list, char sep);

UCORE_API void sz_stream_to_list(u_vector16<const char*, allocator_t, u16>& list, char* src, char sep);
UCORE_API void sz_stream_to_list(u_vector16<u_string<32>, allocator_t, u16>& list, const char* src, char sep);
UCORE_API void sz_stream_to_list(u_vector16<str_shared, allocator_t, u16>& list, const char* src, char sep);
UCORE_API void sz_stream_to_list(u_vector32<u_string<32>, allocator_t, u32>& list, const char* src, char sep);
UCORE_API void sz_stream_to_list(u_vector32<str_shared, allocator_t, u32>& list, const char* src, char sep);

inline const char* sz_concat(char* dest, rsize_t dest_sz, const char* S1, const char* S2)
{
	const rsize_t l1 = sz_len(S1);
	sz_cpy(dest, dest_sz, S1);
	sz_cat(dest, dest_sz - l1, S2);
	return dest;
}

// dest = S1+S2+S3
inline const char* sz_concat(char* dest, rsize_t dest_sz, const char* S1, const char* S2, const char* S3)
{
	const rsize_t l1 = sz_len(S1);
	const rsize_t l2 = sz_len(S2);
	sz_cpy(dest, dest_sz, S1);
	sz_cat(dest, dest_sz - l1, S2);
	sz_cat(dest, dest_sz - l1 - l2, S3);
	return dest;
}

// dest = S1+S2+S3+S4
inline const char* sz_concat(char* dest, rsize_t dest_sz, const char* S1, const char* S2, const char* S3, const char* S4)
{
	const rsize_t l1 = sz_len(S1);
	const rsize_t l2 = sz_len(S2);
	const rsize_t l3 = sz_len(S3);
	strcpy_s(dest, dest_sz, S1);
	strcat_s(dest, dest_sz - l1, S2);
	strcat_s(dest, dest_sz - l1 - l2, S3);
	strcat_s(dest, dest_sz - l1 - l2 - l3, S4);
	return dest;
}

// dest = S1+S2+S3+S4+S5
inline const char* sz_concat(char* dest, rsize_t dest_sz, const char* S1, const char* S2, const char* S3, const char* S4, const char* S5)
{
	const rsize_t l1 = sz_len(S1);
	const rsize_t l2 = sz_len(S2);
	const rsize_t l3 = sz_len(S3);
	const rsize_t l4 = sz_len(S4);
	sz_cpy(dest, dest_sz, S1);
	sz_cat(dest, dest_sz - l1, S2);
	sz_cat(dest, dest_sz - l1 - l2, S3);
	sz_cat(dest, dest_sz - l1 - l2 - l3, S4);
	sz_cat(dest, dest_sz - l1 - l2 - l3 - l4, S5);
	return dest;
}

// dest = S1+S2+S3+S4+S5+S6
inline const char* sz_concat(char* dest, rsize_t dest_sz, const char* S1, const char* S2, const char* S3, const char* S4, const char* S5, const char* S6)
{
	const rsize_t l1 = sz_len(S1);
	const rsize_t l2 = sz_len(S2);
	const rsize_t l3 = sz_len(S3);
	const rsize_t l4 = sz_len(S4);
	const rsize_t l5 = sz_len(S5);
	sz_cpy(dest, dest_sz, S1);
	sz_cat(dest, dest_sz - l1, S2);
	sz_cat(dest, dest_sz - l1 - l2, S3);
	sz_cat(dest, dest_sz - l1 - l2 - l3, S4);
	sz_cat(dest, dest_sz - l1 - l2 - l3 - l4, S5);
	sz_cat(dest, dest_sz - l1 - l2 - l3 - l4 - l5, S6);
	return dest;
}

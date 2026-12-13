#include "stdafx.h"
#include "u_string.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string_view>

u_string u_string::vset(const char* format, va_list arg_list)
{
	string4096 buf{};
	const int len = std::vsnprintf(buf, sizeof(buf) - 1, format, arg_list);
	buf[sizeof(buf) - 1] = '\0';
	if (len > 0)
		assign(buf);
	else
		clear();
	return *this;
}

u_string u_string::sz_replace_file_ext(const char* src, const char* ext)
{
	if (!src)
	{
		clear();
		return *this;
	}

	const std::string_view sv(src);
	const size_t dot_pos = sv.rfind('.');
	const std::string_view stem = (dot_pos != std::string_view::npos) ? sv.substr(0, dot_pos) : sv;

	assign(stem.data(), stem.size());
	if (ext && *ext)
		append(ext);
	return *this;
}

u32 u_string::find_first_not_of(const char* delims, int delims_len)
{
	if (!delims || delims_len <= 0)
		return 0;

	const std::string_view delim_sv(delims, static_cast<size_t>(delims_len));
	const size_t pos = inherited::find_first_not_of(delim_sv);
	return (pos == inherited::npos) ? static_cast<u32>(size()) : static_cast<u32>(pos);
}

u_string u_string::trim()
{
	constexpr std::string_view whitespace = " \t\r\n";
	const size_t first = inherited::find_first_not_of(whitespace);
	if (first == inherited::npos)
	{
		clear();
		return *this;
	}

	const size_t last = inherited::find_last_not_of(whitespace);
	*this = u_string(substr(first, last - first + 1).c_str());
	return *this;
}

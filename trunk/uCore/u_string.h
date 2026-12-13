#pragma once

#include <cctype>
#include <string>

class u_string : public std::basic_string<char, std::char_traits<char>, u_alloc<char>>
{
private:
	typedef std::basic_string<char, std::char_traits<char>, u_alloc<char>> inherited;
public:
	u_string() { assign(""); }
	u_string(const char* rhs) { assign(rhs ? rhs : ""); }

	u_string vset(const char* format, va_list arg_list);
	u_string sz_replace_file_ext(const char* src, const char* ext);

	u_string set(const char* format, ...)
	{
		va_list va;
		va_start(va, format);
		u_string result = vset(format, va);
		va_end(va);
		return result;
	}

	u_string lwr()
	{
		for (auto& ch : *this)
			ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		return *this;
	}

	u32 find_first_not_of(const char* delims, int delims_len);
	u_string trim();
	u_string& operator=(const char* rhs)
	{
		assign(rhs ? rhs : "");
		return *this;
	}
};

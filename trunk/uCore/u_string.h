#pragma once

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string_view>

UCORE_API void* u_string_realloc(void* ptr, size_t size, const char* tag);

// Fixed-capacity wide SSO string matching 2014 uCore layout (wsz_string<64> = 128 bytes).
template <int _buf_size>
struct wsz_string
{
	wchar_t _data[_buf_size]{};

	wsz_string() { _data[0] = L'\0'; }
	wsz_string(const wchar_t* s) { assign(s); }

	wsz_string& assign(const wchar_t* s)
	{
		if (!s)
		{
			_data[0] = L'\0';
			return *this;
		}
		wcsncpy_s(_data, _buf_size, s, _TRUNCATE);
		return *this;
	}

	const wchar_t* c_str() const { return _data; }
	wchar_t* data() { return _data; }
};

// Small-buffer-optimized string matching 2014 uCore layout (sizeof(u_string<32>) == 48).
template <int _buf_size = 32>
struct u_string
{
	char* ptr;
	u16 capacity;
	u16 count;
	u32 buf[(_buf_size + 3) / 4];

	static constexpr size_t npos = static_cast<size_t>(-1);

	u_string()
		: ptr(nullptr)
		, capacity(static_cast<u16>(_buf_size))
		, count(0)
	{
		buf[0] = 0;
	}

	u_string(const char* rhs)
		: ptr(nullptr)
		, capacity(static_cast<u16>(_buf_size))
		, count(0)
	{
		buf[0] = 0;
		if (rhs)
			assign(rhs, static_cast<int>(std::strlen(rhs)));
	}

	u_string(const char* buff, u32 len)
		: ptr(nullptr)
		, capacity(static_cast<u16>(_buf_size))
		, count(0)
	{
		buf[0] = 0;
		if (buff && len)
			assign(buff, static_cast<int>(len));
	}

	u_string(const u_string& str)
		: ptr(nullptr)
		, capacity(static_cast<u16>(_buf_size))
		, count(0)
	{
		buf[0] = 0;
		if (str.count)
			assign(str.c_str(), str.count);
	}

	~u_string()
	{
		if (ptr)
			u_string_realloc(ptr, 0, "u_string");
		ptr = nullptr;
		capacity = static_cast<u16>(_buf_size);
		count = 0;
	}

	u_string& operator=(const u_string& rhs)
	{
		if (this != &rhs)
		{
			if (rhs.count)
				assign(rhs.c_str(), rhs.count);
			else
				clear();
		}
		return *this;
	}

	u_string& operator=(const char* rhs)
	{
		if (rhs)
			assign(rhs, static_cast<int>(std::strlen(rhs)));
		else
			clear();
		return *this;
	}

	void reserve_uninit(int new_size)
	{
		const u32 needed = static_cast<u32>(new_size) + 1;
		if (needed <= capacity)
			return;

		u32 new_cap = capacity;
		while (new_cap < needed)
			new_cap *= 2;
		if (new_cap > 0xFFFFu)
			new_cap = 0xFFFFu;

		char* old_buf = data();
		char* new_ptr = static_cast<char*>(u_string_realloc(ptr, new_cap, "u_string"));
		if (!ptr && count)
			std::memcpy(new_ptr, old_buf, count + 1);
		ptr = new_ptr;
		capacity = static_cast<u16>(new_cap);
	}

	u_string& assign(const char* buff, int sz)
	{
		if (!buff || sz <= 0)
		{
			clear();
			return *this;
		}
		const u32 u_sz = static_cast<u32>(sz);
		reserve_uninit(static_cast<int>(u_sz));
		char* dst = data();
		std::memcpy(dst, buff, u_sz);
		dst[u_sz] = '\0';
		count = static_cast<u16>(u_sz);
		return *this;
	}

	u_string& assign(const char* buff)
	{
		return buff ? assign(buff, static_cast<int>(std::strlen(buff))) : (clear(), *this);
	}

	u_string& assign(const char* first, const char* last)
	{
		return (first && last && last >= first)
			? assign(first, static_cast<int>(last - first))
			: (clear(), *this);
	}

	const char* c_str() const { return (capacity <= _buf_size) ? reinterpret_cast<const char*>(buf) : ptr; }
	char* data() { return (capacity <= _buf_size) ? reinterpret_cast<char*>(buf) : ptr; }
	u32 size() const { return count; }
	u32 length() const { return count; }
	bool empty() const { return count == 0; }

	void clear()
	{
		count = 0;
		data()[0] = '\0';
	}

	char operator[](size_t id) const { return c_str()[id]; }
	char& operator[](size_t id) { return data()[id]; }

	bool operator==(const u_string& rhs) const
	{
		return count == rhs.count && std::memcmp(c_str(), rhs.c_str(), count) == 0;
	}
	bool operator!=(const u_string& rhs) const { return !(*this == rhs); }
	bool operator<(const u_string& rhs) const { return std::strcmp(c_str(), rhs.c_str()) < 0; }

	bool operator==(const char* rhs) const { return rhs && std::strcmp(c_str(), rhs) == 0; }
	bool operator!=(const char* rhs) const { return !(*this == rhs); }

	u_string& append(const char* s, size_t len)
	{
		if (!s || len == 0)
			return *this;
		const u32 new_count = static_cast<u32>(count + len);
		reserve_uninit(static_cast<int>(new_count));
		char* dst = data();
		std::memcpy(dst + count, s, len);
		dst[new_count] = '\0';
		count = static_cast<u16>(new_count);
		return *this;
	}

	u_string& append(const char* s)
	{
		return s ? append(s, std::strlen(s)) : *this;
	}

	void push_back(char c)
	{
		append(&c, 1);
	}

	u_string& operator+=(const char* s) { return append(s); }
	u_string& operator+=(char c) { push_back(c); return *this; }
	u_string& operator+=(const u_string& rhs) { return append(rhs.c_str(), rhs.count); }

	u_string operator+(const char* rhs) const
	{
		u_string res(*this);
		res.append(rhs);
		return res;
	}

	u_string operator+(const u_string& rhs) const
	{
		u_string res(*this);
		res.append(rhs.c_str(), rhs.count);
		return res;
	}

	u_string substr(size_t pos, size_t len = npos) const
	{
		if (pos >= count)
			return u_string();
		const size_t actual = std::min(len, static_cast<size_t>(count) - pos);
		return u_string(c_str() + pos, static_cast<u32>(actual));
	}

	size_t find(char c, size_t pos = 0) const
	{
		const std::string_view sv(c_str(), count);
		return sv.find(c, pos);
	}

	size_t find(const char* s, size_t pos = 0) const
	{
		if (!s)
			return npos;
		const std::string_view sv(c_str(), count);
		return sv.find(s, pos);
	}

	size_t rfind(char c, size_t pos = npos) const
	{
		const std::string_view sv(c_str(), count);
		return sv.rfind(c, pos);
	}

	u32 find_first_not_of(const char* delims, int delims_len) const
	{
		if (!delims || delims_len <= 0)
			return 0;
		const std::string_view sv(c_str(), count);
		const std::string_view delim_sv(delims, static_cast<size_t>(delims_len));
		const size_t pos = sv.find_first_not_of(delim_sv);
		return (pos == std::string_view::npos) ? count : static_cast<u32>(pos);
	}

	u_string vset(const char* format, va_list arg_list)
	{
		string4096 tmp{};
		const int len = std::vsnprintf(tmp, sizeof(tmp) - 1, format, arg_list);
		tmp[sizeof(tmp) - 1] = '\0';
		if (len > 0)
			assign(tmp, len);
		else
			clear();
		return *this;
	}

	u_string set(const char* format, ...)
	{
		va_list va;
		va_start(va, format);
		u_string result = vset(format, va);
		va_end(va);
		return result;
	}

	u_string sz_replace_file_ext(const char* src, const char* ext)
	{
		if (!src)
		{
			clear();
			return *this;
		}
		const std::string_view sv(src);
		const size_t dot_pos = sv.rfind('.');
		const std::string_view stem = (dot_pos != std::string_view::npos) ? sv.substr(0, dot_pos) : sv;
		assign(stem.data(), static_cast<int>(stem.size()));
		if (ext && *ext)
			append(ext);
		return *this;
	}

	u_string lwr()
	{
		char* d = data();
		for (u16 i = 0; i < count; ++i)
			d[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(d[i])));
		return *this;
	}

	u_string trim()
	{
		constexpr std::string_view whitespace = " \t\r\n";
		const std::string_view sv(c_str(), count);
		const size_t first = sv.find_first_not_of(whitespace);
		if (first == std::string_view::npos)
		{
			clear();
			return *this;
		}
		const size_t last = sv.find_last_not_of(whitespace);
		*this = substr(first, last - first + 1);
		return *this;
	}
};

static_assert(sizeof(u_string<32>) == 48, "u_string<32> must match 2014 ABI size (48 bytes)");
static_assert(sizeof(wsz_string<64>) == 128, "wsz_string<64> must match 2014 ABI size (128 bytes)");

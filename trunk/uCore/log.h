#pragma once

UCORE_API void slog(const char* s);
UCORE_API void rlog(const char* format, ...);

typedef void (*LogCallback)(LPCSTR string);

UCORE_API void log_add_callback(LogCallback callback);
UCORE_API void log_clear_callbacks();
UCORE_API void log_lock();
UCORE_API void log_unlock();
UCORE_API str_shared log_flush();
UCORE_API u_vector32<str_shared, allocator_t, u32>& log_file();

class UCORE_API logger : public threading::mutex
{
public:
	str_shared fname;
	u_vector32<str_shared, allocator_t, u32> strings;
	u_vector<LogCallback> callbacks;
protected:
	bool flush_forced;
public:
	logger();
	~logger();
	void add(const char* split);
	void flush_to_hdd();
};
static_assert(sizeof(logger) == 128, "logger must be 128 bytes");

extern logger* Log;
extern UCORE_API string_path log_fname;

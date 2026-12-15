#include "stdafx.h"
#include "libtimer.h"

namespace
{
	u64 get_qpc_freq()
	{
		if (platform.qpc.per_second)
			return platform.qpc.per_second;
		LARGE_INTEGER freq{};
		QueryPerformanceFrequency(&freq);
		return freq.QuadPart ? static_cast<u64>(freq.QuadPart) : 10000000ull;
	}
}

timing::timer::timer() : _start(0)
{
}

void timing::timer::start()
{
	LARGE_INTEGER counter{};
	QueryPerformanceCounter(&counter);
	_start = static_cast<u64>(counter.QuadPart);
}

u32 timing::timer::get_elapsed_ms() const
{
	LARGE_INTEGER counter{};
	QueryPerformanceCounter(&counter);
	return static_cast<u32>(1000ull * (static_cast<u64>(counter.QuadPart) - _start) / get_qpc_freq());
}

float timing::timer::get_elapsed_sec() const
{
	LARGE_INTEGER counter{};
	QueryPerformanceCounter(&counter);
	const u64 elapsed = static_cast<u64>(counter.QuadPart) - _start;
	return static_cast<float>(static_cast<double>(elapsed) / static_cast<double>(get_qpc_freq()));
}

u64 timing::timer::get_elapsed_ticks() const
{
	LARGE_INTEGER counter{};
	QueryPerformanceCounter(&counter);
	return static_cast<u64>(counter.QuadPart) - _start;
}

u64 timing::timer::get_elapsed_us() const
{
	LARGE_INTEGER counter{};
	QueryPerformanceCounter(&counter);
	return 1000000ull * (static_cast<u64>(counter.QuadPart) - _start) / get_qpc_freq();
}

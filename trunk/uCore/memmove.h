#pragma once

#include <cstring>

// Wrapper around standard memmove/memcpy matching original uCore memmove.h.
inline void u_memmove(void* dst, const void* src, size_t size)
{
	if (size)
		std::memmove(dst, src, size);
}

inline void u_memcpy(void* dst, const void* src, size_t size)
{
	if (size)
		std::memcpy(dst, src, size);
}

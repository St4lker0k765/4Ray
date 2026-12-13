#include "stdafx.h"
#include "u_string.h"

void* u_string_realloc(void* ptr, size_t size, const char* tag)
{
	return memory().main_realloc(ptr, size, 0, tag, false);
}

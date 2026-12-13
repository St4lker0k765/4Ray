#include "stdafx.h"
#include "libmmgr.h"
#include "tlsf.h"

suballocator::suballocator(u32 memsize_) : memsize(memsize_)
{
	R_ASSERT(memsize_ >= 1024);
	newpool();
}

suballocator::~suballocator()
{
	for (void* pool : pools)
		memory()->main_realloc(pool, 0, 0, "suballocator", false);
	pools.clear();
}

void suballocator::newpool()
{
	void* poolmem = memory()->main_realloc(nullptr, memsize, 0x80u, "suballocator", false);
	R_ASSERT(poolmem);
	tlsf_create_with_pool(poolmem, memsize);
	pools.push_back(poolmem);
}

void suballocator::allocate(void** pptr, u32 size)
{
	for (void* pool : pools)
	{
		if (void* mem = tlsf_malloc(pool, size))
		{
			*pptr = mem;
			return;
		}
	}

	newpool();
	void* mem = tlsf_malloc(pools.back(), size);
	R_ASSERT(mem);
	*pptr = mem;
}

void suballocator::deallocate(void** pptr)
{
	void* ptr = *pptr;
	*pptr = nullptr;
	R_ASSERT(ptr);

	const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
	for (void* pool : pools)
	{
		const uintptr_t base = reinterpret_cast<uintptr_t>(pool);
		if (addr > base && addr < base + memsize)
		{
			tlsf_free(pool, ptr);
			return;
		}
	}

	debug::fatal("! Invalid pointer passed to suballocator::deallocate [%x]", static_cast<u32>(addr));
}

u32 suballocator::stats() const
{
	return memsize * static_cast<u32>(pools.size());
}

#include "stdafx.h"
#include "libmmgr.h"
#include "tlsf.h"

namespace
{
	struct spin_guard
	{
		threading::spin_lock* lock_ptr;
		explicit spin_guard(threading::spin_lock* lock) : lock_ptr(lock)
		{
			if (lock_ptr)
				lock_ptr->lock();
		}
		~spin_guard()
		{
			if (lock_ptr)
				lock_ptr->unlock();
		}
	};
}

u_memory::poolreg::poolreg()
	: desc(nullptr), pool(nullptr), memblock(nullptr), memsize(0)
{
}

u64 u_memory::pool_block_size(void* ptr)
{
	return tlsf_block_size(ptr);
}

void* u_memory::pool_create(const char* desc, u64 size, void* memblk)
{
	lock();
	u_memory::poolreg r{};
	r.desc = desc;
	r.memsize = size;
	r.memblock = memblk;
	if (!memblk)
	{
		if (size > 0x4000000)
		{
			r.memblock = HeapAlloc(GetProcessHeap(), 0, static_cast<SIZE_T>(r.memsize));
			R_ASSERT2(r.memblock, "download more ram");
		}
		else
		{
			r.memblock = tlsf_memalign(pools.front().pool, 0x80u, static_cast<size_t>(r.memsize));
		}
	}
	r.pool = tlsf_create_with_pool(r.memblock, static_cast<size_t>(r.memsize));
	pools.push_back(r);
	unlock();
	return r.pool;
}

void u_memory::pool_destroy(void* pool)
{
	if (!pools.size())
		return;

	for (u32 i = 0; i < pools.size(); ++i)
	{
		if (pool == pools[i].pool)
		{
			const u_memory::poolreg target = pools[i];
			tlsf_destroy(target.pool);
			if (target.memsize > 0x4000000)
				HeapFree(GetProcessHeap(), 0, target.memblock);
			else
				tlsf_free(pools.front().pool, target.memblock);

			pools.erase(i);
			break;
		}
	}
}

char* u_memory::pool_realloc(void* pool, char* p, size_t size, u64 align, const char* _, bool allow_out_of_memory)
{
	u64 current_size = 0;
	u64 current_mblock = 0;
	threading::spin_lock* current_lock = nullptr;
	for (u32 i = 0; i < pools.size(); ++i)
	{
		if (pools[i].pool == pool)
		{
			current_size = pools[i].memsize;
			current_mblock = reinterpret_cast<u64>(pools[i].memblock);
			current_lock = &pools[i].lock;
			break;
		}
	}

	if (p)
	{
		R_ASSERT(reinterpret_cast<uintptr_t>(p) >= current_mblock);
		R_ASSERT(reinterpret_cast<uintptr_t>(p) < (current_mblock + current_size));
	}

	spin_guard guard(current_lock);

	if (!size)
	{
		if (p)
		{
			if (debug)
				debug->_free(p);
			tlsf_free(pool, p);
		}
		return nullptr;
	}

	if ((size & 0xFu) != 0)
		align = 4;

	if (p)
	{
		const size_t old_size = tlsf_block_size(p);
		if (size >= old_size)
		{
			char* new_p = (align < 0x10)
				? static_cast<char*>(tlsf_malloc(pool, size))
				: static_cast<char*>(tlsf_memalign(pool, static_cast<size_t>(align), size));
			if (debug && new_p)
				debug->_alloc(new_p, static_cast<u32>(size), _);

			if (new_p)
			{
				memcpy(new_p, p, (size < old_size) ? size : old_size);
				if (debug)
					debug->_free(p);
				tlsf_free(pool, p);
				p = new_p;
			}
		}
		return p;
	}

	char* result = (align < 0x10)
		? static_cast<char*>(tlsf_malloc(pool, size))
		: static_cast<char*>(tlsf_memalign(pool, static_cast<size_t>(align), size));
	if (!result)
	{
		if (allow_out_of_memory)
			return nullptr;
		_stats(false, false);
		debug::fatal("! out of memory");
	}

	if (debug)
		debug->_alloc(result, static_cast<u32>(size), _);

	return result;
}

void u_memory::pool_validate(void* pool)
{
	lock();
	tlsf_check_pool(pool);
	unlock();
}

void u_memory::pools0info(void*, u64* memsize)
{
	if (memsize && pools.size())
		*memsize = pools.front().memsize;
}

#include "stdafx.h"
#include "libmmgr.h"
#include "tlsf.h"
#include <malloc.h>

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

u32 u_memory::pool_block_size(void* ptr)
{
	if (!ptr)
		return 0u;
	for (u32 i = 0; i < pools.size(); ++i)
	{
		if (pools[i].memblock)
		{
			const u8* base = static_cast<const u8*>(pools[i].memblock);
			const u8* p = static_cast<const u8*>(ptr);
			if (p >= base && p < base + pools[i].memsize)
				return static_cast<u32>(tlsf_block_size(ptr));
		}
	}
	return static_cast<u32>(_aligned_msize(ptr, 16, 0));
}

void u_memory::dbg_dump_pools()
{
	for (u32 i = 0; i < pools.size(); ++i)
	{
		char b[256];
		sprintf_s(b, "POOL[%u] desc=%s pool=%p blk=%p size=%llu\n", i, pools[i].desc ? pools[i].desc : "?", pools[i].pool, pools[i].memblock, static_cast<unsigned long long>(pools[i].memsize));
		OutputDebugStringA(b);
	}
}

void* u_memory::pool_create(const char* desc, u64 size, void* memblk)
{
	lock();
	u_memory::poolreg r{};
	r.desc = desc;
	r.memsize = size;
	if (!memblk && size > 0 && !pools.empty())
		memblk = _aligned_malloc(static_cast<size_t>(size), 16);
	r.memblock = memblk;
	r.pool = memblk ? tlsf_create_with_pool(memblk, static_cast<size_t>(size)) : nullptr;
	pools.push_back(r);
	unlock();
	return r.pool;
}

void u_memory::pool_destroy(void* pool)
{
	if (!pools.size())
		return;

	lock();
	for (u32 i = 0; i < pools.size(); ++i)
	{
		if (pool == pools[i].pool)
		{
			if (pools[i].pool && pools[i].memblock)
				tlsf_destroy(pools[i].pool);
			pools.erase(i);
			break;
		}
	}
	unlock();
}

void* u_memory::pool_realloc(void* pool, void* p, size_t size, u64 align, const char* _, bool allow_out_of_memory)
{
	// A pointer may belong to another TLSF pool (xmem/rmem): route it back to its owner.
	if (p)
	{
		for (u32 i = 0; i < pools.size(); ++i)
		{
			const poolreg& r = pools[i];
			if (!r.memblock || !r.pool)
				continue;
			const u8* base = static_cast<const u8*>(r.memblock);
			const u8* q = static_cast<const u8*>(p);
			if (q >= base && q < base + r.memsize)
			{
				pool = r.pool;
				break;
			}
		}
	}
	if (pool)
	{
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

		const size_t eff_align = (align > 8) ? static_cast<size_t>(align) : 8u;
		void* result = nullptr;
		if (p)
		{
			if (debug)
				debug->_free(p);
			result = tlsf_realloc(pool, p, size);
			if (result && (reinterpret_cast<uintptr_t>(result) & (eff_align - 1)) != 0)
			{
				void* aligned = tlsf_memalign(pool, eff_align, size);
				if (aligned)
				{
					const size_t old_sz = tlsf_block_size(result);
					memcpy(aligned, result, old_sz < size ? old_sz : size);
					tlsf_free(pool, result);
					result = aligned;
				}
				else
				{
					result = nullptr;
				}
			}
		}
		else
		{
			result = (eff_align > 8) ? tlsf_memalign(pool, eff_align, size) : tlsf_malloc(pool, size);
			if (result)
				std::memset(result, 0, size);
		}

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

	if (!size)
	{
		if (p)
		{
			if (debug)
				debug->_free(p);
			_aligned_free(p);
		}
		return nullptr;
	}

	const size_t eff_align = (align > 16) ? static_cast<size_t>(align) : 16u;

	if (p)
	{
		if (debug)
			debug->_free(p);
		void* new_p = _aligned_realloc(p, size, eff_align);
		if (!new_p)
		{
			if (allow_out_of_memory)
				return nullptr;
			_stats(false, false);
			debug::fatal("! out of memory");
		}
		if (debug)
			debug->_alloc(new_p, static_cast<u32>(size), _);
		return new_p;
	}

	void* result = _aligned_malloc(size, eff_align);
	if (!result)
	{
		if (allow_out_of_memory)
			return nullptr;
		_stats(false, false);
		debug::fatal("! out of memory");
	}
	std::memset(result, 0, size);

	if (debug)
		debug->_alloc(result, static_cast<u32>(size), _);

	return result;
}

void u_memory::pool_validate(void*)
{
}

void u_memory::pools0info(void*, u64* memsize)
{
	if (memsize && pools.size())
		*memsize = pools.front().memsize;
}

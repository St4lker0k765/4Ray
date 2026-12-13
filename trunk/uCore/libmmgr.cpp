#include "stdafx.h"
#include "libmmgr.h"
#include "tlsf.h"

namespace
{
	void trim_system_memory()
	{
		if (g_string_container)
			g_string_container->clean();

		if (g_shared_memory_container)
			g_shared_memory_container->clean();

		_heapmin();
		HeapCompact(GetProcessHeap(), 0);
		RegFlushKey(HKEY_CLASSES_ROOT);
		RegFlushKey(HKEY_CURRENT_USER);
		SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
	}
}

u_memory* memInstance = nullptr;
UCORE_API u_memory& memory()
{
	if (!memInstance)
		memInstance = new u_memory();
	return *memInstance;
}

u_memory::u_memory() : threading::mutex("global-heap")
{
	void* pool = pool_create("global", 0x50000000u, nullptr);
	R_ASSERT(pool == pools.front().pool);

	debug = nullptr;
	if (strstr(GetCommandLineA(), "-memdbg"))
		debug = new mem_debugger();
	stat_calls = 0;
}

u_memory::u_memory(const u_memory* other) : threading::mutex("global-heap")
{
	_os = other->_os;
	pools = other->pools;
	tstacks = other->tstacks;
	debug = other->debug;
	stat_calls = other->stat_calls;
}

u_memory::~u_memory()
{
	delete debug;
	tstacks.clear();
	pools.clear();
}

void u_memory::thread_attach()
{
	u64 stack[7]{};
	MEMORY_BASIC_INFORMATION inf{};
	const size_t sz = VirtualQuery(stack, &inf, sizeof(inf));
	R_ASSERT(sz == sizeof(inf));

	tstack s{};
	s.min = reinterpret_cast<u64>(inf.AllocationBase);
	s.max = reinterpret_cast<u64>(inf.BaseAddress) + inf.RegionSize;
	s.tid = GetCurrentThreadId();
	tstacks.push_back(s);
}

void u_memory::thread_detach()
{
	const u32 tid = GetCurrentThreadId();
	for (u32 i = 0; i < tstacks.size(); ++i)
	{
		if (tstacks[i].tid == tid)
		{
			tstacks.erase(i);
			break;
		}
	}
}

bool u_memory::ptr_on_stack(u64 p)
{
	for (u32 i = 0; i < tstacks.size(); ++i)
	{
		if (tstacks[i].min < p && tstacks[i].max > p)
			return true;
	}
	return false;
}

const u_memory::poolreg u_memory::front_pool()
{
	return pools.front();
}

struct dbg_alloc_rec { void* p; u64 size; u64 align; void* caller; const char* tag; };
static dbg_alloc_rec g_dbg_ring[8192];
static volatile long g_dbg_ring_idx = 0;
extern "C" UCORE_API void dbg_alloc_lookup(void* p)
{
	for (int i = 0; i < 8192; ++i)
		if (g_dbg_ring[i].p == p)
		{
			char b[256];
			sprintf_s(b, "ALLOC-REC p=%p size=%llu align=%llu caller=%p tag=%s\n", p, g_dbg_ring[i].size, g_dbg_ring[i].align, g_dbg_ring[i].caller, g_dbg_ring[i].tag ? g_dbg_ring[i].tag : "?");
			OutputDebugStringA(b);
			return;
		}
	{
		char b[128];
		sprintf_s(b, "ALLOC-REC not found in main_realloc ring (p=%p)\n", p);
		OutputDebugStringA(b);
	}
	memory().dbg_dump_pools();
}

void* u_memory::main_realloc(void* ptr, u64 size, u64 align, const char* _, bool allow_out_of_memory)
{
	++stat_calls;

	lock();
	void* alloc = pool_realloc(pools.front().pool, static_cast<char*>(ptr), size, align, _, allow_out_of_memory);
	unlock();
	if (size && alloc)
	{
		long i = _InterlockedIncrement(&g_dbg_ring_idx) & 8191;
		g_dbg_ring[i] = { alloc, size, align, _ReturnAddress(), _ };
	}

	return alloc;
}

u32 u_memory::mblock_size(void* ptr, u32)
{
	return static_cast<u32>(tlsf_block_size(ptr));
}

void u_memory::_compact(int)
{
	trim_system_memory();
}

void u_memory::_dump()
{
	trim_system_memory();
	if (debug)
		debug->dump();
}

void u_memory::_dump_prepare()
{
	trim_system_memory();
	if (debug)
		debug->dump_prepare();
}

void u_memory::_heap(void** memblock, u64* memsize)
{
	*memblock = nullptr;
	*memsize = 0;
	if (pools.size())
	{
		*memblock = pools.front().memblock;
		*memsize = pools.front().memsize;
	}
}

void u_memory::_loss()
{
	trim_system_memory();
	if (debug)
		debug->loss();
}

void u_memory::_state_diff(u32 state_id)
{
	trim_system_memory();
	if (debug)
		debug->state_diff(state_id);
}

u32 u_memory::_state_pointer()
{
	trim_system_memory();
	if (debug)
		return static_cast<u32>(debug->state_pointer());
	return static_cast<u32>(-1);
}

void u_memory::_stats(bool output_debug_string, bool)
{
	trim_system_memory();

	u64 load[2]{};
	lock();
	tlsf_walk_pool(pools.front().pool, nullptr, load);
	unlock();

	const u64 size = pools.front().memsize;
	const double load_pct = size ? (static_cast<double>(load[0]) * 100.0 / static_cast<double>(size)) : 0.0;
	rlog(
		"- pool (%10s): %2.1f load : %lluK total, %lluK used, %lluK largest block, %lluK str_shared",
		pools.front().desc,
		load_pct,
		size * 1024,
		load[0] * 1024,
		load[1] * 1024,
		g_string_container ? (g_string_container->stats() * 1024) : 0ull);

	if (output_debug_string)
	{
		string_path str{};
		sprintf_s(
			str,
			sizeof(str),
			"- pool (%10s): %2.1f load : %lluK total, %lluK used, %lluK free, %lluK largest block, %lluK str_shared\n",
			pools.front().desc,
			load_pct,
			size * 1024,
			load[0] * 1024,
			(size - load[0]) * 1024,
			load[1] * 1024,
			g_string_container ? (g_string_container->stats() * 1024) : 0ull);
		OutputDebugStringA(str);
	}
}

u64 u_memory::_usage(u32*, u32*)
{
	if (g_string_container)
		g_string_container->integrity();

	if (g_shared_memory_container)
		g_shared_memory_container->integrity();

	R_ASSERT(_HEAPOK == _heapchk());
	return 0;
}

u64 u_memory::_usage_2(u64* total, u64* largest_block)
{
	trim_system_memory();

	u64 load[5]{};
	lock();
	tlsf_walk_pool(pools.front().pool, nullptr, load);
	unlock();

	if (total)
		*total = pools.front().memsize;

	if (largest_block)
		*largest_block = load[1];

	return load[0];
}

void* xmem_pool = nullptr;
threading::mutex xmem_lock;

#define XMEM_SIZE 0x8000000u

void u_memory::xmem_enable()
{
	xmem_lock.lock();
	if (!xmem_pool)
	{
		void* alloc = main_realloc(nullptr, XMEM_SIZE, 0x10u, "xmem", false);
		if (alloc)
			xmem_pool = pool_create("xmem", XMEM_SIZE, alloc);
	}
	xmem_lock.unlock();
}

void u_memory::xmem_free(void* ptr, const char* _)
{
	xmem_realloc(static_cast<char*>(ptr), 0, 0, _);
}

char* u_memory::xmem_realloc_aligned(char* ptr, u64 size, const char* _)
{
	return static_cast<char*>(xmem_realloc(ptr, (size + 63ull) & ~63ull, 0x40u, _));
}

void* u_memory::xmem_realloc(void* ptr, u64 size, u64 align, const char* _)
{
	if (!xmem_pool)
		return main_realloc(ptr, size, align, _, false);

	const bool in_xmem = ptr >= xmem_pool && static_cast<const char*>(ptr) <= static_cast<const char*>(xmem_pool) + XMEM_SIZE;
	if (!size)
	{
		if (in_xmem)
		{
			xmem_lock.lock();
			void* res = pool_realloc(xmem_pool, ptr, 0, align, _, false);
			xmem_lock.unlock();
			return res;
		}
		return static_cast<char*>(main_realloc(ptr, 0, align, _, false));
	}

	if (ptr)
	{
		const u64 cur_size = mblock_size(ptr, 0);
		if (cur_size >= size)
			return ptr;

		void* new_ptr = xmem_realloc(nullptr, size, align, _);
		const size_t copy_bytes = static_cast<size_t>((cur_size < size) ? cur_size : size);
		memcpy(new_ptr, ptr, copy_bytes);
		xmem_realloc(ptr, 0, 0, _);
		return new_ptr;
	}

	lock();
	void* res = pool_realloc(xmem_pool, nullptr, size, align, _, true);
	unlock();
	if (res)
		return res;

	lock();
	res = pool_realloc(pools.front().pool, nullptr, size, align, _, true);
	unlock();
	return res;
}

void xmem_check()
{
}

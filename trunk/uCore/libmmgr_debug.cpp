#include "stdafx.h"
#include "libmmgr.h"
#include <dbghelp.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>

// Symbols provided by debug_callstack.cpp (currently 0 bytes awaiting IDA pseudocode).
extern EXCEPTION_POINTERS* exception;
void safe_copy(void* dst, const void* src, size_t sz);
u64 get_rbp();
u64 get_rip();
u64 get_rsp();
BOOL CALLBACK ReadProcessMemoryProc64(HANDLE hProcess, DWORD64 lpBaseAddress, PVOID lpBuffer, DWORD nSize, LPDWORD lpNumberOfBytesRead);
bool sym_ok();
void dump_callstack(LPCSTR* funcs, u64* addr, char* buf, size_t buf_sz, HANDLE proc, u32 max_frames);

namespace
{
	void __cdecl mem_debugger_worker_trampoline(void* param)
	{
		static_cast<mem_debugger*>(param)->_worker(nullptr);
	}
}

void stack_trace(const stack_tracer* t, void* outer_thread);

void stack_trace(u64 (*raddr)[12], void* outer_thread)
{
	stack_tracer tracer(raddr);
	stack_trace(&tracer, outer_thread);
}

void stack_trace(const stack_tracer* t, void* outer_thread)
{
	R_ASSERT(t && t->_addr);

	const HANDLE thread = outer_thread ? outer_thread : GetCurrentThread();
	CONTEXT context{};

	if (exception)
	{
		safe_copy(&context, exception->ContextRecord, sizeof(CONTEXT));
	}
	else if (outer_thread)
	{
		context.ContextFlags = CONTEXT_FULL;
		if (!GetThreadContext(outer_thread, &context))
			return;
	}
	else
	{
		context.Rbp = get_rbp();
		context.Rip = get_rip();
		context.Rsp = get_rsp();
	}

	STACKFRAME64 frame{};
	frame.AddrFrame.Offset = context.Rbp;
	frame.AddrPC.Offset = context.Rip;
	frame.AddrStack.Offset = context.Rsp;
	frame.AddrFrame.Mode = AddrModeFlat;
	frame.AddrPC.Mode = AddrModeFlat;
	frame.AddrStack.Mode = AddrModeFlat;

	u32 depth = 0;
	while (StackWalk64(
		IMAGE_FILE_MACHINE_AMD64,
		GetCurrentProcess(),
		thread,
		&frame,
		&context,
		ReadProcessMemoryProc64,
		reinterpret_cast<PFUNCTION_TABLE_ACCESS_ROUTINE64>(SymFunctionTableAccess64),
		reinterpret_cast<PGET_MODULE_BASE_ROUTINE64>(SymGetModuleBase64),
		nullptr) &&
		frame.AddrFrame.Offset)
	{
		if (depth > 0)
			(*t->_addr)[depth - 1] = static_cast<u32>(frame.AddrPC.Offset);
		if (++depth >= 13)
			return;
	}

	for (; depth < 13; ++depth)
	{
		if (depth > 0)
			(*t->_addr)[depth - 1] = 0;
	}
}

stack_tracer::stack_tracer(u64 (*addr)[12]) : _addr(addr) {}

mem_debugger::mem_debugger() : threading::mutex("mem_debugger")
{
	queue.readptr = 0;
	queue.counter = 0;
	enabled = 1;

	lock();

	records = static_cast<mem_debugger::record*>(_aligned_malloc(0x1000000u, 0x10u));
	R_ASSERT2(records, "not enough memory for records");

	infos = static_cast<mem_debugger::info*>(_aligned_malloc(0x1B000000u, 0x10u));
	R_ASSERT2(infos, "not enough memory for infos");

	count = 0;
	mt = 1;
	_alloc(this, 0, "the mem-debugger itself");
	if (mt)
		_beginthread(mem_debugger_worker_trampoline, 0, this);
	unlock();
}

void mem_debugger::_alloc(void* ptr, u32 size, const char* desc)
{
	R_ASSERT(ptr);
	R_ASSERT(u32(-1) != size);

	if (!enabled)
		return;

	mem_debugger::info I{};
	I.ptr = ptr;
	I.desc = desc;
	I.size = size;
	stack_trace(&I.addr, nullptr);

	if (mt)
		_append(&I);
	else
		_execute(&I);
}

void mem_debugger::_append(mem_debugger::info* I)
{
	while (true)
	{
		mem_debugger::info op{};
		qlock.lock();
		if (queue.write_tail(I))
			break;

		queue.read(&op);
		lock();
		qlock.unlock();
		R_ASSERT(op.ptr);
		_execute(&op);
		unlock();
	}
	qlock.unlock();
}

void mem_debugger::_free(void* ptr)
{
	if (!ptr || !enabled)
		return;

	mem_debugger::info I{};
	I.ptr = ptr;
	I.size = static_cast<u32>(-1);

	if (!mt)
		_execute(&I);
	else
		_append(&I);
}

void mem_debugger::dump()
{
	dump_memory(0xFFFFFFFFu, "u:\\memdump%d.csv");
}

void mem_debugger::dump_prepare()
{
	lock();
	cleanup();
	for (u32 i = 0; i < count; ++i)
	{
		mem_debugger::info* entry = &infos[i];
		if (IsBadReadPtr(entry->desc, 4u))
			entry->desc = "unknown";
		else
			entry->desc = _strdup(entry->desc);

		if (sym_ok())
		{
			string4096 buf{};
			dump_callstack(entry->funcs, entry->addr, buf, sizeof(buf), GetCurrentProcess(), 10);
		}
	}
	unlock();
}

void mem_debugger::state_diff(u32 state_id)
{
	dump_memory(state_id, "u:\\memdiff%d.csv");
}

mem_debugger::~mem_debugger()
{
	lock();
	dump_memory(0xFFFFFFFFu, "u:\\memdump%d.csv");
	_aligned_free(records);
	_aligned_free(infos);
	records = nullptr;
	infos = nullptr;
	count = 0;
	unlock();
}

void mem_debugger::_worker(void* /*__formal*/)
{
	while (true)
	{
		while (!queue.counter)
		{
			for (int i = 0; i < 256; ++i)
			{
				_mm_pause();
				_mm_pause();
				_mm_pause();
				_mm_pause();
			}
		}

		mem_debugger::info op{};
		qlock.lock();
		queue.read(&op);
		lock();
		qlock.unlock();
		if (op.ptr)
			_execute(&op);
		unlock();
	}
}

void mem_debugger::_execute(mem_debugger::info* I)
{
	lock();
	if (I->size != static_cast<u32>(-1))
	{
		if (count == 0x200000)
		{
			cleanup();
			if (count == 0x200000)
			{
				dump_memory(0xFFFFFFFFu, "u:\\memdump%d.csv");
				debug::fatal("mem_debug: buffer overflow");
			}
		}

		++mopid;
		records[count].ptr = I->ptr;
		infos[count].desc = I->desc;
		infos[count].size = I->size;
		std::copy_n(I->addr, 12, infos[count].addr);
		infos[count].mopid = mopid;
		++count;
		unlock();
		return;
	}

	R_ASSERT(count);
	void* target = I->ptr;
	bool found = false;
	for (u32 idx = count; idx > 0; --idx)
	{
		if (records[idx - 1].ptr == target)
		{
			records[idx - 1].ptr = nullptr;
			found = true;
			break;
		}
	}

	if (!found)
	{
		debug::fatal("mem_debug: double free");
	}
	else
	{
		while (count > 0 && records[count - 1].ptr == nullptr)
			--count;
	}

	unlock();
}

void mem_debugger::cleanup()
{
	lock();
	for (u32 i = 0; i < count; ++i)
		infos[i].ptr = records[i].ptr;

	auto* first = infos;
	auto* last = infos + count;
	auto* new_end = std::remove_if(first, last, [](const mem_debugger::info& entry) {
		return entry.ptr == nullptr;
	});

	count = static_cast<u32>(new_end - infos);
	for (u32 i = 0; i < count; ++i)
		records[i].ptr = infos[i].ptr;

	unlock();
}

void mem_debugger::dump_memory(u32 state_id, const char* filemask)
{
	static u32 dump_id = 0;

	lock();
	cleanup();
	++dump_id;

	char dest[4096]{};
	std::snprintf(dest, sizeof(dest), filemask, dump_id);
	const int hf = _open(dest, _O_WRONLY | _O_CREAT | _O_TRUNC, _S_IREAD | _S_IWRITE);
	R_ASSERT(hf > 0);

	u64 memblock = 0;
	u64 memsize = 0;
	memory()->pools0info(&memblock, &memsize);
	std::snprintf(dest, sizeof(dest), "allocation count:%d, begin:%08X, end:%08X\n", count, static_cast<u32>(memblock), static_cast<u32>(memblock + memsize));
	_write(hf, dest, static_cast<unsigned int>(std::strlen(dest)));

	const HANDLE process = GetCurrentProcess();
	const bool symbols_ready = sym_ok();

	for (u32 i = 0; i < count; ++i)
	{
		const auto& rec = records[i];
		auto& entry = infos[i];
		if (state_id == static_cast<u32>(-1) || entry.mopid > state_id)
		{
			if (IsBadReadPtr(entry.desc, 4u))
				entry.desc = "unknown";

			std::snprintf(dest, sizeof(dest), "*** %08X, %4d, %s\n", static_cast<u32>(reinterpret_cast<uintptr_t>(rec.ptr)), entry.size, entry.desc);
			_write(hf, dest, static_cast<unsigned int>(std::strlen(dest)));

			if (symbols_ready)
			{
				dump_callstack(entry.funcs, entry.addr, dest, sizeof(dest), process, '\n');
				for (u32 f = 2; f < 12; ++f)
				{
					if (entry.funcs[f])
					{
						_write(hf, entry.funcs[f], static_cast<unsigned int>(std::strlen(entry.funcs[f])));
						free(const_cast<char*>(entry.funcs[f]));
						entry.funcs[f] = nullptr;
					}
				}
			}
		}
	}

	_close(hf);
	unlock();
}

namespace
{
	struct loss_rec
	{
		str_shared name;
		u64 holes = 0;
		u64 size_debug = 0;
		u64 size_release = 0;
		u64 ctr = 0;
	};

	struct sym_rec
	{
		u64 loss = 0;
		u64 size = 0;
	};

	bool toploss(const loss_rec& a, const loss_rec& b)
	{
		const u64 la = a.ctr * a.holes;
		const u64 lb = b.ctr * b.holes;
		if (la == lb)
			return (a.ctr * a.size_release) > (b.ctr * b.size_release);
		return la > lb;
	}
}

void mem_debugger::loss()
{
	lock();
	cleanup();

	u64 total_mem = 0;
	u64 total_heap = 0;
	u64 struct_mem = 0;
	u64 holes_loss = 0;
	u_map<str_shared, loss_rec> mloss;

	for (u32 i = 0; i < count; ++i)
	{
		auto& entry = infos[i];
		if (IsBadReadPtr(entry.desc, 4u))
			entry.desc = "unknown";

		const u32 req_size = entry.size;
		u32 block_size = static_cast<u32>(memory()->mblock_size(records[i].ptr, 0));
		if (block_size < req_size)
			block_size = req_size;

		const char* desc = entry.desc;
		if ((std::strstr(desc, "struct") || std::strstr(desc, "class")) &&
			desc[std::strlen(desc) - 1] != '*')
		{
			struct_mem += req_size;
			str_shared key(desc);
			auto it = mloss.find(key);
			if (it == mloss.end())
			{
				loss_rec rec{};
				rec.name = key;
				rec.size_release = req_size;
				rec.size_debug = block_size;
				rec.holes = block_size > req_size ? (block_size - req_size) : 0;
				it = mloss.emplace(key, rec).first;
			}

			const u64 elem_sz = it->second.size_release ? it->second.size_release : 1;
			const u64 instances = std::max<u64>(1, req_size / elem_sz);
			it->second.ctr += instances;
			holes_loss += instances * it->second.holes;
		}

		total_mem += req_size;
		total_heap += block_size;
	}

	rlog("<<< memory loss >>>");
	rlog("total mem  = %5.1f M", static_cast<float>(total_mem) * (1.0f / (1024.0f * 1024.0f)));
	rlog("struct mem = %5.1f M", static_cast<float>(struct_mem) * (1.0f / (1024.0f * 1024.0f)));
	rlog("heap loss  = %5.1f M", static_cast<float>(total_heap - total_mem) * (1.0f / (1024.0f * 1024.0f)));
	rlog("holes loss = %5.1f M", static_cast<float>(holes_loss) * (1.0f / (1024.0f * 1024.0f)));

	u_vector<loss_rec> vloss;
	vloss.reserve(mloss.size());
	for (const auto& kv : mloss)
		vloss.push_back(kv.second);

	std::sort(vloss.begin(), vloss.end(), toploss);

	rlog("<<< struct loss >>>");
	rlog(" CTR  SIZE  HOLES  LOSS   NAME ");
	for (const auto& rec : vloss)
	{
		const float loss_kb = static_cast<float>(rec.holes * rec.ctr) / 1024.0f;
		rlog("%5llu %4llu   %3llu  %4.0fK   %s", rec.ctr, rec.size_release, rec.holes, loss_kb, rec.name.c_str());
	}

	unlock();
}

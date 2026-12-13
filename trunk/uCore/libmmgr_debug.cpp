#include "stdafx.h"
#include "libmmgr.h"
#include <dbghelp.h>
#include <process.h>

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

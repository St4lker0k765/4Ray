#include "stdafx.h"
#include <dbghelp.h>
#include <intrin.h>

EXCEPTION_POINTERS* exception = nullptr;

namespace
{
	struct sym_initializer
	{
		bool _sym_ok = false;

		sym_initializer()
		{
			SymSetOptions(0x16u);
			_sym_ok = SymInitialize(GetCurrentProcess(), nullptr, TRUE) != FALSE;
		}

		static const sym_initializer& instance()
		{
			static sym_initializer inst;
			return inst;
		}
	};
}

// Byte-wise copy used during exception callstack capture to avoid CRT dependencies.
void safe_copy(void* dst, const void* src, size_t sz)
{
	auto* d = static_cast<u8*>(dst);
	const auto* s = static_cast<const u8*>(src);
	for (size_t i = 0; i < sz; ++i)
		d[i] = s[i];
}

u64 get_rbp()
{
	return reinterpret_cast<u64>(_AddressOfReturnAddress());
}

u64 get_rip()
{
	return reinterpret_cast<u64>(_ReturnAddress());
}

u64 get_rsp()
{
	return reinterpret_cast<u64>(_AddressOfReturnAddress());
}

BOOL CALLBACK ReadProcessMemoryProc64(
	HANDLE /*hProcess*/,
	DWORD64 lpBaseAddress,
	PVOID lpBuffer,
	DWORD nSize,
	LPDWORD lpNumberOfBytesRead)
{
	SIZE_T bytes_read = 0;
	const BOOL result = ReadProcessMemory(
		GetCurrentProcess(),
		reinterpret_cast<LPCVOID>(lpBaseAddress),
		lpBuffer,
		nSize,
		&bytes_read);
	if (lpNumberOfBytesRead)
		*lpNumberOfBytesRead = static_cast<DWORD>(bytes_read);
	return result;
}

bool sym_ok()
{
	return sym_initializer::instance()._sym_ok;
}

// Resolves up to 12 stack frame addresses into formatted "file (line): symbol" strings.
void dump_callstack(LPCSTR* funcs, u64* addr, char* buf, size_t buf_sz, HANDLE proc, u32 delim)
{
	IMAGEHLP_LINE64 source_info{};
	source_info.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

	alignas(SYMBOL_INFO) u8 symbol_storage[sizeof(SYMBOL_INFO) + 256]{};
	auto* symbol_info = reinterpret_cast<SYMBOL_INFO*>(symbol_storage);
	symbol_info->SizeOfStruct = sizeof(SYMBOL_INFO);
	symbol_info->MaxNameLen = 256;

	for (u32 i = 0; i < 12; ++i)
	{
		funcs[i] = nullptr;
		const DWORD64 pc = addr[i];
		if (!pc)
			continue;

		DWORD displacement = 0;
		DWORD64 displacement64 = 0;
		const BOOL has_line = SymGetLineFromAddr64(proc, pc, &displacement, &source_info);
		const char* fn_name = SymFromAddr(proc, pc, &displacement64, symbol_info)
			? symbol_info->Name
			: "(Function name unavailable)";

		if (has_line)
		{
			std::snprintf(buf, buf_sz, "\t%s (%d): %s%c", source_info.FileName, source_info.LineNumber, fn_name, static_cast<int>(delim));
			funcs[i] = _strdup(buf);
		}
		else
		{
			std::snprintf(
				buf,
				buf_sz,
				"\t0x%.8x (File and line number not available): %s%c",
				static_cast<u32>(pc),
				fn_name,
				static_cast<int>(delim));
			funcs[i] = nullptr;
		}
	}
}

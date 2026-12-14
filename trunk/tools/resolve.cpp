#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#pragma comment(lib, "dbghelp.lib")

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: resolve <bin_or_pdb> <hex_rva>...\n"); return 1; }
    HANDLE hProc = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS);
    SymInitialize(hProc, nullptr, FALSE);
    DWORD64 base = 0x100000000ULL;
    if (!SymLoadModuleEx(hProc, nullptr, argv[1], nullptr, base, 0x2000000, nullptr, 0)) {
        printf("SymLoadModuleEx failed: %lu\n", GetLastError());
        return 1;
    }
    for (int i = 2; i < argc; ++i) {
        DWORD64 rva = strtoull(argv[i], nullptr, 16);
        DWORD64 addr = base + rva;
        char buf[sizeof(SYMBOL_INFO) + 512] = {};
        PSYMBOL_INFO sym = (PSYMBOL_INFO)buf;
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 511;
        DWORD64 disp = 0;
        IMAGEHLP_LINE64 line = { sizeof(line) };
        DWORD ldisp = 0;
        if (SymFromAddr(hProc, addr, &disp, sym)) {
            printf("0x%llX -> %s + 0x%llX", rva, sym->Name, disp);
        } else {
            printf("0x%llX -> ?", rva);
        }
        if (SymGetLineFromAddr64(hProc, addr, &ldisp, &line)) {
            printf("  (%s:%lu)", line.FileName, line.LineNumber);
        }
        printf("\n");
    }
    return 0;
}

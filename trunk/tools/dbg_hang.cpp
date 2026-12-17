#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <tlhelp32.h>
#include <dbghelp.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "user32.lib")

static void dump_all_threads(HANDLE hProc, DWORD pid, const char* symPath) {
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(hProc, (symPath && *symPath) ? symPath : nullptr, TRUE);

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnap == INVALID_HANDLE_VALUE) {
        printf("CreateToolhelp32Snapshot failed: %lu\n", GetLastError());
        return;
    }

    THREADENTRY32 te{};
    te.dwSize = sizeof(te);
    if (Thread32First(hSnap, &te)) {
        do {
            if (te.th32OwnerProcessID != pid) continue;
            HANDLE hThread = OpenThread(THREAD_GET_CONTEXT | THREAD_SUSPEND_RESUME | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
            if (!hThread) continue;

            SuspendThread(hThread);
            CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_FULL;
            if (GetThreadContext(hThread, &ctx)) {
                printf("\n=== Thread %lu (RIP=0x%llX) ===\n", te.th32ThreadID, (unsigned long long)ctx.Rip);
                STACKFRAME64 frame{};
                frame.AddrPC.Offset = ctx.Rip;
                frame.AddrPC.Mode = AddrModeFlat;
                frame.AddrFrame.Offset = ctx.Rsp;
                frame.AddrFrame.Mode = AddrModeFlat;
                frame.AddrStack.Offset = ctx.Rsp;
                frame.AddrStack.Mode = AddrModeFlat;

                CONTEXT ctxCopy = ctx;
                for (int i = 0; i < 40; ++i) {
                    if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, hProc, hThread, &frame, &ctxCopy,
                                     NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL))
                        break;
                    if (frame.AddrPC.Offset == 0) break;

                    DWORD64 addr = frame.AddrPC.Offset;
                    IMAGEHLP_MODULE64 mod{};
                    mod.SizeOfStruct = sizeof(mod);
                    const char* modName = "?";
                    if (SymGetModuleInfo64(hProc, addr, &mod)) modName = mod.ModuleName;

                    char buf[sizeof(SYMBOL_INFO) + 512]{};
                    PSYMBOL_INFO sym = (PSYMBOL_INFO)buf;
                    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
                    sym->MaxNameLen = 511;
                    DWORD64 disp = 0;
                    if (SymFromAddr(hProc, addr, &disp, sym)) {
                        IMAGEHLP_LINE64 line{};
                        line.SizeOfStruct = sizeof(line);
                        DWORD ldisp = 0;
                        if (SymGetLineFromAddr64(hProc, addr, &ldisp, &line)) {
                            printf("  [%02d] %s!%s+0x%llX (%s:%lu)\n", i, modName, sym->Name, (unsigned long long)disp, line.FileName, line.LineNumber);
                        } else {
                            printf("  [%02d] %s!%s+0x%llX (0x%llX)\n", i, modName, sym->Name, (unsigned long long)disp, (unsigned long long)addr);
                        }
                    } else {
                        printf("  [%02d] %s!0x%llX (base=0x%llX)\n", i, modName, (unsigned long long)addr, (unsigned long long)mod.BaseOfImage);
                    }
                }
            }
            ResumeThread(hThread);
            CloseHandle(hThread);
        } while (Thread32Next(hSnap, &te));
    }
    CloseHandle(hSnap);
    SymCleanup(hProc);
}

static BOOL CALLBACK enum_win_cb(HWND hwnd, LPARAM lp) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == (DWORD)lp && IsWindowVisible(hwnd)) {
        char title[256]{};
        GetWindowTextA(hwnd, title, sizeof(title));
        BOOL hung = IsHungAppWindow(hwnd);
        printf("HWND=0x%p title='%s' hung=%d\n", hwnd, title, hung ? 1 : 0);
    }
    return TRUE;
}

struct FindWinCtx {
    DWORD pid;
    const char* substr;
    HWND hwnd;
};

static BOOL CALLBACK find_win_cb(HWND hwnd, LPARAM lp) {
    auto* ctx = (FindWinCtx*)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == ctx->pid && IsWindowVisible(hwnd)) {
        char title[256]{};
        GetWindowTextA(hwnd, title, sizeof(title));
        if (!ctx->substr || strstr(title, ctx->substr)) {
            ctx->hwnd = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

static std::string join_path(const std::string& base, const char* rel) {
    if (base.empty() || base == ".") return rel;
    char last = base.back();
    if (last == '\\' || last == '/') return base + rel;
    return base + "\\" + rel;
}

static void print_usage(const char* prog) {
    printf(
        "Usage: %s [options] [mode] [wait_sec]\n"
        "Options:\n"
        "  --sdk-dir <path>    SDK root directory (default: %%METRO_SDK_DIR%% or '.')\n"
        "  --exe <path>        Path to uengine_m.exe (default: <sdk-dir>\\bin_x64\\uengine_m.exe)\n"
        "  --cwd <path>        Working directory for launched process (default: <sdk-dir>)\n"
        "  --sym-path <path>   Symbol search path for DbgHelp (default: <sdk-dir>\\bin_x64)\n"
        "  --args \"<args>\"     Custom command-line arguments (overrides mode defaults)\n"
        "  --mode <mode>       editor | editor_click | editor_dbg | game | game_key (default: editor)\n"
        "  --wait <sec>        Wait timeout in seconds before sampling threads (default: 20)\n"
        "  -h, --help          Show this help message\n",
        prog);
}

int main(int argc, char** argv) {
    std::string mode = "editor";
    std::string sdkDir;
    if (const char* envSdk = getenv("METRO_SDK_DIR")) {
        if (*envSdk) sdkDir = envSdk;
    }
    if (sdkDir.empty()) sdkDir = ".";

    std::string exePath;
    std::string cwdPath;
    std::string symPath;
    std::string customArgs;
    DWORD waitMs = 20000;
    int posIndex = 0;

    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(a, "--sdk-dir") == 0 && i + 1 < argc) {
            sdkDir = argv[++i];
        } else if (strcmp(a, "--exe") == 0 && i + 1 < argc) {
            exePath = argv[++i];
        } else if (strcmp(a, "--cwd") == 0 && i + 1 < argc) {
            cwdPath = argv[++i];
        } else if (strcmp(a, "--sym-path") == 0 && i + 1 < argc) {
            symPath = argv[++i];
        } else if (strcmp(a, "--args") == 0 && i + 1 < argc) {
            customArgs = argv[++i];
        } else if (strcmp(a, "--mode") == 0 && i + 1 < argc) {
            mode = argv[++i];
        } else if (strcmp(a, "--wait") == 0 && i + 1 < argc) {
            int sec = atoi(argv[++i]);
            if (sec > 0) waitMs = (DWORD)sec * 1000;
        } else if (a[0] != '-') {
            if (posIndex == 0) {
                mode = a;
            } else if (posIndex == 1) {
                int sec = atoi(a);
                if (sec > 0) waitMs = (DWORD)sec * 1000;
            }
            ++posIndex;
        } else {
            fprintf(stderr, "Unknown option: %s\n", a);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (exePath.empty()) exePath = join_path(sdkDir, "bin_x64\\uengine_m.exe");
    if (cwdPath.empty()) cwdPath = sdkDir;
    if (symPath.empty()) symPath = join_path(sdkDir, "bin_x64");

    const bool is_game = (strncmp(mode.c_str(), "game", 4) == 0);
    const bool do_click = (mode == "editor_click" || mode == "editor_dbg");
    const bool do_dbg = (mode == "editor_dbg");
    const bool do_key = (mode == "game_key");

    std::string launchArgs = customArgs.empty()
        ? (is_game ? "-map 2034\\000 -build_key 2034" : "-editor -map empty -build_key 2034")
        : customArgs;
    std::string cmdBuf = "\"" + exePath + "\" " + launchArgs;

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (do_dbg) {
        struct LaunchCtx { char* cmd; const char* cwd; PROCESS_INFORMATION pi; HANDLE ready; BOOL ok; } lc{ &cmdBuf[0], cwdPath.c_str(), {}, CreateEventA(NULL, TRUE, FALSE, NULL), FALSE };
        CreateThread(NULL, 0, [](LPVOID p) -> DWORD {
            auto* c = (LaunchCtx*)p;
            STARTUPINFOA lsi{}; lsi.cb = sizeof(lsi);
            c->ok = CreateProcessA(NULL, c->cmd, NULL, NULL, FALSE, DEBUG_ONLY_THIS_PROCESS, NULL, c->cwd, &lsi, &c->pi);
            SetEvent(c->ready);
            if (!c->ok) return 1;
            DEBUG_EVENT ev{};
            int avCount = 0;
            while (WaitForDebugEvent(&ev, INFINITE)) {
                DWORD cont = DBG_CONTINUE;
                if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
                    auto& er = ev.u.Exception.ExceptionRecord;
                    if (er.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || ev.u.Exception.dwFirstChance == 0) {
                        cont = DBG_EXCEPTION_NOT_HANDLED;
                        if (avCount < 4) {
                            ++avCount;
                            HANDLE ht = OpenThread(THREAD_GET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, ev.dwThreadId);
                            CONTEXT ctx{}; ctx.ContextFlags = CONTEXT_FULL;
                            if (ht && GetThreadContext(ht, &ctx)) {
                                printf("[DBG] Exception 0x%08lX firstChance=%lu at RIP=0x%llX rw=%llu addr=0x%llX\n",
                                    er.ExceptionCode, ev.u.Exception.dwFirstChance,
                                    (unsigned long long)er.ExceptionAddress,
                                    (unsigned long long)(er.NumberParameters >= 1 ? er.ExceptionInformation[0] : 0),
                                    (unsigned long long)(er.NumberParameters >= 2 ? er.ExceptionInformation[1] : 0));
                                printf("  RAX=0x%llX RBX=0x%llX RCX=0x%llX RDX=0x%llX RSI=0x%llX RDI=0x%llX R8=0x%llX R9=0x%llX\n",
                                    ctx.Rax, ctx.Rbx, ctx.Rcx, ctx.Rdx, ctx.Rsi, ctx.Rdi, ctx.R8, ctx.R9);
                                unsigned char code[16]{};
                                SIZE_T br = 0;
                                if (ReadProcessMemory(c->pi.hProcess, er.ExceptionAddress, code, sizeof(code), &br)) {
                                    printf("  CODE:");
                                    for (SIZE_T i = 0; i < br; ++i) printf(" %02X", code[i]);
                                    printf("\n");
                                }
                                fflush(stdout);
                            }
                            if (ht) CloseHandle(ht);
                        }
                    } else if (er.ExceptionCode != EXCEPTION_BREAKPOINT && er.ExceptionCode != 0x406D1388) {
                        cont = DBG_EXCEPTION_NOT_HANDLED;
                    }
                }
                ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, cont);
                if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) break;
            }
            return 0;
        }, &lc, 0, NULL);
        WaitForSingleObject(lc.ready, INFINITE);
        CloseHandle(lc.ready);
        if (!lc.ok) {
            printf("CreateProcessA failed: %lu\n", GetLastError());
            return 1;
        }
        pi = lc.pi;
    } else if (!CreateProcessA(NULL, &cmdBuf[0], NULL, NULL, FALSE, 0, NULL, cwdPath.c_str(), &si, &pi)) {
        printf("CreateProcessA failed: %lu\n", GetLastError());
        return 1;
    }

    printf("Launched PID=%lu mode=%s, waiting %lus...\n", pi.dwProcessId, mode.c_str(), waitMs / 1000);
    fflush(stdout);

    if (do_click) {
        HWND edHwnd = NULL;
        for (int i = 0; i < 80; ++i) {
            if (WaitForSingleObject(pi.hProcess, 500) == WAIT_OBJECT_0) break;
            FindWinCtx ctx{ pi.dwProcessId, "Level Editor", NULL };
            EnumWindows(find_win_cb, (LPARAM)&ctx);
            if (ctx.hwnd) { edHwnd = ctx.hwnd; break; }
        }
        if (edHwnd) {
            printf("Found Level Editor HWND=0x%p, polling hung before click (6s)...\n", edHwnd);
            fflush(stdout);
            for (int t = 0; t < 3; ++t) {
                Sleep(2000);
                printf("  before click +%ds: hung=%d\n", (t + 1) * 2, IsHungAppWindow(edHwnd) ? 1 : 0);
                fflush(stdout);
            }
            RECT rc{};
            GetWindowRect(edHwnd, &rc);
            int cx = (rc.left + rc.right) / 2;
            int cy = (rc.top + rc.bottom) / 2;
            PostMessageA(edHwnd, WM_ACTIVATE, WA_ACTIVE, 0);
            PostMessageA(edHwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 35));
            PostMessageA(edHwnd, WM_LBUTTONUP, 0, MAKELPARAM(20, 35));
            PostMessageA(edHwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(cx - rc.left, cy - rc.top));
            PostMessageA(edHwnd, WM_LBUTTONUP, 0, MAKELPARAM(cx - rc.left, cy - rc.top));
            printf("Sent clicks, polling hung after click (10s)...\n");
            fflush(stdout);
            for (int t = 0; t < 5; ++t) {
                if (WaitForSingleObject(pi.hProcess, 2000) == WAIT_OBJECT_0) break;
                printf("  after click +%ds: hung=%d\n", (t + 1) * 2, IsHungAppWindow(edHwnd) ? 1 : 0);
                fflush(stdout);
            }
        } else {
            printf("Level Editor window not found within 20s\n");
            WaitForSingleObject(pi.hProcess, waitMs);
        }
    } else if (do_key) {
        WaitForSingleObject(pi.hProcess, waitMs);
        FindWinCtx ctx{ pi.dwProcessId, "SERVER", NULL };
        EnumWindows(find_win_cb, (LPARAM)&ctx);
        if (ctx.hwnd) {
            printf("Focusing HWND=0x%p and sending Space/Enter/Esc via SendInput...\n", ctx.hwnd);
            fflush(stdout);
            SetForegroundWindow(ctx.hwnd);
            Sleep(500);
            WORD keys[] = { VK_SPACE, VK_RETURN, VK_ESCAPE };
            for (int k = 0; k < 3; ++k) {
                INPUT inp[2]{};
                inp[0].type = INPUT_KEYBOARD; inp[0].ki.wVk = keys[k]; inp[0].ki.wScan = (WORD)MapVirtualKeyA(keys[k], MAPVK_VK_TO_VSC);
                inp[1].type = INPUT_KEYBOARD; inp[1].ki.wVk = keys[k]; inp[1].ki.wScan = inp[0].ki.wScan; inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(1, &inp[0], sizeof(INPUT));
                Sleep(80);
                SendInput(1, &inp[1], sizeof(INPUT));
                Sleep(1500);
            }
            Sleep(5000);
            PostMessageA(ctx.hwnd, WM_CLOSE, 0, 0);
            WaitForSingleObject(pi.hProcess, 3000);
        }
    } else {
        DWORD waitRes = WaitForSingleObject(pi.hProcess, waitMs);
        if (waitRes == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(pi.hProcess, &code);
            printf("Process exited early with code 0x%08lX\n", code);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return 0;
        }
    }

    EnumWindows(enum_win_cb, (LPARAM)pi.dwProcessId);
    fflush(stdout);
    dump_all_threads(pi.hProcess, pi.dwProcessId, symPath.c_str());
    fflush(stdout);
    TerminateProcess(pi.hProcess, 0);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}

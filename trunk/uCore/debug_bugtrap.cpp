#include "stdafx.h"
#include "debug.h"
#include "../3rd-party/BugTrap/BugTrap.h"
#include <direct.h>

namespace
{
	void to_wide(const char* src, wchar_t* dst, int dst_count)
	{
		if (!dst || dst_count <= 0)
			return;
		dst[0] = L'\0';
		if (!src || !*src)
			return;
		MultiByteToWideChar(CP_ACP, 0, src, -1, dst, dst_count);
		dst[dst_count - 1] = L'\0';
	}
}

str_shared log_flush()
{
    Log->flush_to_hdd();
    return Log->fname;
}

void bugtrap_show()
{
    HANDLE BTHandle = OpenThread(THREAD_ALL_ACCESS, 0, GetCurrentThreadId());
    if (BTHandle)
    {
        _CONTEXT Context;
        Context.ContextFlags = CONTEXT_FULL;
        if (GetThreadContext(BTHandle, &Context))
        {
            EXCEPTION_RECORD er = {};
            er.ExceptionCode = 0xE0000001;
            er.ExceptionAddress = reinterpret_cast<PVOID>(Context.Rip);
            _EXCEPTION_POINTERS ep;
            ep.ExceptionRecord = &er;
            ep.ContextRecord = &Context;
            BT_SehFilter(&ep);
            CloseHandle(BTHandle);
        }
    }
}

void __stdcall bugtrap_handler(INT_PTR)
{
	const char* dialog_message = reinterpret_cast<const char*>(BT_GetDialogMessage(BTDM_INTRO2));
	if (!dialog_message || (rlog("BUGTRAP message [%s]", dialog_message), !*dialog_message))
	{
		if (g_levelname._get() && g_levelname.size())
		{
			wchar_t wlevel[512];
			to_wide(g_levelname.c_str(), wlevel, 512);
			BT_SetDialogMessage(BTDM_INTRO2, wlevel);
		}
	}
	str_shared result = log_flush();
}

void __cdecl on_purecall()
{
	R_ASSERT2(false, "pure virtual function call");
}

void bugtrap_attach_thread()
{
	_set_purecall_handler(on_purecall);
	set_terminate(BT_CallCppFilter);
}

void bugtrap_message(const char* msg)
{
    wchar_t wmsg[1024];
    to_wide(msg, wmsg, 1024);
    BT_SetDialogMessage(BTDM_INTRO2, wmsg);
}

void bugtrap_attach_process()
{
    BT_InstallSehFilter();
    BT_SetAppName(L"Metro");
    BT_SetSupportEMail(L"duke@4a-games.com");
    BT_SetFlags(
        BTF_DETAILEDMODE 
      | BTF_ATTACHREPORT
      | BTF_LISTPROCESSES
      | BTF_SHOWADVANCEDUI
      | BTF_SCREENCAPTURE
      | BTF_INTERCEPTSUEF);
    BT_SetReportFormat(BTRF_TEXT);

    LPCSTR params = core.params();
    u32 activity = BTA_SAVEREPORT;
    if (!strstr(params, "-nocrashdlg"))
    {
        activity |= BTA_SHOWUI;
    }
    BT_SetActivityType((BUGTRAP_ACTIVITY)activity);

#pragma todo("Determine what these flags mean")
    if (strstr(params, "-fulldmp"))
        BT_SetDumpType(6951);
    BT_SetSupportServer(L"localhost", 9999);
    BT_SetSupportURL(L"www.4a-games.com");

    string1024 Destination;
    _getcwd(Destination, sizeof(Destination));
    strcat_s(Destination, sizeof(Destination), "\\");
    BT_SetPreErrHandler(bugtrap_handler, 0);
    wchar_t wbuf[1024];
    to_wide(Destination, wbuf, 1024);
    BT_SetReportFilePath(wbuf);

    string1024 logName;
    sprintf_s(logName, sizeof(logName), "%s%s", Destination, log_fname);
    rlog("added %s [%s]", "rlog", logName);
    to_wide(logName, wbuf, 1024);
    BT_AddLogFile(wbuf);

    string1024 userCfg;
    sprintf_s(userCfg, sizeof(userCfg), "%s%s", Destination, "user.cfg");
    rlog("added %s [%s]", "cfg", userCfg);
    to_wide(userCfg, wbuf, 1024);
    BT_AddLogFile(wbuf);

    string_path moduleFN;
    moduleFN[0] = 0;
    GetModuleFileNameA(0, moduleFN, sizeof(moduleFN));
    if (moduleFN[0])
    {
        string1024 executable;
        sprintf_s(executable, sizeof(executable), "%s", moduleFN);
        rlog("added %s [%s]", "exe", executable);
        to_wide(executable, wbuf, 1024);
        BT_AddLogFile(wbuf);

        u_string<32> module_no_ext;
        module_no_ext.sz_replace_file_ext(moduleFN, ".pdb");

        string1024 pdbName;
        sprintf_s(pdbName, sizeof(pdbName), "%s", module_no_ext.c_str());
        rlog("added %s [%s]", "pdb", pdbName);
        to_wide(pdbName, wbuf, 1024);
        BT_AddLogFile(wbuf);
    }
	str_shared flush_result = log_flush();
}
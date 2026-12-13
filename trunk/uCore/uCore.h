#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <windowsx.h>
#include <float.h>
#include <stdio.h>
#include <stdarg.h>
#include <malloc.h>
#include <limits>
#include <typeinfo>
#include <memory>
#include <io.h>

#ifdef UCORE_EXPORTS
#define UCORE_API __declspec(dllexport)
#else
#define UCORE_API __declspec(dllimport)
#endif

#include "fastdelegate.h"
#include "libtypes.h"
#include "libflags.h"
#include "ext_std.h"
#include "threading.h"
#include "debug.h"
#include "u_taskpool.h"
#include "gtl/intrusive_ptr.h"
#include "libtimer.h"

#include "ext_stl.h"
#include "u_string.h"
#include "libstr.h"
#include "libmath.h"
#include "librandom.h"
#include "libvec2.h"
#include "libvec3.h"
#include "libvec4.h"
#include "libmatrix.h"
#include "libmatrix43.h"
#include "libmmgr_shared.h"
#include "libmmgr.h"
#include "u_compressor.h"
#include "vfs.h"
#include "archive.h"
#include "archive_stable.h"
#include "log.h"
#include "libplatform.h"

extern UCORE_API str_shared g_levelname;

#define BUILD_ID_2033 "2033"
#define BUILD_ID_2034 "2034"
#define BUILD_ID_33_34 "33_34"

class UCORE_API u_core
{
protected:
	u_string content_root;
	u_string comp_name;
	wstring64 ui_game_nick;
	str_shared _build_key;
	bool _complete_edition;
	string4096 params_string;
	bool params_valid;
	bool trace;
	bool human_move_ng_mode;
	bool io_log;
	volatile u32 package_downloading;
	volatile u32 package_downloading_progress;
	volatile u32 level_loading_progress;
	volatile float level_loading_time;
	char dlc_corrupt;
public:
	u_string user_name;
	u_string application_name;
	u_string game_version;

	u_core();
	u_core(const u_core* other);

	void _initialize(LPCSTR application_name, LPCSTR _data_path, bool no_log);
	void _destroy(UINT res);

	bool build_2033();
	bool build_2034();
	bool build_33_34();
	const str_shared build_key();

	bool complete_edition();
	bool dlc_downloaded() { return true; }
	bool level_downloaded(const char* name) { return true; }

	str_shared menu_level(str_shared* result);
	char* params();
	const u_string& root() const { return content_root; }
	bool is_io_log() const { return io_log; }

	void set_build_key_2033();
	void set_build_key_2034();
};

extern UCORE_API u_core core;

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
#include "threading.h"
#include "debug.h"
#include "u_vector_base.h"
#include "ext_std.h"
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
#include "progress_item.h"
#include "u_streaming.h"
#include "u_console.h"
#include "libsphere.h"
#include "u_sdk_compat.h"

extern UCORE_API str_shared g_levelname;

#define BUILD_ID_2033 "2033"
#define BUILD_ID_2034 "2034"
#define BUILD_ID_33_34 "33_34"

class UCORE_API u_core
{
public:
	u_string<32> application_name;
	u_string<32> content_root;
	u_string<32> user_name;
	u_string<32> comp_name;
	u_string<32> game_version;
protected:
	wsz_string<64> ui_game_nick;
	str_shared _build_key;
	int _complete_edition;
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
	u_core();
	u_core(const u_core* other);

	void _initialize(LPCSTR application_name, LPCSTR _data_path, bool no_log);
	void _destroy(int res);

	int build_2033() const;
	int build_2034() const;
	int build_33_34() const;
	const str_shared& build_key() const;

	int complete_edition() const;
	int dlc_downloaded() const { return 1; }
	int level_downloaded(const char* name) const { return 1; }

	str_shared menu_level() const;
	const char* params();
	const u_string<32>& root() const { return content_root; }
	bool is_io_log() const { return io_log; }

	void set_build_key_2033();
	void set_build_key_2034();
};
static_assert(sizeof(u_core) == 4504, "u_core must match 2014 ABI size (4504 bytes)");

extern UCORE_API u_core core;

extern UCORE_API bool g_debug;
extern UCORE_API bool g_test;
extern UCORE_API int g_editor;
extern UCORE_API int g_trace;
extern UCORE_API int g_mutex_profiler_active;
extern UCORE_API int dbg_disable_model_destroy;

UCORE_API void check_data(const char* name, bool flag);
UCORE_API void find_data(size_t a, size_t b, size_t c);

UCORE_API int is_adv_animator();
UCORE_API int is_adv_sound();
UCORE_API int is_animator();
UCORE_API int is_designer();
UCORE_API int is_localizer();
UCORE_API int is_resource_banner();
UCORE_API int is_sound();
UCORE_API int isdev_ai();
UCORE_API int isdev_alex();
UCORE_API int isdev_dezpot();
UCORE_API int isdev_gri3ly();
UCORE_API int isdev_oles();
UCORE_API int isdev_tgm();

namespace urender { class debug_renderer; class server; }
class entities_core;
class igame_level;
namespace uphysics { struct inx_cform_server; struct iph_debug; struct iphysics_world; }
namespace upapi { class manager; }
namespace streaming { class server; }

extern UCORE_API urender::debug_renderer* g_du;
extern UCORE_API entities_core* g_entities;
extern UCORE_API igame_level* g_level;
extern UCORE_API uphysics::inx_cform_server* g_nx_cform_creator;
extern UCORE_API upapi::manager* g_particles;
extern UCORE_API uphysics::iph_debug* g_physics_dbg_r;
extern UCORE_API uphysics::iphysics_world* g_physics_world;
extern UCORE_API urender::server* g_render;
extern UCORE_API streaming::server* g_streamer;

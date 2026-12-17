#include "stdafx.h"
#include <cfloat>
#include <cstring>
#include "libmmgr.h"
#include "archive_text.h"
#include "u_sdk_compat.h"

namespace intersection
{
	UCORE_API const _vector v_minus_inf_1{ -3.402823466e+38F, -3.402823466e+38F, -3.402823466e+38F, 0.0f };
	UCORE_API const _vector v_plus_inf_1{ 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F, 0.0f };
}

cprofile_portion::cprofile_portion(const char* name) : _name(name)
{
	LARGE_INTEGER pc{};
	QueryPerformanceCounter(&pc);
	_start = static_cast<u64>(pc.QuadPart);
}
cprofile_portion::~cprofile_portion() = default;

float engine_timing::async_f() const { return 0.0f; }
float engine_timing::delta_f() const { return 0.016f; }
u32 engine_timing::global() const { return 0; }
float engine_timing::slowmo() const { return 1.0f; }
float engine_timing::slowmo_debug() const { return 1.0f; }
float engine_timing::slowmo_outer() const { return 1.0f; }

engine_material& engine_material_factory::access(u16 /*id*/)
{
	static engine_material s_mat;
	return s_mat;
}
const engine_material& engine_material_factory::get(u16 id) { return access(id); }
u16 engine_material_factory::map(const str_shared&, const str_shared&, const str_shared&, u16 def) { return def; }
u_vector<u16, allocator_t, u16>& engine_material_factory::ss_remap()
{
	static u_vector<u16, allocator_t, u16> s_remap;
	return s_remap;
}

u16 game_material::manager::default_material() const { return 0; }
game_material::material* game_material::manager::material_desc(u16 /*id*/) const { return nullptr; }
UCORE_API game_material::manager game_material::library;

force_field_data::force_field_data() = default;
force_field_data::~force_field_data() = default;
force_field_data& force_field_data::set(const force_field_data& other)
{
	*this = other;
	return *this;
}

icform::icform(const gtl::weak_ptr<uobject>& owner, ecollision_form_type /*type*/) : _owner(owner) {}
icform::~icform() = default;
void icform::activate(bool) {}
void icform::add_box(const Fmatrix&, const Fvector3&) {}
void icform::add_sphere(const _sphere&) {}
u8 icform::bone2ii(u16) const { return 0; }
void icform::clear() {}
_aabb3 icform::compute_bounds() { return _aabb3{}; }
void icform::dbg_render_spec(bool, bool, u32, u32, void*) {}
void icform::form_move() {}
void icform::form_setup() {}
bool icform::get_triangle(u32, void*, uphysics::triangle&) const { return false; }
bool icform::get_triangle_count(u32& out) const { out = 0; return false; }
u8 icform::ii_count() const { return 0; }
u16 icform::ii2bone(u8) const { return 0; }
bool icform::is_active() const { return false; }
int icform::is_bone_physics(u16) const { return 0; }
cform_nxmesh_static* icform::is_cform_nxmesh_static() { return nullptr; }
cform_nxskeleton* icform::is_cform_nxskeleton() { return nullptr; }
cform_restrictor* icform::is_cform_restrictor() { return nullptr; }
u16 icform::physx__clg() const { return 0; }
bool icform::physx__clg_from_model() const { return false; }
bool icform::physx__raycast() const { return false; }
const u32 icform::dbg_mem_usage_inst() const { return 0; }
const u32 icform::dbg_mem_usage_model() const { return 0; }
const str_shared& icform::dbg_model_name() const { return _dbg_model_name; }
const gtl::weak_ptr<uobject>& icform::owner() const { return _owner; }

icform_shape::icform_shape(const gtl::weak_ptr<uobject>&) {}
icform_shape::~icform_shape() = default;

template <typename LinkBase, typename ObjType, typename IdType, typename WeakPtrType>
const WeakPtrType& u_link<LinkBase, ObjType, IdType, WeakPtrType>::object() const
{
	static WeakPtrType s_empty;
	return s_empty;
}
template class UCORE_API u_link<uobject_link_base, uobject, u16, gtl::weak_ptr<uobject>>;

const gtl::intrusive_ptr<icform>& uobject::cform() const { return _cform; }
void uobject::destroy_part_by_physics() {}
const gtl::weak_ptr<uobject>& uobject::parent() const { return _parent; }
uobject* uobject::rootp() { return this; }
u16 uobject::version() { return 1; }

const gtl::intrusive_ptr<urender::model, urender::intrusive_base_model, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<urender::intrusive_base_model>>& uobject_inherited::model() const { return _model; }
const _vector& uobject_inherited::pos() const { return _pos; }
const Fvector3& uobject_inherited::position() const { return _position; }
const Fmatrix& uobject_inherited::xform() const { return _xform; }
const Fmatrix uobject_inherited::xform_mt() const { return _xform; }

bool cengine::is_ai_physics() const { return false; }
bool cengine::paused() { return false; }
u32 cengine::r_editor() const { return 0; }
UCORE_API cengine engine;

uobject* igame_level::control_entity() const { return nullptr; }
const str_shared& igame_level::level_path() const { return _level_path; }
void igame_level::play_particles(const Fmatrix43&, const Fvector3&, const str_shared&, const gtl::weak_ptr<uobject>&, const str_shared&, u32) {}

gtl::weak_ptr<uobject> entities_core::e_find(u16, const guid*) { return gtl::weak_ptr<uobject>{}; }
gtl::weak_ptr<uobject> entities_core::e_find(const str_shared&) const { return gtl::weak_ptr<uobject>{}; }
int entities_core::object_is_detaching(const gtl::weak_ptr<uobject>&) { return 0; }
void entities_core::register_controller_hit(const gtl::weak_ptr<uobject>&, const gtl::weak_ptr<uobject>&) {}

UCORE_API net_core unet;

bool uspatial::ray_pick(const ray_defs&, ray_cache*, rq_result&, const gtl::weak_ptr<uobject>&) { return false; }

namespace gtl
{
	UCORE_API void shared_part_dealloc(intrusive_base::shared_part_mt* p)
	{
		if (p)
			shared_part_allocator.free(p);
	}
}

extern UCORE_API const Fmatrix43 compat_m43f_identity{
	1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 1.0f, 0.0f
};
extern UCORE_API const Fmatrix compat_m4f_identity{
	1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 1.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.0f
};
extern UCORE_API const Fmatrix compat_m4f_zero{
	0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.0f
};

static_assert(sizeof(u_hvector<archive_text_internal::entry, 256, allocator_t, u32>) == 6176, "u_hvector size mismatch");

extern "C" UCORE_API void __cdecl compat_noop() {}

UCORE_API void* u_abi_realloc(void* p, u64 size, u64 align)
{
	// SDK modules may have placed this vector's storage in an arena we do not own
	// (not 16-byte aligned, no _aligned_malloc header). Leak it instead of corrupting the CRT heap.
	if (p && size == 0 && (reinterpret_cast<uintptr_t>(p) & 15u) != 0)
		return nullptr;
	return memory().main_realloc(p, size, align, "u_vector_abi", false);
}

static inline vfs::iwriter* writer_from_base(void* base)
{
	return base ? reinterpret_cast<vfs::iwriter*>(reinterpret_cast<u8*>(base) - 0x18) : nullptr;
}

struct storage_data_compat
{
	u8** __data;
	u8* __pointer;
	int __mem_size;
	int __file_size;

	u32 tell() const
	{
		if (!__data || !*__data)
			return 0;
		R_ASSERT(__pointer >= *__data);
		return static_cast<u32>(__pointer - *__data);
	}

	void reserve_cold(int reserve_mem_size, int exact, int allow_out_of_memory)
	{
		R_ASSERT(__data);
		R_ASSERT(reserve_mem_size >= 0);

		const u32 old_pos = (*__data && __pointer) ? tell() : 0;
		const u32 old_mem_size = (__mem_size > 0) ? static_cast<u32>(__mem_size) : 0;
		const u32 required = static_cast<u32>(reserve_mem_size) + 16u;

		auto calc_sz = [](u32 cur, u32 req, u32 mul, u32 div) -> u32 {
			u64 sz = (cur < 128u) ? 128ull : static_cast<u64>(cur);
			while (sz <= req)
				sz = (sz * mul) / div;
			return static_cast<u32>((sz + 127ull) & ~127ull);
		};

		u32 mem_size = 0;
		char* new_buf = nullptr;
		if (exact)
		{
			mem_size = required;
			new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
		}
		else
		{
			mem_size = calc_sz(old_mem_size, required, 3, 2);
			new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
			if (!new_buf)
			{
				mem_size = calc_sz(old_mem_size, required, 11, 10);
				new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
				if (!new_buf)
				{
					mem_size = required;
					new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
				}
			}
		}

		R_ASSERT(mem_size >= 16u);
		if (!new_buf)
		{
			if (allow_out_of_memory)
				return;
			debug::fatal("! out of memory");
		}

		if (*__data)
		{
			const size_t copy_bytes = static_cast<size_t>(old_mem_size) + 16u;
			std::memcpy(new_buf, *__data, copy_bytes);
			memory().xmem_realloc(reinterpret_cast<char*>(*__data), 0, 0, "storage_data_t::reserve_cold");
		}

		*__data = reinterpret_cast<u8*>(new_buf);
		__pointer = *__data + old_pos;
		__mem_size = static_cast<int>(mem_size - 16u);
	}

	void clear()
	{
		if (__mem_size < 0)
			reserve_cold(0, 0, 0);
		__file_size = 0;
		R_ASSERT(__data);
		__pointer = *__data;
	}

	u8* data() const
	{
		R_ASSERT(__data);
		return *__data;
	}

	void resize(int count)
	{
		if (count > __mem_size)
			reserve_cold(count, 0, 0);
		__file_size = count;
		__pointer = data();
	}

	u32 size() const
	{
		const int pos = static_cast<int>(tell());
		return static_cast<u32>((pos > __file_size) ? pos : __file_size);
	}
};
static_assert(sizeof(storage_data_compat) == 24, "storage_data_compat size mismatch");

extern "C" UCORE_API void __cdecl compat_wb_chunk_open(void* base, u32 type) { if (auto* w = writer_from_base(base)) w->chunk_open(type); }
extern "C" UCORE_API void __cdecl compat_wb_chunk_close(void* base) { if (auto* w = writer_from_base(base)) w->chunk_close(); }
extern "C" UCORE_API void __cdecl compat_wb_chunk_write(void* base, u32 type, void* data, u32 size) { if (auto* w = writer_from_base(base)) w->chunk_write(type, data, size); }
extern "C" UCORE_API void __cdecl compat_wb_w_angle16(void* base, float a) { if (auto* w = writer_from_base(base)) w->w_angle16(a); }
extern "C" UCORE_API void __cdecl compat_wb_w_angle8(void* base, float a) { if (auto* w = writer_from_base(base)) w->w_angle8(a); }
extern "C" UCORE_API void __cdecl compat_wb_w_fp32(void* base, const float& v) { if (auto* w = writer_from_base(base)) w->w_fp32(v); }
extern "C" UCORE_API void __cdecl compat_wb_w_fp32_q16(void* base, float a, float mn, float mx) { if (auto* w = writer_from_base(base)) w->w_fp32_q16(a, mn, mx); }
extern "C" UCORE_API void __cdecl compat_wb_w_fp32_q8(void* base, float a, float mn, float mx) { if (auto* w = writer_from_base(base)) w->w_fp32_q8(a, mn, mx); }
extern "C" UCORE_API void __cdecl compat_wb_w_matrix_43T(void* base, const Fmatrix43& m) { if (auto* w = writer_from_base(base)) w->w_matrix_43T(m); }
extern "C" UCORE_API void __cdecl compat_wb_w_string(void* base, const char* p) { if (auto* w = writer_from_base(base)) w->w_string(p); }
extern "C" UCORE_API void __cdecl compat_wb_w_stringz_u32(void* base, u_string<32>& p) { if (auto* w = writer_from_base(base)) w->w_stringz(p); }
extern "C" UCORE_API void __cdecl compat_wb_w_stringz_shared(void* base, str_shared& p) { if (auto* w = writer_from_base(base)) w->w_stringz(p); }
extern "C" UCORE_API void __cdecl compat_wb_w_stringz_cstr(void* base, const char* p) { if (auto* w = writer_from_base(base)) w->w_stringz(p); }
extern "C" UCORE_API void __cdecl compat_wb_w_u16(void* base, u16 v) { if (auto* w = writer_from_base(base)) w->w_u16(v); }
extern "C" UCORE_API void __cdecl compat_wb_w_u32(void* base, u32 v) { if (auto* w = writer_from_base(base)) w->w_u32(v); }
extern "C" UCORE_API void __cdecl compat_wb_w_u8(void* base, u8 v) { if (auto* w = writer_from_base(base)) w->w_u8(v); }

extern "C" UCORE_API void __cdecl compat_sd_clear(void* data) { if (auto* s = static_cast<storage_data_compat*>(data)) s->clear(); }
extern "C" UCORE_API u8* __cdecl compat_sd_data(void* data) { auto* s = static_cast<storage_data_compat*>(data); return s ? s->data() : nullptr; }
extern "C" UCORE_API void __cdecl compat_sd_reserve_cold(void* data, int req, int exact, int allow_oom) { if (auto* s = static_cast<storage_data_compat*>(data)) s->reserve_cold(req, exact, allow_oom); }
extern "C" UCORE_API void __cdecl compat_sd_resize(void* data, u32 count) { if (auto* s = static_cast<storage_data_compat*>(data)) s->resize(static_cast<int>(count)); }
extern "C" UCORE_API u32 __cdecl compat_sd_size(void* data) { auto* s = static_cast<storage_data_compat*>(data); return s ? s->size() : 0u; }

UCORE_API void compat_w_fp32(vfs::iwriter* self, const float& v)
{
	if (self)
		self->w_fp32(v);
}

UCORE_API void compat_w_matrix_43T(vfs::iwriter* self, const Fmatrix43& m)
{
	if (self)
		self->w_matrix_43T(m);
}

UCORE_API void compat_r_stringz_shared(vfs::reader_base* self, str_shared& out)
{
	if (self)
		self->r_stringz(out, static_cast<str_type>(0));
}

UCORE_API u32 compat_reader_chunk_open(vfs::reader_base* self, u32 id)
{
	if (!self)
		return 0;
	auto r = self->chunk_open(id);
	return r ? static_cast<u32>(r->length()) : 0;
}

UCORE_API u8* compat_istorage_release(vfs::istorage* self)
{
	return self ? self->release() : nullptr;
}

const str_shared& uobject::name() const { return _name; }
int uobject_inherited::model_exists() const { return _model ? 1 : 0; }
cengine::emp_mode cengine::mp() const { return mp_none; }
str_shared igame_level::name() const { return _level_path; }

UCORE_API u32 compat_tracer_type_id(vfs::tracer* self, const str_shared& name)
{
	return self ? self->type_id(name) : u32(-1);
}

extern UCORE_API const _vec2<float> v2f_zero{ 0.0f, 0.0f };
extern UCORE_API const _vec3<float> v3f_invalid{ 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F };
extern UCORE_API const _vec3<float> v3f_max{ 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F };
extern UCORE_API const _vec3<float> v3f_one{ 1.0f, 1.0f, 1.0f };
extern UCORE_API const _vec3<float> v3f_x{ 1.0f, 0.0f, 0.0f };
extern UCORE_API const _vec3<float> v3f_y{ 0.0f, 1.0f, 0.0f };
extern UCORE_API const _vec3<float> v3f_z{ 0.0f, 0.0f, 1.0f };
extern UCORE_API const _vec3<float> v3f_zero{ 0.0f, 0.0f, 0.0f };
extern UCORE_API const _vec4<float> v4f_one{ 1.0f, 1.0f, 1.0f, 1.0f };

extern UCORE_API const _vector vec_invalid{ 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F };
extern UCORE_API const _vector vec_maximum{ 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F, 3.402823466e+38F };
extern UCORE_API const _vector vec_one{ 1.0f, 1.0f, 1.0f, 1.0f };
extern UCORE_API const _vector vec_w{ 0.0f, 0.0f, 0.0f, 1.0f };
extern UCORE_API const _vector vec_x{ 1.0f, 0.0f, 0.0f, 0.0f };
extern UCORE_API const _vector vec_y{ 0.0f, 1.0f, 0.0f, 0.0f };
extern UCORE_API const _vector vec_z{ 0.0f, 0.0f, 1.0f, 0.0f };
extern UCORE_API const _vector vec_zero{ 0.0f, 0.0f, 0.0f, 0.0f };

// ENet 1.3.x compatibility exports
extern "C"
{
	UCORE_API u32 g_debug_peers[32]{};

	struct ENetCallbacksCompat
	{
		void* (__cdecl* malloc)(size_t size);
		void(__cdecl* free)(void* memory);
		void(__cdecl* no_memory)(void);
	};

	struct ENetAddressCompat
	{
		u32 host;
		u16 port;
	};

	struct ENetPacketCompat
	{
		size_t referenceCount;
		u32 flags;
		u8* data;
		size_t dataLength;
		void(__cdecl* freeCallback)(ENetPacketCompat*);
	};

	static ENetCallbacksCompat g_enet_callbacks = { &malloc, &free, nullptr };

	static void* enet_compat_malloc(size_t sz)
	{
		return g_enet_callbacks.malloc ? g_enet_callbacks.malloc(sz) : malloc(sz);
	}

	static void enet_compat_free(void* p)
	{
		if (g_enet_callbacks.free)
			g_enet_callbacks.free(p);
		else
			free(p);
	}

	UCORE_API int __cdecl enet_initialize_with_callbacks(u32 version, const ENetCallbacksCompat* inits)
	{
		if (version < 0x10300)
			return -1;
		if (inits)
		{
			if (inits->malloc)
			{
				if (!inits->free)
					return -1;
				g_enet_callbacks.malloc = inits->malloc;
				g_enet_callbacks.free = inits->free;
			}
			else if (inits->free)
			{
				return -1;
			}
			if (inits->no_memory)
				g_enet_callbacks.no_memory = inits->no_memory;
		}
		return 0;
	}

	UCORE_API int __cdecl enet_address_set_host(ENetAddressCompat* address, const char* name)
	{
		if (!address || !name)
			return -1;
		unsigned int a = 0, b = 0, c = 0, d = 0;
		if (sscanf_s(name, "%u.%u.%u.%u", &a, &b, &c, &d) == 4 && a < 256 && b < 256 && c < 256 && d < 256)
		{
			address->host = a | (b << 8) | (c << 16) | (d << 24);
			return 0;
		}
		address->host = 0x0100007F; // 127.0.0.1 fallback
		return 0;
	}

	UCORE_API int __cdecl enet_address_get_host_ip(const ENetAddressCompat* address, char* name, size_t nameLength)
	{
		if (!address || !name || nameLength == 0)
			return -1;
		u32 ip = address->host;
		sprintf_s(name, nameLength, "%u.%u.%u.%u", ip & 0xFF, (ip >> 8) & 0xFF, (ip >> 16) & 0xFF, (ip >> 24) & 0xFF);
		return 0;
	}

	UCORE_API ENetPacketCompat* __cdecl enet_packet_create2(u8 type, const void* data, size_t dataLength, u32 flags)
	{
		ENetPacketCompat* packet = static_cast<ENetPacketCompat*>(enet_compat_malloc(sizeof(ENetPacketCompat)));
		if (!packet)
			return nullptr;
		packet->referenceCount = 0;
		packet->flags = flags;
		packet->dataLength = dataLength;
		packet->freeCallback = nullptr;
		if ((flags & 4) == 0)
		{
			u8* buf = static_cast<u8*>(enet_compat_malloc(dataLength + 1));
			if (!buf)
			{
				enet_compat_free(packet);
				return nullptr;
			}
			packet->data = buf;
			if (data)
			{
				*buf = type;
				packet->dataLength = dataLength + 1;
				memcpy(buf + 1, data, dataLength);
			}
		}
		else
		{
			packet->data = const_cast<u8*>(static_cast<const u8*>(data));
		}
		return packet;
	}

	UCORE_API void __cdecl enet_packet_destroy(ENetPacketCompat* packet)
	{
		if (!packet)
			return;
		if (packet->freeCallback)
			packet->freeCallback(packet);
		if ((packet->flags & 4) == 0)
			enet_compat_free(packet->data);
		enet_compat_free(packet);
	}

	UCORE_API void* __cdecl enet_host_create(const ENetAddressCompat*, size_t, size_t, u32, u32) { return nullptr; }
	UCORE_API void __cdecl enet_host_destroy(void*) {}
	UCORE_API int __cdecl enet_host_compress_with_range_coder(void*) { return 0; }
	UCORE_API void* __cdecl enet_host_connect(void*, const ENetAddressCompat*, size_t, u32) { return nullptr; }
	UCORE_API void __cdecl enet_host_flush(void*) {}
	UCORE_API int __cdecl enet_host_service(void*, void*, u32) { return 0; }
	UCORE_API void __cdecl enet_peer_disconnect_now(void*, u32) {}
	UCORE_API int __cdecl enet_peer_send(void*, u8, ENetPacketCompat*) { return -1; }
}

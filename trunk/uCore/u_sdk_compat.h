#pragma once

#include "libvector.hpp"

// Minimal 2014 SDKRedux ABI compatibility types & exports for uCore_m.dll drop-in support.

namespace urender
{
	class intrusive_base_model : public gtl::intrusive_base {};
	class model : public intrusive_base_model {};
}

namespace uphysics
{
	struct triangle;
}

class cform_nxmesh_static;
class cform_nxskeleton;
class cform_restrictor;

enum ecollision_form_type : int
{
	cft_none = 0,
};

struct UCORE_API _plane
{
	_vector n;
	float d = 0.0f;
};

class UCORE_API _aabb3
{
public:
	_vector min;
	_vector max;
};

namespace intersection
{
	extern UCORE_API const _vector v_minus_inf_1;
	extern UCORE_API const _vector v_plus_inf_1;
}

class UCORE_API cprofile_portion
{
	u64 _start = 0;
	const char* _name = nullptr;
public:
	cprofile_portion(const char* name);
	~cprofile_portion();
};

class UCORE_API engine_timing
{
public:
	float async_f() const;
	float delta_f() const;
	u32 global() const;
	float slowmo() const;
	float slowmo_debug() const;
	float slowmo_outer() const;
};

struct engine_material
{
	u16 id = 0;
};

class UCORE_API engine_material_factory
{
public:
	engine_material& access(u16 id);
	const engine_material& get(u16 id);
	u16 map(const str_shared& a, const str_shared& b, const str_shared& c, u16 def);
	u_vector<u16, allocator_t, u16>& ss_remap();
};

namespace game_material
{
	struct material;

	class UCORE_API manager
	{
	public:
		u16 default_material() const;
		material* material_desc(u16 id) const;
	};

	extern UCORE_API manager library;
}

struct UCORE_API force_field_data
{
	float _atornado_bottom_radius = 0.0f;
	float _attractor_power = 0.0f;
	float _attractor_vel = 0.0f;
	float _directional_period = 0.0f;
	float _directional_power = 0.0f;
	float _directional_power0 = 0.0f;
	float _directional_power1 = 0.0f;
	float _directional_velx = 0.0f;
	float _directional_velx0 = 0.0f;
	float _directional_velx1 = 0.0f;
	float _directional_vely = 0.0f;
	float _directional_vely0 = 0.0f;
	float _directional_vely1 = 0.0f;
	float _directional_velz = 0.0f;
	float _directional_velz0 = 0.0f;
	float _directional_velz1 = 0.0f;
	float _explosion_power = 0.0f;
	float _explosion_vel = 0.0f;
	float _tornado_attrctn_power = 0.0f;
	float _tornado_cntrfgl_power = 0.0f;
	float _tornado_cntrfgl_vel = 0.0f;
	float _tornado_lifting_power = 0.0f;
	float _tornado_lifting_vel = 0.0f;

	force_field_data();
	~force_field_data();

	force_field_data& set(const force_field_data& other);
	const float& atornado_bottom_radius() const { return _atornado_bottom_radius; }
	const float& attractor_power() const { return _attractor_power; }
	const float& attractor_vel() const { return _attractor_vel; }
	const float& directional_period() const { return _directional_period; }
	const float& directional_power() const { return _directional_power; }
	const float& directional_power0() const { return _directional_power0; }
	const float& directional_power1() const { return _directional_power1; }
	const float& directional_velx() const { return _directional_velx; }
	const float& directional_velx0() const { return _directional_velx0; }
	const float& directional_velx1() const { return _directional_velx1; }
	const float& directional_vely() const { return _directional_vely; }
	const float& directional_vely0() const { return _directional_vely0; }
	const float& directional_vely1() const { return _directional_vely1; }
	const float& directional_velz() const { return _directional_velz; }
	const float& directional_velz0() const { return _directional_velz0; }
	const float& directional_velz1() const { return _directional_velz1; }
	float& explosion_power() { return _explosion_power; }
	const float& explosion_power() const { return _explosion_power; }
	float& explosion_vel() { return _explosion_vel; }
	const float& explosion_vel() const { return _explosion_vel; }
	const float& tornado_attrctn_power() const { return _tornado_attrctn_power; }
	const float& tornado_cntrfgl_power() const { return _tornado_cntrfgl_power; }
	const float& tornado_cntrfgl_vel() const { return _tornado_cntrfgl_vel; }
	const float& tornado_lifting_power() const { return _tornado_lifting_power; }
	const float& tornado_lifting_vel() const { return _tornado_lifting_vel; }
};

class uobject;

class UCORE_API icform : public gtl::intrusive_base
{
protected:
	gtl::weak_ptr<uobject> _owner;
	str_shared _dbg_model_name;
public:
	icform(const gtl::weak_ptr<uobject>& owner, ecollision_form_type type);
	virtual ~icform();

	virtual void activate(bool v);
	virtual void add_box(const Fmatrix& m, const Fvector3& extents);
	virtual void add_sphere(const _sphere& s);
	virtual u8 bone2ii(u16 bone) const;
	virtual void clear();
	virtual _aabb3 compute_bounds();
	virtual void dbg_render_spec(bool a, bool b, u32 c, u32 d, void* e);
	virtual void form_move();
	virtual void form_setup();
	virtual bool get_triangle(u32 idx, void* ctx, uphysics::triangle& out) const;
	virtual bool get_triangle_count(u32& out) const;
	virtual u8 ii_count() const;
	virtual u16 ii2bone(u8 ii) const;
	virtual bool is_active() const;
	virtual int is_bone_physics(u16 bone) const;
	virtual cform_nxmesh_static* is_cform_nxmesh_static();
	virtual cform_nxskeleton* is_cform_nxskeleton();
	virtual cform_restrictor* is_cform_restrictor();
	virtual u16 physx__clg() const;
	virtual bool physx__clg_from_model() const;
	virtual bool physx__raycast() const;

	const u32 dbg_mem_usage_inst() const;
	const u32 dbg_mem_usage_model() const;
	const str_shared& dbg_model_name() const;
	const gtl::weak_ptr<uobject>& owner() const;
};

class UCORE_API icform_shape : public gtl::intrusive_base
{
public:
	icform_shape(const gtl::weak_ptr<uobject>& owner);
	virtual ~icform_shape();
};

struct uobject_link_base {};

template <typename LinkBase, typename ObjType, typename IdType, typename WeakPtrType>
class u_link
{
public:
	const WeakPtrType& object() const;
};

class UCORE_API uobject
{
	gtl::intrusive_ptr<icform> _cform;
	gtl::weak_ptr<uobject> _parent;
	str_shared _name;
public:
	const gtl::intrusive_ptr<icform>& cform() const;
	void destroy_part_by_physics();
	const str_shared& name() const;
	const gtl::weak_ptr<uobject>& parent() const;
	uobject* rootp();
	static u16 version();
};

class UCORE_API uobject_inherited : public uobject
{
	gtl::intrusive_ptr<urender::model, urender::intrusive_base_model, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<urender::intrusive_base_model>> _model;
	_vector _pos;
	Fvector3 _position;
	Fmatrix _xform;
public:
	const gtl::intrusive_ptr<urender::model, urender::intrusive_base_model, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<urender::intrusive_base_model>>& model() const;
	int model_exists() const;
	const _vector& pos() const;
	const Fvector3& position() const;
	const Fmatrix& xform() const;
	const Fmatrix xform_mt() const;
};

class UCORE_API cengine
{
public:
	enum emp_mode
	{
		mp_none = 0
	};
	bool is_ai_physics() const;
	emp_mode mp() const;
	bool paused();
	u32 r_editor() const;
};
extern UCORE_API cengine engine;

class UCORE_API igame_level
{
	str_shared _level_path;
public:
	uobject* control_entity() const;
	const str_shared& level_path() const;
	str_shared name() const;
	void play_particles(const Fmatrix43& m, const Fvector3& v, const str_shared& s1, const gtl::weak_ptr<uobject>& obj, const str_shared& s2, u32 flags);
};

class UCORE_API entities_core
{
public:
	gtl::weak_ptr<uobject> e_find(u16 id, const guid* g);
	gtl::weak_ptr<uobject> e_find(const str_shared& name) const;
	int object_is_detaching(const gtl::weak_ptr<uobject>& obj);
	void register_controller_hit(const gtl::weak_ptr<uobject>& a, const gtl::weak_ptr<uobject>& b);
};

struct UCORE_API net_core
{
	u8 _pad[64]{};
};
extern UCORE_API net_core unet;

namespace uspatial
{
	struct ray_defs;
	struct ray_cache;
	struct rq_result;

	UCORE_API bool ray_pick(const ray_defs& rd, ray_cache* rc, rq_result& res, const gtl::weak_ptr<uobject>& ignore);
}

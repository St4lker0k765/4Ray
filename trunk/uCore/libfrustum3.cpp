#include "stdafx.h"
#include "libsphere.h"
#include "u_sdk_compat.h"
#include <cmath>

class UCORE_API frustum_base
{
public:
	enum cullresult
	{
		cr_none = 0,
		cr_partial = 1,
		cr_full = 2,
	};

	struct alignas(16) fplane
	{
		Fvector3 n;
		float d = 0.0f;
		u32 aabb_overlap_id = 0;
		u32 _pad[3]{};

		float classify(const Fvector3& p) const
		{
			return n.x * p.x + n.y * p.y + n.z * p.z + d;
		}
	};
	static_assert(sizeof(fplane) == 32, "frustum_base::fplane must be 32 bytes");

	svector<fplane, 12> planes;
	u32 _rw_pad[4]{};

	void _clear();
	void _add(fplane& P);
	void _add(_vector& p1, _vector& p2, _vector& p3);
	u32 get_mask() const;
	u_svector<_vector, 48, u16>* clip_poly(
		u_svector<_vector, 48, u16>& src,
		u_svector<_vector, 48, u16>& dst,
		u32 mask) const;
};
static_assert(sizeof(frustum_base) == 416, "frustum_base must be 416 bytes");

class UCORE_API frustum : public frustum_base
{
protected:
	bool (*overlap_sphere)(const frustum*, const _sphere*) = nullptr;

	template <u32 Count>
	static bool template_overlap_sphere(const frustum* self, const _sphere* s)
	{
		for (u32 i = 0; i < Count; ++i)
		{
			if (self->planes[i].classify(s->P) > s->R)
				return false;
		}
		return true;
	}

public:
	void _finalize()
	{
		switch (planes.size())
		{
		case 0:  overlap_sphere = &template_overlap_sphere<0>; break;
		case 1:  overlap_sphere = &template_overlap_sphere<1>; break;
		case 2:  overlap_sphere = &template_overlap_sphere<2>; break;
		case 3:  overlap_sphere = &template_overlap_sphere<3>; break;
		case 4:  overlap_sphere = &template_overlap_sphere<4>; break;
		case 5:  overlap_sphere = &template_overlap_sphere<5>; break;
		case 6:  overlap_sphere = &template_overlap_sphere<6>; break;
		case 7:  overlap_sphere = &template_overlap_sphere<7>; break;
		case 8:  overlap_sphere = &template_overlap_sphere<8>; break;
		case 9:  overlap_sphere = &template_overlap_sphere<9>; break;
		case 10: overlap_sphere = &template_overlap_sphere<10>; break;
		case 11: overlap_sphere = &template_overlap_sphere<11>; break;
		case 12: overlap_sphere = &template_overlap_sphere<12>; break;
		default:
			debug::fatal("nodefault: reached");
			overlap_sphere = &template_overlap_sphere<12>;
			break;
		}
	}

	bool test_overlap_sphere(const _sphere& s) const
	{
		return overlap_sphere ? overlap_sphere(this, &s) : true;
	}

	cullresult test_overlap_sphere(const _sphere& s, u32& test_mask) const
	{
		u32 mask = 1;
		for (u32 i = 0; i < planes.size(); ++i, mask <<= 1)
		{
			if ((mask & test_mask) == 0)
				continue;

			const float dist = planes[i].classify(s.P);
			if (dist > s.R)
			{
				test_mask = 0;
				return cr_none;
			}
			if (std::fabs(dist) >= s.R)
				test_mask &= ~mask;
		}
		return test_mask ? cr_partial : cr_full;
	}

	cullresult test_overlap_aabb(const Fvector3& bmin, const Fvector3& bmax, u32& test_mask) const
	{
		u32 mask = 1;
		for (u32 i = 0; i < planes.size(); ++i, mask <<= 1)
		{
			if ((mask & test_mask) == 0)
				continue;

			const fplane& pl = planes[i];
			const Fvector3 p_min{
				pl.n.x >= 0.0f ? bmin.x : bmax.x,
				pl.n.y >= 0.0f ? bmin.y : bmax.y,
				pl.n.z >= 0.0f ? bmin.z : bmax.z
			};
			if (pl.classify(p_min) > 0.0f)
			{
				test_mask = 0;
				return cr_none;
			}

			const Fvector3 p_max{
				pl.n.x >= 0.0f ? bmax.x : bmin.x,
				pl.n.y >= 0.0f ? bmax.y : bmin.y,
				pl.n.z >= 0.0f ? bmax.z : bmin.z
			};
			if (pl.classify(p_max) <= 0.0f)
				test_mask &= ~mask;
		}
		return test_mask ? cr_partial : cr_full;
	}

	cullresult test_overlap_sphere_aabb(const Fvector3& bmin, const Fvector3& bmax, const _sphere& s, u32& test_mask) const
	{
		u32 mask = 1;
		for (u32 i = 0; i < planes.size(); ++i, mask <<= 1)
		{
			if ((mask & test_mask) == 0)
				continue;

			const fplane& pl = planes[i];
			const float dist = pl.classify(s.P);
			if (dist > s.R)
			{
				test_mask = 0;
				return cr_none;
			}
			if (std::fabs(dist) >= s.R)
			{
				test_mask &= ~mask;
				continue;
			}

			const Fvector3 p_min{
				pl.n.x >= 0.0f ? bmin.x : bmax.x,
				pl.n.y >= 0.0f ? bmin.y : bmax.y,
				pl.n.z >= 0.0f ? bmin.z : bmax.z
			};
			if (pl.classify(p_min) > 0.0f)
			{
				test_mask = 0;
				return cr_none;
			}

			const Fvector3 p_max{
				pl.n.x >= 0.0f ? bmax.x : bmin.x,
				pl.n.y >= 0.0f ? bmax.y : bmin.y,
				pl.n.z >= 0.0f ? bmax.z : bmin.z
			};
			if (pl.classify(p_max) <= 0.0f)
				test_mask &= ~mask;
		}
		return test_mask ? cr_partial : cr_full;
	}

	frustum() = default;
	frustum(const frustum& other);
	~frustum();
	void construct_from_matrix44(const Fmatrix& m, u32 mask);
	void construct_from_points(_vector* pts, int count, _vector& eye);
	cullresult test_overlap_aabb(const _aabb3& box, u32& test_mask) const;
	cullresult test_overlap_sphere_aabb(const _aabb3& box, const _sphere& s, u32& test_mask) const;
};
static_assert(sizeof(frustum) == 432, "frustum must be 432 bytes");

void frustum_base::_clear() { planes.clear(); }
void frustum_base::_add(fplane& P) { if (planes.size() < 12) planes.push_back(P); }
void frustum_base::_add(_vector& p1, _vector& p2, _vector& p3)
{
	const float ax = p2.x - p1.x, ay = p2.y - p1.y, az = p2.z - p1.z;
	const float bx = p3.x - p1.x, by = p3.y - p1.y, bz = p3.z - p1.z;
	Fvector3 n{ ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx };
	const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
	if (len > 0.0f)
	{
		const float inv = 1.0f / len;
		n.x *= inv; n.y *= inv; n.z *= inv;
	}
	fplane pl;
	pl.n = n;
	pl.d = -(n.x * p1.x + n.y * p1.y + n.z * p1.z);
	_add(pl);
}
u32 frustum_base::get_mask() const
{
	return (planes.size() >= 32) ? 0xFFFFFFFFu : ((1u << planes.size()) - 1u);
}
u_svector<_vector, 48, u16>* frustum_base::clip_poly(
	u_svector<_vector, 48, u16>& src,
	u_svector<_vector, 48, u16>& dst,
	u32 mask) const
{
	u_svector<_vector, 48, u16>* cur = &src;
	u_svector<_vector, 48, u16>* nxt = &dst;
	for (u32 pi = 0; pi < planes.size(); ++pi)
	{
		if ((mask & (1u << pi)) == 0)
			continue;
		const fplane& pl = planes[pi];
		nxt->clear();
		const u32 cnt = static_cast<u32>(cur->size());
		if (cnt == 0)
			break;
		for (u32 i = 0; i < cnt; ++i)
		{
			const _vector& a = (*cur)[i];
			const _vector& b = (*cur)[(i + 1) % cnt];
			const float da = pl.n.x * a.x + pl.n.y * a.y + pl.n.z * a.z + pl.d;
			const float db = pl.n.x * b.x + pl.n.y * b.y + pl.n.z * b.z + pl.d;
			const bool in_a = da <= 0.0f;
			const bool in_b = db <= 0.0f;
			if (in_a)
			{
				if (nxt->size() < 48)
					nxt->push_back(a);
			}
			if (in_a != in_b)
			{
				const float denom = da - db;
				const float t = (std::fabs(denom) > 1e-12f) ? (da / denom) : 0.0f;
				_vector isect;
				isect.x = a.x + (b.x - a.x) * t;
				isect.y = a.y + (b.y - a.y) * t;
				isect.z = a.z + (b.z - a.z) * t;
				isect.w = a.w + (b.w - a.w) * t;
				if (nxt->size() < 48)
					nxt->push_back(isect);
			}
		}
		u_svector<_vector, 48, u16>* tmp = cur;
		cur = nxt;
		nxt = tmp;
	}
	return (cur->size() >= 3) ? cur : nullptr;
}

static void add_norm_plane(frustum_base& fb, float nx, float ny, float nz, float d)
{
	const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
	if (len > 1e-6f)
	{
		const float inv = 1.0f / len;
		nx *= inv; ny *= inv; nz *= inv; d *= inv;
	}
	frustum_base::fplane pl;
	pl.n = { nx, ny, nz };
	pl.d = d;
	pl.aabb_overlap_id = (nx < 0.0f ? 1u : 0u) | (ny < 0.0f ? 2u : 0u) | (nz < 0.0f ? 4u : 0u);
	fb._add(pl);
}

void frustum::construct_from_matrix44(const Fmatrix& M, u32 mask)
{
	_clear();
	if (mask & 1u)
		add_norm_plane(*this, -(M._14 + M._11), -(M._24 + M._21), -(M._34 + M._31), -(M._44 + M._41));
	if (mask & 2u)
		add_norm_plane(*this, -(M._14 - M._11), -(M._24 - M._21), -(M._34 - M._31), -(M._44 - M._41));
	if (mask & 4u)
		add_norm_plane(*this, -(M._14 - M._12), -(M._24 - M._22), -(M._34 - M._32), -(M._44 - M._42));
	if (mask & 8u)
		add_norm_plane(*this, -(M._14 + M._12), -(M._24 + M._22), -(M._34 + M._32), -(M._44 + M._42));
	if (mask & 16u)
		add_norm_plane(*this, -M._13, -M._23, -M._33, -M._43);
	if (mask & 32u)
		add_norm_plane(*this, -(M._14 - M._13), -(M._24 - M._23), -(M._34 - M._33), -(M._44 - M._43));
	_finalize();
}
frustum::frustum(const frustum& other) : frustum_base(other), overlap_sphere(other.overlap_sphere) {}
frustum::~frustum() {}
void frustum::construct_from_points(_vector* pts, int count, _vector& eye)
{
	_clear();
	if (pts && count >= 3)
	{
		for (int i = 0; i < count; ++i)
		{
			_vector p1 = eye;
			_vector p2 = pts[i];
			_vector p3 = pts[(i + 1) % count];
			_add(p1, p2, p3);
		}
	}
	_finalize();
}
frustum_base::cullresult frustum::test_overlap_aabb(const _aabb3& box, u32& test_mask) const
{
	const Fvector3 bmin{ box.min.x, box.min.y, box.min.z };
	const Fvector3 bmax{ box.max.x, box.max.y, box.max.z };
	return test_overlap_aabb(bmin, bmax, test_mask);
}
frustum_base::cullresult frustum::test_overlap_sphere_aabb(const _aabb3& box, const _sphere& s, u32& test_mask) const
{
	const Fvector3 bmin{ box.min.x, box.min.y, box.min.z };
	const Fvector3 bmax{ box.max.x, box.max.y, box.max.z };
	return test_overlap_sphere_aabb(bmin, bmax, s, test_mask);
}

template <int N>
struct frustum_data
{
	u8 _data[1632]{};
};

class UCORE_API frustum3f_prec : public frustum_data<1>, public frustum_base
{
public:
	frustum3f_prec(const frustum_base& base);
	~frustum3f_prec();

	cullresult test_overlap_obb(const _aabb3& box, u32& test_mask, const Fmatrix& m) const;
	cullresult test_overlap_sphere(const _sphere& s, u32& test_mask) const;
};
static_assert(sizeof(frustum3f_prec) == 2048, "frustum3f_prec must be 2048 bytes");

frustum3f_prec::frustum3f_prec(const frustum_base& base)
{
	static_cast<frustum_base&>(*this) = base;
}
frustum3f_prec::~frustum3f_prec() {}
frustum_base::cullresult frustum3f_prec::test_overlap_obb(const _aabb3& box, u32& test_mask, const Fmatrix&) const
{
	frustum tmp;
	static_cast<frustum_base&>(tmp) = *static_cast<const frustum_base*>(this);
	return tmp.test_overlap_aabb(box, test_mask);
}
frustum_base::cullresult frustum3f_prec::test_overlap_sphere(const _sphere& s, u32& test_mask) const
{
	frustum tmp;
	static_cast<frustum_base&>(tmp) = *static_cast<const frustum_base*>(this);
	return tmp.test_overlap_sphere(s, test_mask);
}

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

	struct fplane
	{
		Fvector3 n;
		float d = 0.0f;
		u32 aabb_overlap_id = 0;

		float classify(const Fvector3& p) const
		{
			return n.x * p.x + n.y * p.y + n.z * p.z + d;
		}
	};

	svector<fplane, 12> planes;

	void _clear();
	void _add(fplane& P);
	void _add(_vector& p1, _vector& p2, _vector& p3);
	u32 get_mask() const;
	u_svector<_vector, 48, u16>* clip_poly(
		u_svector<_vector, 48, u16>& src,
		u_svector<_vector, 48, u16>& dst,
		u32 mask) const;
};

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
	u32) const
{
	dst = src;
	return &dst;
}

void frustum::construct_from_matrix44(const Fmatrix&, u32)
{
	_clear();
	_finalize();
}
frustum::frustum(const frustum& other) : frustum_base(other), overlap_sphere(other.overlap_sphere) {}
frustum::~frustum() {}
void frustum::construct_from_points(_vector*, int, _vector&)
{
	_clear();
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

class UCORE_API frustum3f_prec : public frustum
{
public:
	frustum3f_prec(const frustum_base& base);
	~frustum3f_prec();

	cullresult test_overlap_obb(const _aabb3& box, u32& test_mask, const Fmatrix& m) const;
	cullresult test_overlap_sphere(const _sphere& s, u32& test_mask) const;
};

frustum3f_prec::frustum3f_prec(const frustum_base& base)
{
	static_cast<frustum_base&>(*this) = base;
	_finalize();
}
frustum3f_prec::~frustum3f_prec() {}
frustum_base::cullresult frustum3f_prec::test_overlap_obb(const _aabb3& box, u32& test_mask, const Fmatrix&) const
{
	return test_overlap_aabb(box, test_mask);
}
frustum_base::cullresult frustum3f_prec::test_overlap_sphere(const _sphere& s, u32& test_mask) const
{
	return frustum::test_overlap_sphere(s, test_mask);
}

#include "stdafx.h"
#include "libsphere.h"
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
};

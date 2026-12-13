#pragma once

struct _sphere
{
	Fvector3 P;
	float R;

	void set(const Fvector3& _P, float _R)
	{
		P = _P;
		R = _R;
	}

	void set(const _sphere& S)
	{
		P = S.P;
		R = S.R;
	}

	void identity()
	{
		P.set(0.0f, 0.0f, 0.0f);
		R = 1.0f;
	}

	bool contains(const Fvector3& pt) const
	{
		return P.distance_to_sqr(pt) <= (R * R);
	}

	bool contains(const _sphere& S) const
	{
		const float r_diff = R - S.R;
		if (r_diff < 0.0f)
			return false;
		return P.distance_to_sqr(S.P) <= (r_diff * r_diff);
	}

	bool intersect(const _sphere& S) const
	{
		const float r_sum = R + S.R;
		return P.distance_to_sqr(S.P) <= (r_sum * r_sum);
	}
};

using Fsphere = _sphere;

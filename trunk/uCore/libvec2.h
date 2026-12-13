#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

template <class T>
struct _vec2
{
public:
	typedef T			TYPE;
	typedef _vec2<T>	Self;
	typedef Self&		SelfRef;
	typedef const Self&	SelfCRef;
public:
	T x, y;

	inline SelfRef set(float _u, float _v) { x = static_cast<T>(_u); y = static_cast<T>(_v); return *this; }
	inline SelfRef set(double _u, double _v) { x = static_cast<T>(_u); y = static_cast<T>(_v); return *this; }
	inline SelfRef set(int _u, int _v) { x = static_cast<T>(_u); y = static_cast<T>(_v); return *this; }
	inline SelfRef set(const Self& p) { x = p.x; y = p.y; return *this; }

	inline SelfRef abs(const Self& p) { x = std::abs(p.x); y = std::abs(p.y); return *this; }
	inline SelfRef min(const Self& p) { x = std::min(x, p.x); y = std::min(y, p.y); return *this; }
	inline SelfRef min(T _x, T _y) { x = std::min(x, _x); y = std::min(y, _y); return *this; }
	inline SelfRef max(const Self& p) { x = std::max(x, p.x); y = std::max(y, p.y); return *this; }
	inline SelfRef max(T _x, T _y) { x = std::max(x, _x); y = std::max(y, _y); return *this; }

	inline SelfRef sub(T p) { x -= p; y -= p; return *this; }
	inline SelfRef sub(const Self& p) { x -= p.x; y -= p.y; return *this; }
	inline SelfRef sub(const Self& p1, const Self& p2) { x = p1.x - p2.x; y = p1.y - p2.y; return *this; }
	inline SelfRef sub(const Self& p, float d) { x = static_cast<T>(p.x - d); y = static_cast<T>(p.y - d); return *this; }

	inline SelfRef add(T p) { x += p; y += p; return *this; }
	inline SelfRef add(const Self& p) { x += p.x; y += p.y; return *this; }
	inline SelfRef add(const Self& p1, const Self& p2) { x = p1.x + p2.x; y = p1.y + p2.y; return *this; }
	inline SelfRef add(const Self& p, float d) { x = static_cast<T>(p.x + d); y = static_cast<T>(p.y + d); return *this; }

	inline SelfRef mul(const T s) { x *= s; y *= s; return *this; }
	inline SelfRef mul(const Self& p) { x *= p.x; y *= p.y; return *this; }
	inline SelfRef div(const T s) { x /= s; y /= s; return *this; }

	inline SelfRef rot90()
	{
		const T t = -x;
		x = y;
		y = t;
		return *this;
	}
	inline SelfRef cross(const Self& D) { x = D.y; y = -D.x; return *this; }

	inline T dot(const Self& p) const { return x * p.x + y * p.y; }
	inline SelfRef norm()
	{
		const T m = static_cast<T>(std::sqrt(x * x + y * y));
		x /= m;
		y /= m;
		return *this;
	}
	inline SelfRef norm_safe()
	{
		const T m = static_cast<T>(std::sqrt(x * x + y * y));
		if (m)
		{
			x /= m;
			y /= m;
		}
		return *this;
	}
	inline T distance_to(const Self& p) const
	{
		return static_cast<T>(std::sqrt((x - p.x) * (x - p.x) + (y - p.y) * (y - p.y)));
	}
	inline T square_magnitude() const { return x * x + y * y; }
	inline T magnitude() const { return static_cast<T>(std::sqrt(square_magnitude())); }

	inline SelfRef mad(const Self& p, const Self& d, T r)
	{
		x = p.x + d.x * r;
		y = p.y + d.y * r;
		return *this;
	}
	// Returns vector perpendicular to (x, y) as (y, -x).
	inline Self Cross() const
	{
		Self kCross;
		kCross.x = y;
		kCross.y = -x;
		return kCross;
	}

	inline bool similar(const Self& p, T eu, T ev) const
	{
		return std::abs(x - p.x) < eu && std::abs(y - p.y) < ev;
	}
	inline bool similar(const Self& p, float E = EPS_L) const
	{
		return std::abs(x - p.x) < E && std::abs(y - p.y) < E;
	}

	// Arithmetic average of p1 and p2.
	inline SelfRef averageA(const Self& p1, const Self& p2)
	{
		x = static_cast<T>((p1.x + p2.x) * 0.5f);
		y = static_cast<T>((p1.y + p2.y) * 0.5f);
		return *this;
	}
	// Geometric average of p1 and p2.
	inline SelfRef averageG(const Self& p1, const Self& p2)
	{
		x = static_cast<T>(std::sqrt(p1.x * p2.x));
		y = static_cast<T>(std::sqrt(p1.y * p2.y));
		return *this;
	}

	T& operator[](int i)
	{
		VERIFY(i >= 0 && i < 2);
		return (&x)[i];
	}
	const T& operator[](int i) const
	{
		VERIFY(i >= 0 && i < 2);
		return (&x)[i];
	}

	inline SelfRef normalize() { return norm(); }
	inline SelfRef normalize_safe() { return norm_safe(); }
	inline SelfRef normalize(const Self& v)
	{
		const T m = static_cast<T>(std::sqrt(v.x * v.x + v.y * v.y));
		x = v.x / m;
		y = v.y / m;
		return *this;
	}
	inline SelfRef normalize_safe(const Self& v)
	{
		const T m = static_cast<T>(std::sqrt(v.x * v.x + v.y * v.y));
		if (m)
		{
			x = v.x / m;
			y = v.y / m;
		}
		return *this;
	}
	inline float dotproduct(const Self& p) const { return static_cast<float>(dot(p)); }
	inline float crossproduct(const Self& p) const { return static_cast<float>(y * p.x - x * p.y); }

	// Returns heading angle (yaw) in radians from the (x, y) direction.
	inline float getH() const
	{
		if (fis_zero(static_cast<float>(y)))
		{
			if (fis_zero(static_cast<float>(x)))
				return 0.f;
			return (x > 0.0f) ? -PI_DIV_2 : PI_DIV_2;
		}
		if (y < 0.f)
			return -(std::atan(static_cast<float>(x) / static_cast<float>(y)) - PI);
		return -std::atan(static_cast<float>(x) / static_cast<float>(y));
	}
};

typedef _vec2<float>	Fvector2;
typedef _vec2<double>	Dvector2;
typedef _vec2<int>		Ivector2;

template <class T>
bool _valid(const _vec2<T>& v)
{
	return _valid(static_cast<T>(v.x)) && _valid(static_cast<T>(v.y));
}

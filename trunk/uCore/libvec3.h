#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

template <class T>
struct _vec3
{
public:
	typedef T			TYPE;
	typedef _vec3<T>	Self;
	typedef Self&		SelfRef;
	typedef const Self&	SelfCRef;
public:
	T x, y, z;

	// Access operators
	__forceinline T& operator[](int i)
	{
		VERIFY(i >= 0 && i < 3);
		return (&x)[i];
	}
	__forceinline const T& operator[](int i) const
	{
		VERIFY(i >= 0 && i < 3);
		return (&x)[i];
	}

	__forceinline SelfRef set(T _x, T _y, T _z) { x = _x; y = _y; z = _z; return *this; }
	__forceinline SelfRef set(const _vec3<float>& v) { x = static_cast<T>(v.x); y = static_cast<T>(v.y); z = static_cast<T>(v.z); return *this; }
	__forceinline SelfRef set(const _vec3<double>& v) { x = static_cast<T>(v.x); y = static_cast<T>(v.y); z = static_cast<T>(v.z); return *this; }
	__forceinline SelfRef set(const float* p) { x = static_cast<T>(p[0]); y = static_cast<T>(p[1]); z = static_cast<T>(p[2]); return *this; }
	__forceinline SelfRef set(const double* p) { x = static_cast<T>(p[0]); y = static_cast<T>(p[1]); z = static_cast<T>(p[2]); return *this; }

	__forceinline SelfRef add(const Self& v) { x += v.x; y += v.y; z += v.z; return *this; }
	__forceinline SelfRef add(T s) { x += s; y += s; z += s; return *this; }
	__forceinline SelfRef add(const Self& a, const Self& v) { x = a.x + v.x; y = a.y + v.y; z = a.z + v.z; return *this; }
	__forceinline SelfRef add(const Self& a, T s) { x = a.x + s; y = a.y + s; z = a.z + s; return *this; }

	__forceinline SelfRef sub(const Self& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
	__forceinline SelfRef sub(T s) { x -= s; y -= s; z -= s; return *this; }
	__forceinline SelfRef sub(const Self& a, const Self& v) { x = a.x - v.x; y = a.y - v.y; z = a.z - v.z; return *this; }
	__forceinline SelfRef sub(const Self& a, T s) { x = a.x - s; y = a.y - s; z = a.z - s; return *this; }

	__forceinline SelfRef mul(const Self& v) { x *= v.x; y *= v.y; z *= v.z; return *this; }
	__forceinline SelfRef mul(T s) { x *= s; y *= s; z *= s; return *this; }
	__forceinline SelfRef mul(const Self& a, const Self& v) { x = a.x * v.x; y = a.y * v.y; z = a.z * v.z; return *this; }
	__forceinline SelfRef mul(const Self& a, T s) { x = a.x * s; y = a.y * s; z = a.z * s; return *this; }

	__forceinline SelfRef div(const Self& v) { x /= v.x; y /= v.y; z /= v.z; return *this; }
	__forceinline SelfRef div(T s) { x /= s; y /= s; z /= s; return *this; }
	__forceinline SelfRef div(const Self& a, const Self& v) { x = a.x / v.x; y = a.y / v.y; z = a.z / v.z; return *this; }
	__forceinline SelfRef div(const Self& a, T s) { x = a.x / s; y = a.y / s; z = a.z / s; return *this; }

	__forceinline SelfRef invert() { x = -x; y = -y; z = -z; return *this; }
	__forceinline SelfRef invert(const Self& a) { x = -a.x; y = -a.y; z = -a.z; return *this; }

	__forceinline SelfRef min(const Self& v1, const Self& v2) { x = std::min(v1.x, v2.x); y = std::min(v1.y, v2.y); z = std::min(v1.z, v2.z); return *this; }
	__forceinline SelfRef min(const Self& v) { x = std::min(x, v.x); y = std::min(y, v.y); z = std::min(z, v.z); return *this; }
	__forceinline SelfRef max(const Self& v1, const Self& v2) { x = std::max(v1.x, v2.x); y = std::max(v1.y, v2.y); z = std::max(v1.z, v2.z); return *this; }
	__forceinline SelfRef max(const Self& v) { x = std::max(x, v.x); y = std::max(y, v.y); z = std::max(z, v.z); return *this; }

	__forceinline SelfRef abs(const Self& v) { x = std::abs(v.x); y = std::abs(v.y); z = std::abs(v.z); return *this; }
	__forceinline bool similar(const Self& v, T E = EPS_L) const { return std::abs(x - v.x) < E && std::abs(y - v.y) < E && std::abs(z - v.z) < E; }

	__forceinline SelfRef set_length(T l)
	{
		mul(l / magnitude());
		return *this;
	}

	// Align vector3 by horizontal axis (!y)
	__forceinline SelfRef align()
	{
		y = 0;
		if (std::abs(z) >= std::abs(x))
		{
			z /= std::abs(z ? z : static_cast<T>(1));
			x = 0;
		}
		else
		{
			x /= std::abs(x);
			z = 0;
		}
		return *this;
	}

	// Zeroes components smaller than Epsilon.
	__forceinline SelfRef squeeze(T Epsilon)
	{
		if (std::abs(x) < Epsilon) x = 0;
		if (std::abs(y) < Epsilon) y = 0;
		if (std::abs(z) < Epsilon) z = 0;
		return *this;
	}

	// Clamp vector3 component-wise into [min, max].
	__forceinline SelfRef clamp(const Self& min, const Self max)
	{
		::clamp(x, min.x, max.x);
		::clamp(y, min.y, max.y);
		::clamp(z, min.z, max.z);
		return *this;
	}

	__forceinline SelfRef clamp(const Self& _v)
	{
		Self v;
		v.x = std::abs(_v.x);
		v.y = std::abs(_v.y);
		v.z = std::abs(_v.z);
		::clamp(x, -v.x, v.x);
		::clamp(y, -v.y, v.y);
		::clamp(z, -v.z, v.z);
		return *this;
	}

	// Interpolate vectors (inertion): this = v * this + (1 - v) * p.
	__forceinline SelfRef inertion(const Self& p, T v)
	{
		const T inv = static_cast<T>(1) - v;
		x = v * x + inv * p.x;
		y = v * y + inv * p.y;
		z = v * z + inv * p.z;
		return *this;
	}
	__forceinline SelfRef average(const Self& p)
	{
		x = (x + p.x) * static_cast<T>(0.5);
		y = (y + p.y) * static_cast<T>(0.5);
		z = (z + p.z) * static_cast<T>(0.5);
		return *this;
	}
	__forceinline SelfRef average(const Self& p1, const Self& p2)
	{
		x = (p1.x + p2.x) * static_cast<T>(0.5);
		y = (p1.y + p2.y) * static_cast<T>(0.5);
		z = (p1.z + p2.z) * static_cast<T>(0.5);
		return *this;
	}
	__forceinline SelfRef lerp(const Self& p1, const Self& p2, T t)
	{
		const T invt = static_cast<T>(1) - t;
		x = p1.x * invt + p2.x * t;
		y = p1.y * invt + p2.y * t;
		z = p1.z * invt + p2.z * t;
		return *this;
	}

	// Direct vector3 from point P by dir D with length M
	__forceinline SelfRef mad(const Self& d, T m) { x += d.x * m; y += d.y * m; z += d.z * m; return *this; }
	__forceinline SelfRef mad(const Self& p, const Self& d, T m) { x = p.x + d.x * m; y = p.y + d.y * m; z = p.z + d.z * m; return *this; }
	__forceinline SelfRef mad(const Self& d, const Self& s) { x += d.x * s.x; y += d.y * s.y; z += d.z * s.z; return *this; }
	__forceinline SelfRef mad(const Self& p, const Self& d, const Self& s) { x = p.x + d.x * s.x; y = p.y + d.y * s.y; z = p.z + d.z * s.z; return *this; }

	__forceinline T square_magnitude() const { return x * x + y * y + z * z; }
	__forceinline T magnitude() const { return static_cast<T>(std::sqrt(square_magnitude())); }

	// Normalizes in-place and returns the original magnitude.
	__forceinline T normalize_magn()
	{
		VERIFY(square_magnitude() > std::numeric_limits<T>::min());
		const T len = magnitude();
		const T inv_len = static_cast<T>(1) / len;
		x *= inv_len;
		y *= inv_len;
		z *= inv_len;
		return len;
	}

	__forceinline SelfRef normalize()
	{
		VERIFY(square_magnitude() > std::numeric_limits<T>::min());
		const T mag = static_cast<T>(std::sqrt(static_cast<T>(1) / (x * x + y * y + z * z)));
		x *= mag;
		y *= mag;
		z *= mag;
		return *this;
	}

	__forceinline SelfRef normalize_safe()
	{
		T mag = x * x + y * y + z * z;
		if (mag > std::numeric_limits<T>::min())
		{
			mag = static_cast<T>(std::sqrt(static_cast<T>(1) / mag));
			x *= mag;
			y *= mag;
			z *= mag;
		}
		return *this;
	}

	__forceinline SelfRef normalize(const Self& v)
	{
		VERIFY((v.x * v.x + v.y * v.y + v.z * v.z) > flt_zero);
		const T mag = static_cast<T>(std::sqrt(static_cast<T>(1) / (v.x * v.x + v.y * v.y + v.z * v.z)));
		x = v.x * mag;
		y = v.y * mag;
		z = v.z * mag;
		return *this;
	}

	__forceinline SelfRef normalize_safe(const Self& v)
	{
		T mag = v.x * v.x + v.y * v.y + v.z * v.z;
		if (mag > std::numeric_limits<T>::min())
		{
			mag = static_cast<T>(std::sqrt(static_cast<T>(1) / mag));
			x = v.x * mag;
			y = v.y * mag;
			z = v.z * mag;
		}
		return *this;
	}

	__forceinline SelfRef random_dir()
	{
		z = std::cos(urandom::primary.f() * PI);
		const T a = static_cast<T>(urandom::primary.f() * PI_MUL_2);
		const T r = static_cast<T>(std::sqrt(static_cast<T>(1) - z * z));
		const T sa = static_cast<T>(std::sin(a));
		const T ca = static_cast<T>(std::cos(a));
		x = r * ca;
		y = r * sa;
		return *this;
	}

	__forceinline SelfRef random_dir(const Self& ConeAxis, float ConeAngle)
	{
		Self rnd;
		rnd.random_dir();
		mad(ConeAxis, rnd, static_cast<T>(urandom::primary.f() * std::tan(ConeAngle)));
		normalize();
		return *this;
	}

	__forceinline SelfRef random_point(const Self& BoxSize)
	{
		x = static_cast<T>(urandom::normal::fs(static_cast<float>(BoxSize.x)));
		y = static_cast<T>(urandom::normal::fs(static_cast<float>(BoxSize.y)));
		z = static_cast<T>(urandom::normal::fs(static_cast<float>(BoxSize.z)));
		return *this;
	}

	__forceinline SelfRef random_point(T r)
	{
		random_dir();
		mul(static_cast<T>(urandom::primary.f() * static_cast<float>(r)));
		return *this;
	}

	__forceinline T dotproduct(const Self& v) const { return x * v.x + y * v.y + z * v.z; }

	__forceinline SelfRef crossproduct(const Self& v1, const Self& v2)
	{
		x = v1.y * v2.z - v1.z * v2.y;
		y = v1.z * v2.x - v1.x * v2.z;
		z = v1.x * v2.y - v1.y * v2.x;
		return *this;
	}

	__forceinline T distance_to_xz(const Self& v) const
	{
		return static_cast<T>(std::sqrt((x - v.x) * (x - v.x) + (z - v.z) * (z - v.z)));
	}
	__forceinline T distance_to_xz_sqr(const Self& v) const
	{
		return (x - v.x) * (x - v.x) + (z - v.z) * (z - v.z);
	}
	__forceinline T distance_to_sqr(const Self& v) const
	{
		return (x - v.x) * (x - v.x) + (y - v.y) * (y - v.y) + (z - v.z) * (z - v.z);
	}
	__forceinline T distance_to(const Self& v) const
	{
		return static_cast<T>(std::sqrt(distance_to_sqr(v)));
	}

	// Barycentric coordinates
	__forceinline SelfRef from_bary(const Self& V1, const Self& V2, const Self& V3, T u, T v, T w)
	{
		x = V1.x * u + V2.x * v + V3.x * w;
		y = V1.y * u + V2.y * v + V3.y * w;
		z = V1.z * u + V2.z * v + V3.z * w;
		return *this;
	}
	__forceinline SelfRef from_bary(const Self& V1, const Self& V2, const Self& V3, const Self& B)
	{
		return from_bary(V1, V2, V3, B.x, B.y, B.z);
	}
	__forceinline SelfRef from_bary4(const Self& V1, const Self& V2, const Self& V3, const Self& V4, T u, T v, T w, T t)
	{
		x = V1.x * u + V2.x * v + V3.x * w + V4.x * t;
		y = V1.y * u + V2.y * v + V3.y * w + V4.y * t;
		z = V1.z * u + V2.z * v + V3.z * w + V4.z * t;
		return *this;
	}

	__forceinline SelfRef mknormal_non_normalized(const Self& p0, const Self& p1, const Self& p2)
	{
		Self v01, v12;
		v01.sub(p1, p0);
		v12.sub(p2, p1);
		return crossproduct(v01, v12);
	}
	__forceinline SelfRef mknormal(const Self& p0, const Self& p1, const Self& p2)
	{
		mknormal_non_normalized(p0, p1, p2);
		return normalize_safe();
	}

	__forceinline SelfRef setHP(T h, T p)
	{
		const T _ch = static_cast<T>(std::cos(h));
		const T _cp = static_cast<T>(std::cos(p));
		const T _sh = static_cast<T>(std::sin(h));
		const T _sp = static_cast<T>(std::sin(p));
		x = -_cp * _sh;
		y = _sp;
		z = _cp * _ch;
		return *this;
	}

	__forceinline void getHP(T& h, T& p) const
	{
		if (fis_zero(static_cast<float>(x)) && fis_zero(static_cast<float>(z)))
		{
			h = static_cast<T>(0);
			p = !fis_zero(static_cast<float>(y)) ? static_cast<T>((y > 0.0f) ? PI_DIV_2 : -PI_DIV_2) : static_cast<T>(0);
			return;
		}

		if (fis_zero(static_cast<float>(z)))
			h = static_cast<T>((x > 0.0f) ? -PI_DIV_2 : PI_DIV_2);
		else if (z < 0.0f)
			h = static_cast<T>(-(std::atan(static_cast<float>(x) / static_cast<float>(z)) - PI));
		else
			h = static_cast<T>(-std::atan(static_cast<float>(x) / static_cast<float>(z)));

		const float hyp = std::sqrt(static_cast<float>(x * x + z * z));
		if (fis_zero(hyp))
			p = static_cast<T>((y > 0.0f) ? PI_DIV_2 : -PI_DIV_2);
		else
			p = static_cast<T>(std::atan(static_cast<float>(y) / hyp));
	}

	__forceinline float getH() const
	{
		if (fis_zero(static_cast<float>(x)) && fis_zero(static_cast<float>(z)))
			return 0.0f;
		if (fis_zero(static_cast<float>(z)))
			return (x > 0.0f) ? -PI_DIV_2 : PI_DIV_2;
		if (z < 0.0f)
			return -(std::atan(static_cast<float>(x) / static_cast<float>(z)) - PI);
		return -std::atan(static_cast<float>(x) / static_cast<float>(z));
	}

	__forceinline float getP() const
	{
		if (fis_zero(static_cast<float>(x)) && fis_zero(static_cast<float>(z)))
		{
			if (!fis_zero(static_cast<float>(y)))
				return (y > 0.0f) ? PI_DIV_2 : -PI_DIV_2;
			return 0.0f;
		}
		const float hyp = std::sqrt(static_cast<float>(x * x + z * z));
		if (fis_zero(hyp))
			return (y > 0.0f) ? PI_DIV_2 : -PI_DIV_2;
		return std::atan(static_cast<float>(y) / hyp);
	}

	__forceinline SelfRef reflect(const Self& dir, const Self& norm)
	{
		return mad(dir, norm, static_cast<T>(-2) * dir.dotproduct(norm));
	}
	__forceinline SelfRef slide(const Self& dir, const Self& norm)
	{
		return mad(dir, norm, -dir.dotproduct(norm));
	}

	__forceinline static void generate_orthonormal_basis(const _vec3<T>& dir, _vec3<T>& up, _vec3<T>& right)
	{
		if (std::abs(dir.x) >= std::abs(dir.y))
		{
			const T fInvLength = static_cast<T>(1.0 / std::sqrt(dir.x * dir.x + dir.z * dir.z));
			up.x = -dir.z * fInvLength;
			up.y = 0;
			up.z = dir.x * fInvLength;
		}
		else
		{
			const T fInvLength = static_cast<T>(1.0 / std::sqrt(dir.y * dir.y + dir.z * dir.z));
			up.x = 0;
			up.y = dir.z * fInvLength;
			up.z = -dir.y * fInvLength;
		}
		right.crossproduct(up, dir);
	}

	__forceinline static void generate_orthonormal_basis_normalized(_vec3<T>& dir, _vec3<T>& up, _vec3<T>& right)
	{
		dir.normalize();
		if (fsimilar(static_cast<float>(dir.y), 1.f, EPS))
		{
			up.set(0.f, 0.f, 1.f);
			const T fInvLength = static_cast<T>(1.0 / std::sqrt(dir.x * dir.x + dir.y * dir.y));
			right.x = -dir.y * fInvLength;
			right.y = dir.x * fInvLength;
			right.z = 0;

			up.x = -dir.z * right.y;
			up.y = dir.z * right.x;
			up.z = dir.x * right.y - dir.y * right.x;
		}
		else
		{
			up.set(0.f, 1.f, 0.f);
			const T fInvLength = static_cast<T>(1.0 / std::sqrt(dir.x * dir.x + dir.z * dir.z));
			right.x = dir.z * fInvLength;
			right.y = 0;
			right.z = -dir.x * fInvLength;

			up.x = dir.y * right.z;
			up.y = dir.z * right.x - dir.x * right.z;
			up.z = -dir.y * right.x;
		}
	}
};

typedef _vec3<float>	Fvector3;
typedef _vec3<double>	Dvector3;
typedef _vec3<s32>		Ivector3;

template <class T>
bool _valid(const _vec3<T>& v)
{
	return _valid(static_cast<T>(v.x)) && _valid(static_cast<T>(v.y)) && _valid(static_cast<T>(v.z));
}

template <class T>
bool _valid(const _vec3<T>* v)
{
	return v && _valid(static_cast<T>(v->x)) && _valid(static_cast<T>(v->y)) && _valid(static_cast<T>(v->z));
}

//////////////////////////////////////////////////////////////////////////
#pragma warning(push)
#pragma warning(disable:4244)
__forceinline double rsqrt(double v) { return 1.0 / std::sqrt(v); }

// Normalizes 3-float array with high precision fallback for near-zero magnitudes.
__forceinline bool exact_normalize(float* a)
{
	const double sqr_magnitude = static_cast<double>(a[0]) * a[0] + static_cast<double>(a[1]) * a[1] + static_cast<double>(a[2]) * a[2];
	const double epsilon = 1.192092896e-05F;
	if (sqr_magnitude > epsilon)
	{
		const double l = rsqrt(sqr_magnitude);
		a[0] *= l;
		a[1] *= l;
		a[2] *= l;
		return true;
	}

	double a0 = a[0];
	double a1 = a[1];
	double a2 = a[2];
	const double aa0 = std::abs(a0);
	const double aa1 = std::abs(a1);
	const double aa2 = std::abs(a2);

	if (aa2 > aa0 && aa2 > aa1)
	{
		// aa2 is largest
		a0 /= aa2;
		a1 /= aa2;
		const double l = rsqrt(a0 * a0 + a1 * a1 + 1.0);
		a[0] = a0 * l;
		a[1] = a1 * l;
		a[2] = std::copysign(l, a2);
	}
	else if (aa1 > aa0)
	{
		// aa1 is largest
		a0 /= aa1;
		a2 /= aa1;
		const double l = rsqrt(a0 * a0 + a2 * a2 + 1.0);
		a[0] = a0 * l;
		a[1] = std::copysign(l, a1);
		a[2] = a2 * l;
	}
	else
	{
		// aa0 is largest
		if (aa0 <= 0.0)
		{
			a[0] = 0.0f;
			a[1] = 1.0f;
			a[2] = 0.0f;
			return false;
		}
		a1 /= aa0;
		a2 /= aa0;
		const double l = rsqrt(a1 * a1 + a2 * a2 + 1.0);
		a[0] = std::copysign(l, a0);
		a[1] = a1 * l;
		a[2] = a2 * l;
	}
	return true;
}

__forceinline bool exact_normalize(Fvector3& a) { return exact_normalize(&a.x); }
#pragma warning(pop)

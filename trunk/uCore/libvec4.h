#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

template <class T>
struct _vec4
{
	typedef T			TYPE;
	typedef _vec4<T>	Self;
	typedef Self&		SelfRef;
	typedef const Self&	SelfCRef;
public:
	T x, y, z, w;

	inline T& operator[](int i)
	{
		VERIFY(i >= 0 && i < 4);
		return (&x)[i];
	}
	inline const T& operator[](int i) const
	{
		VERIFY(i >= 0 && i < 4);
		return (&x)[i];
	}

	inline SelfRef set(T _x, T _y, T _z, T _w = static_cast<T>(1)) { x = _x; y = _y; z = _z; w = _w; return *this; }
	inline SelfRef set(const Self& v) { x = v.x; y = v.y; z = v.z; w = v.w; return *this; }

	inline SelfRef add(const Self& v) { x += v.x; y += v.y; z += v.z; w += v.w; return *this; }
	inline SelfRef add(T s) { x += s; y += s; z += s; w += s; return *this; }
	inline SelfRef add(const Self& a, const Self& v) { x = a.x + v.x; y = a.y + v.y; z = a.z + v.z; w = a.w + v.w; return *this; }
	inline SelfRef add(const Self& a, T s) { x = a.x + s; y = a.y + s; z = a.z + s; w = a.w + s; return *this; }

	inline SelfRef sub(T _x, T _y, T _z, T _w = static_cast<T>(1)) { x -= _x; y -= _y; z -= _z; w -= _w; return *this; }
	inline SelfRef sub(const Self& v) { x -= v.x; y -= v.y; z -= v.z; w -= v.w; return *this; }
	inline SelfRef sub(T s) { x -= s; y -= s; z -= s; w -= s; return *this; }
	inline SelfRef sub(const Self& a, const Self& v) { x = a.x - v.x; y = a.y - v.y; z = a.z - v.z; w = a.w - v.w; return *this; }
	inline SelfRef sub(const Self& a, T s) { x = a.x - s; y = a.y - s; z = a.z - s; w = a.w - s; return *this; }

	inline SelfRef mul(T _x, T _y, T _z, T _w = static_cast<T>(1)) { x *= _x; y *= _y; z *= _z; w *= _w; return *this; }
	inline SelfRef mul(const Self& v) { x *= v.x; y *= v.y; z *= v.z; w *= v.w; return *this; }
	inline SelfRef mul(T s) { x *= s; y *= s; z *= s; w *= s; return *this; }
	inline SelfRef mul(const Self& a, const Self& v) { x = a.x * v.x; y = a.y * v.y; z = a.z * v.z; w = a.w * v.w; return *this; }
	inline SelfRef mul(const Self& a, T s) { x = a.x * s; y = a.y * s; z = a.z * s; w = a.w * s; return *this; }

	inline SelfRef div(const Self& v) { x /= v.x; y /= v.y; z /= v.z; w /= v.w; return *this; }
	inline SelfRef div(T s) { x /= s; y /= s; z /= s; w /= s; return *this; }
	inline SelfRef div(const Self& a, const Self& v) { x = a.x / v.x; y = a.y / v.y; z = a.z / v.z; w = a.w / v.w; return *this; }
	inline SelfRef div(const Self& a, T s) { x = a.x / s; y = a.y / s; z = a.z / s; w = a.w / s; return *this; }

	inline bool similar(const Self& v, T E = EPS_L) const
	{
		return std::abs(x - v.x) < E && std::abs(y - v.y) < E && std::abs(z - v.z) < E && std::abs(w - v.w) < E;
	}

	inline T magnitude_sqr() const { return x * x + y * y + z * z + w * w; }
	inline T magnitude() const { return static_cast<T>(std::sqrt(magnitude_sqr())); }
	inline SelfRef normalize() { return mul(static_cast<T>(1) / magnitude()); }

	inline SelfRef lerp(const Self& p1, const Self& p2, T t)
	{
		const T invt = static_cast<T>(1) - t;
		x = p1.x * invt + p2.x * t;
		y = p1.y * invt + p2.y * t;
		z = p1.z * invt + p2.z * t;
		w = p1.w * invt + p2.w * t;
		return *this;
	}
};

typedef _vec4<float>	Fvector;
typedef _vec4<double>	Dvector;
typedef _vec4<s32>		Ivector;
typedef _vec4<s16>		Svector;

typedef _vec4<float>	Fvector4;
typedef _vec4<double>	Dvector4;
typedef _vec4<s32>		Ivector4;
typedef _vec4<s16>		Svector4;

template <class T>
bool _valid(const _vec4<T>& v)
{
	return _valid(static_cast<T>(v.x)) && _valid(static_cast<T>(v.y)) && _valid(static_cast<T>(v.z)) && _valid(static_cast<T>(v.w));
}

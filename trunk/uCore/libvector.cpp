#include "stdafx.h"
#include "libvector.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numbers>

namespace
{
	inline __m128 mask_xyz_only()
	{
		return _mm_castsi128_ps(_mm_setr_epi32(-1, -1, -1, 0));
	}

	inline __m128 mask_sign_all()
	{
		return _mm_castsi128_ps(_mm_set1_epi32(static_cast<int>(0x80000000u)));
	}

	inline __m128 mask_sign_xyz()
	{
		return _mm_castsi128_ps(_mm_setr_epi32(
			static_cast<int>(0x80000000u),
			static_cast<int>(0x80000000u),
			static_cast<int>(0x80000000u),
			0));
	}

	inline __m128 mask_abs_all()
	{
		return _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
	}

	inline float dot3_sse(__m128 a, __m128 b)
	{
		const __m128 mul = _mm_mul_ps(a, b);
		const __m128 y = _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(1, 1, 1, 1));
		const __m128 z = _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(2, 2, 2, 2));
		return _mm_cvtss_f32(_mm_add_ss(mul, _mm_add_ss(y, z)));
	}

	inline float dot4_sse(__m128 a, __m128 b)
	{
		const __m128 mul = _mm_mul_ps(a, b);
		const __m128 sum = _mm_add_ps(_mm_movehl_ps(mul, mul), mul);
		return _mm_cvtss_f32(_mm_add_ss(sum, _mm_shuffle_ps(sum, sum, 1)));
	}

	inline float rsqrt_nr1(float len_sq)
	{
		const float inv = 1.0f / std::sqrt(len_sq);
		return inv * (3.0f - len_sq * inv * inv) * 0.5f;
	}

	inline float next_rand_unit(urandom::simple* R)
	{
		return R ? R->f() : urandom::simple::f();
	}
}

char* implement::p_memmove(char* dst0, char* src0, unsigned int length)
{
	if (length > 0)
		std::memmove(dst0, src0, static_cast<size_t>(length));
	return dst0;
}

_vector::_vector()
{
	m = _mm_setzero_ps();
}

_vector::_vector(float _x, float _y, float _z, float _w)
{
	m = _mm_setr_ps(_x, _y, _z, _w);
}

_vector::_vector(const _vector* v)
{
	R_ASSERT(v);
	m = v->m;
}

_vector::_vector(_vector* v)
{
	R_ASSERT(v);
	m = v->m;
}

_vector::_vector(const _vec3<float>* v)
{
	R_ASSERT(v);
	m = _mm_setr_ps(v->x, v->y, v->z, std::numeric_limits<float>::quiet_NaN());
}

_vector* _vector::operator=(const _vector* v)
{
	R_ASSERT(v);
	m = v->m;
	return this;
}

_vector* _vector::set(float _x, float _y, float _z, float _w)
{
	m = _mm_setr_ps(_x, _y, _z, _w);
	return this;
}

_vector* _vector::set(const _vector* v)
{
	R_ASSERT(v);
	m = v->m;
	return this;
}

_vector* _vector::set(_vector* v)
{
	R_ASSERT(v);
	m = v->m;
	return this;
}

_vector* _vector::set(const _vec3<float>* vec)
{
	R_ASSERT(vec);
	m = _mm_setr_ps(vec->x, vec->y, vec->z, std::numeric_limits<float>::quiet_NaN());
	return this;
}

_vector* _vector::set(const _vec4<float>* v)
{
	R_ASSERT(v);
	m = _mm_setr_ps(v->x, v->y, v->z, v->w);
	return this;
}

_vector* _vector::set3fw(const _vec3<float>* v, double _w)
{
	R_ASSERT(v);
	m = _mm_setr_ps(v->x, v->y, v->z, static_cast<float>(_w));
	return this;
}

_vector* _vector::set_w0()
{
	m = _mm_and_ps(m, mask_xyz_only());
	return this;
}

_vector* _vector::set_w1()
{
	m = _mm_setr_ps(x, y, z, 1.0f);
	return this;
}

_vector* _vector::set_zero()
{
	m = _mm_setzero_ps();
	return this;
}

_vector* _vector::set_all(float s)
{
	m = _mm_set1_ps(s);
	return this;
}

_vector* _vector::set_angle_y(float yaw)
{
	y = 0.0f;
	x = std::sin(yaw);
	z = std::cos(yaw);
	return this;
}

_vector* _vector::set_angles_xy(float _x, float _y)
{
	const float sin_pitch = std::sin(_x);
	const float cos_pitch = std::cos(_x);
	const float sin_yaw = std::sin(_y);
	const float cos_yaw = std::cos(_y);

	x = sin_yaw * cos_pitch;
	y = -sin_pitch;
	z = cos_yaw * cos_pitch;
	return this;
}

_vector* _vector::vec3()
{
	return this;
}

_vector* _vector::vec4()
{
	return this;
}

_vector* _vector::add(const _vector* v)
{
	m = _mm_add_ps(m, v->m);
	return this;
}

_vector* _vector::add(const _vector* a, const _vector* v)
{
	m = _mm_add_ps(a->m, v->m);
	return this;
}

_vector* _vector::sub(const _vector* v)
{
	m = _mm_sub_ps(m, v->m);
	return this;
}

_vector* _vector::sub(const _vector* a, const _vector* v)
{
	m = _mm_sub_ps(a->m, v->m);
	return this;
}

_vector* _vector::mul(float s)
{
	m = _mm_mul_ps(_mm_set1_ps(s), m);
	return this;
}

_vector* _vector::mul(const _vector* v)
{
	m = _mm_mul_ps(m, v->m);
	return this;
}

_vector* _vector::mul(const _vector* a, float s)
{
	m = _mm_mul_ps(_mm_set1_ps(s), a->m);
	return this;
}

_vector* _vector::mul(const _vector* a, const _vector* v)
{
	m = _mm_mul_ps(a->m, v->m);
	return this;
}

_vector* _vector::div(float s)
{
	m = _mm_div_ps(m, _mm_set1_ps(s));
	return this;
}

_vector* _vector::div(const _vector* v)
{
	m = _mm_div_ps(m, v->m);
	return this;
}

_vector* _vector::mad(const _vector* d, float s)
{
	m = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(s), d->m), m);
	return this;
}

_vector* _vector::mad(const _vector* p, const _vector* d, float s)
{
	m = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(s), d->m), p->m);
	return this;
}

_vector* _vector::lerp(const _vector* p1, const _vector* p2, float t)
{
	m = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(p2->m, p1->m), _mm_set1_ps(t)), p1->m);
	return this;
}

_vector* _vector::abs()
{
	m = _mm_and_ps(m, mask_abs_all());
	return this;
}

_vector* _vector::negate()
{
	m = _mm_xor_ps(m, mask_sign_all());
	return this;
}

_vector* _vector::negate3()
{
	m = _mm_xor_ps(m, mask_sign_xyz());
	return this;
}

_vector* _vector::negate3(const _vector* a)
{
	m = _mm_xor_ps(a->m, mask_sign_xyz());
	return this;
}

_vector* _vector::max(const _vector* v)
{
	m = _mm_max_ps(m, v->m);
	return this;
}

_vector* _vector::max(const _vector* v1, const _vector* v2)
{
	m = _mm_max_ps(v1->m, v2->m);
	return this;
}

_vector* _vector::max_1(const _vector* v1, const _vector* v2)
{
	*this = *v1;
	x = std::max(v1->x, v2->x);
	return this;
}

_vector* _vector::min(const _vector* v)
{
	m = _mm_min_ps(m, v->m);
	return this;
}

_vector* _vector::min(const _vector* v1, const _vector* v2)
{
	m = _mm_min_ps(v1->m, v2->m);
	return this;
}

_vector* _vector::min_1(const _vector* v1, const _vector* v2)
{
	*this = *v1;
	x = std::min(v1->x, v2->x);
	return this;
}

_vector* _vector::splat_x(const _vector* v)
{
	m = _mm_shuffle_ps(v->m, v->m, _MM_SHUFFLE(0, 0, 0, 0));
	return this;
}

_vector* _vector::splat_y(const _vector* v)
{
	m = _mm_shuffle_ps(v->m, v->m, _MM_SHUFFLE(1, 1, 1, 1));
	return this;
}

_vector* _vector::splat_z(const _vector* v)
{
	m = _mm_shuffle_ps(v->m, v->m, _MM_SHUFFLE(2, 2, 2, 2));
	return this;
}

float _vector::dp2(const _vector* v, const _vector* d)
{
	const __m128 mul = _mm_mul_ps(v->m, d->m);
	return _mm_cvtss_f32(_mm_add_ss(mul, _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(1, 1, 1, 1))));
}

float _vector::dp3(const _vector* v)
{
	return dot3_sse(m, v->m);
}

float _vector::dp3(const _vector* v, const _vector* d)
{
	return dot3_sse(v->m, d->m);
}

float _vector::dp4(const _vector* v, const _vector* d)
{
	return dot4_sse(v->m, d->m);
}

float _vector::len2sq()
{
	return dp2(this, this);
}

float _vector::len2_xz()
{
	return std::sqrt(len2sq_xz());
}

float _vector::len2sq_xz()
{
	const __m128 sq = _mm_mul_ps(m, m);
	return _mm_cvtss_f32(_mm_add_ss(sq, _mm_shuffle_ps(sq, sq, _MM_SHUFFLE(2, 2, 2, 2))));
}

float _vector::len3()
{
	return std::sqrt(len3sq());
}

float _vector::len3sq()
{
	return dot3_sse(m, m);
}

float _vector::len4sq()
{
	return dot4_sse(m, m);
}

float _vector::distance2sq(const _vector* v)
{
	const __m128 diff = _mm_sub_ps(m, v->m);
	const __m128 sq = _mm_mul_ps(diff, diff);
	return _mm_cvtss_f32(_mm_add_ss(sq, _mm_shuffle_ps(sq, sq, _MM_SHUFFLE(1, 1, 1, 1))));
}

float _vector::distance2_xz(const _vector* v)
{
	return std::sqrt(distance2sq_xz(v));
}

float _vector::distance2sq_xz(const _vector* v)
{
	_vector diff;
	diff.m = _mm_sub_ps(m, v->m);
	diff.y = 0.0f;
	return dot3_sse(diff.m, diff.m);
}

float _vector::distance3(const _vector* v)
{
	return std::sqrt(distance3sq(v));
}

float _vector::distance3sq(const _vector* v)
{
	const __m128 diff = _mm_sub_ps(m, v->m);
	return dot3_sse(diff, diff);
}

_vector* _vector::cross3(const _vector* v0, const _vector* v1)
{
	R_ASSERT(v0 != this && v1 != this);
	m = _mm_sub_ps(
		_mm_mul_ps(_mm_shuffle_ps(v0->m, v0->m, 201), _mm_shuffle_ps(v1->m, v1->m, 210)),
		_mm_mul_ps(_mm_shuffle_ps(v0->m, v0->m, 210), _mm_shuffle_ps(v1->m, v1->m, 201)));
	return this;
}

_vector* _vector::reflect3(const _vector* dir, const _vector* norm)
{
	const float neg_two_dot = -2.0f * dot3_sse(norm->m, dir->m);
	m = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(neg_two_dot), norm->m), dir->m);
	return this;
}

_vector* _vector::nrm3()
{
	const float inv_len = rsqrt_nr1(dot3_sse(m, m));
	m = _mm_mul_ps(_mm_set1_ps(inv_len), m);
	return this;
}

_vector* _vector::nrm3(const _vector* v)
{
	const float inv_len = rsqrt_nr1(dot3_sse(v->m, v->m));
	m = _mm_mul_ps(_mm_set1_ps(inv_len), v->m);
	return this;
}

float _vector::nrm3m()
{
	const float len = std::sqrt(dot3_sse(m, m));
	m = _mm_div_ps(m, _mm_set1_ps(len));
	return len;
}

float _vector::nrm3m(const _vector* v)
{
	const float len = std::sqrt(dot3_sse(v->m, v->m));
	m = _mm_div_ps(v->m, _mm_set1_ps(len));
	return len;
}

float _vector::nrm3ms()
{
	const float len = std::sqrt(dot3_sse(m, m));
	if (len == 0.0f)
		m = _mm_setzero_ps();
	else
		m = _mm_div_ps(m, _mm_set1_ps(len));
	return len;
}

_vector* _vector::nrm4()
{
	const float inv_len = rsqrt_nr1(dot4_sse(m, m));
	m = _mm_mul_ps(_mm_set1_ps(inv_len), m);
	return this;
}

bool _vector::equal(const _vector* vector)
{
	return _mm_movemask_ps(_mm_cmpeq_ps(vector->m, m)) == 15;
}

bool _vector::similar3(const _vector* v, float E)
{
	const __m128 abs_diff = _mm_and_ps(_mm_sub_ps(m, v->m), mask_abs_all());
	return (_mm_movemask_ps(_mm_sub_ps(abs_diff, _mm_set1_ps(E))) & 7) == 7;
}

float _vector::get_angle_y()
{
	R_ASSERT((_valid<float>(reinterpret_cast<const _vec3<float>*>(this))));
	if (x == 0.0f && z == 0.0f)
		return 0.0f;
	return std::atan2(x, z);
}

float _vector::get_angle_x()
{
	const float half_pi = std::numbers::pi_v<float> * 0.5f;
	if (x == 0.0f && z == 0.0f)
	{
		if (y == 0.0f)
			return 0.0f;
		return (y <= 0.0f) ? half_pi : -half_pi;
	}

	const float hyp = len2_xz();
	if (hyp == 0.0f)
		return (y <= 0.0f) ? half_pi : -half_pi;

	const float pitch = std::atan2(-y, hyp);
	R_ASSERT(pitch == -std::atan2(y, hyp));
	return pitch;
}

void _vector::get_angles_xy(float* _x, float* _y)
{
	R_ASSERT(_x && _y);
	const float half_pi = std::numbers::pi_v<float> * 0.5f;
	if (x == 0.0f && z == 0.0f)
	{
		*_y = 0.0f;
		if (y == 0.0f)
			*_x = 0.0f;
		else
			*_x = (y <= 0.0f) ? half_pi : -half_pi;
		return;
	}

	*_y = std::atan2(x, z);
	*_x = std::atan2(-y, len2_xz());
}

__m128* _vector::_nr1_ss(__m128* result, const __m128* f, const __m128* a)
{
	const __m128 f2 = _mm_mul_ss(*f, *f);
	const __m128 af2 = _mm_mul_ss(*a, f2);
	const __m128 t = _mm_sub_ss(_mm_set_ss(3.0f), af2);
	const __m128 prod = _mm_mul_ss(*f, t);
	*result = _mm_mul_ss(prod, _mm_set_ss(0.5f));
	return result;
}

__m128* _vector::_hadd2_xz(__m128* result, const __m128* a)
{
	*result = *a;
	result->m128_f32[0] += result->m128_f32[2];
	return result;
}

void _vector::generate_orthonormal_basis(const _vector* dir, _vector* up, _vector* right)
{
	if (std::abs(dir->x) < std::abs(dir->y))
	{
		const float len_sq = dir->z * dir->z + dir->y * dir->y;
		if (len_sq < 0.0f)
			debug::fatal("sqrt: x < 0 [%f]", len_sq);

		const float inv_len = 1.0f / std::sqrt(len_sq);
		up->x = 0.0f;
		up->y = inv_len * dir->z;
		up->z = -(inv_len * dir->y);
	}
	else
	{
		const float len_sq = dir->z * dir->z + dir->x * dir->x;
		if (len_sq < 0.0f)
			debug::fatal("sqrt: x < 0 [%f]", len_sq);

		const float inv_len = 1.0f / std::sqrt(len_sq);
		up->x = -(inv_len * dir->z);
		up->y = 0.0f;
		up->z = inv_len * dir->x;
	}

	// Cross(up, dir) with w = 0
	right->cross3(up, dir);
	right->w = 0.0f;
}

void _vector::generate_orthonormal_basis_normalized(_vector* dir, _vector* up, _vector* right)
{
	dir->mul(rsqrt_nr1(dir->len3sq()));

	constexpr float epsilon = 0.00001f;
	if (std::abs(std::abs(dir->y) - 1.0f) >= epsilon)
	{
		const float len_xz_sq = dir->x * dir->x + dir->z * dir->z;
		if (len_xz_sq < 0.0f)
			debug::fatal("sqrt: x < 0 [%f]", len_xz_sq);

		const float inv_len_xz = 1.0f / std::sqrt(len_xz_sq);
		right->set(dir->z * inv_len_xz, 0.0f, -(dir->x * inv_len_xz), 0.0f);
		up->set(dir->y * right->z, dir->z * right->x - dir->x * right->z, -(dir->y * right->x), 0.0f);
	}
	else
	{
		const float len_xy_sq = dir->x * dir->x + dir->y * dir->y;
		if (len_xy_sq < 0.0f)
			debug::fatal("sqrt: x < 0 [%f]", len_xy_sq);

		const float inv_len_xy = 1.0f / std::sqrt(len_xy_sq);
		right->set(-(dir->y * inv_len_xy), dir->x * inv_len_xy, 0.0f, 0.0f);
		up->set(-(dir->z * right->y), dir->z * right->x, dir->x * right->y - dir->y * right->x, 0.0f);
	}
}

void _vector::make_ortho_unsafe(_vector* dir, _vector* up, _vector* right)
{
	dir->nrm3();
	right->cross3(up, dir);
	right->nrm3();
	up->cross3(dir, right);
}

_vector* _vector::random_dir(urandom::simple* R)
{
	z = next_rand_unit(R) * 2.0f - 1.0f;
	const float phi = next_rand_unit(R) * (std::numbers::pi_v<float> * 2.0f);
	const float sin_theta_sq = 1.0f - (z * z);
	if (sin_theta_sq < 0.0f)
		debug::fatal("sqrt: x < 0 [%f]", sin_theta_sq);

	const float r = std::sqrt(sin_theta_sq);
	x = std::cos(phi) * r;
	y = std::sin(phi) * r;
	return this;
}

_vector* _vector::random_dir(const _vector* cone_axis, float cone_angle, urandom::simple* R)
{
	R_ASSERT2(cone_angle < (std::numbers::pi_v<float> * 0.75f), "cone_angle < M_PI*(3.f/4.f)");

	const float spread = next_rand_unit(R) * std::tan(cone_angle);
	_vector rnd;
	rnd.random_dir(R);

	mad(cone_axis, &rnd, spread);
	return nrm3();
}

_vector* _vector::random_point_box(const _vector* box_size, urandom::simple* R)
{
	const float rx = next_rand_unit(R);
	const float ry = next_rand_unit(R);
	const float rz = next_rand_unit(R);

	w = box_size->w;
	x = rx * (box_size->x * 2.0f) - box_size->x;
	y = ry * (box_size->y * 2.0f) - box_size->y;
	z = rz * (box_size->z * 2.0f) - box_size->z;
	return this;
}

UCORE_API Fmatrix Fidentity = []() {
	Fmatrix m{};
	m.identity();
	return m;
}();

UCORE_API Dmatrix Didentity = []() {
	Dmatrix m{};
	m.identity();
	return m;
}();

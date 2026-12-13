#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#include <limits>
#include <numbers>
#include <xmmintrin.h>
#include "debug.h"
#include "libvec3.h"
#include "libvec4.h"

namespace implement
{
	// Copies length bytes between potentially overlapping buffers dst0 and src0.
	char* p_memmove(char* dst0, char* src0, unsigned int length);
}

// 16-byte aligned 4D/3D SIMD vector wrapper using SSE intrinsics.
class alignas(16) _vector
{
public:
	union
	{
		__m128 m;
		struct { float x, y, z, w; };
	};

	_vector();
	_vector(float _x, float _y, float _z, float _w);
	_vector(const _vector* v);
	_vector(_vector* v);
	_vector(const _vec3<float>* v);

	_vector* operator=(const _vector* v);

	_vector* set(float _x, float _y, float _z, float _w);
	_vector* set(const _vector* v);
	_vector* set(_vector* v);
	_vector* set(const _vec3<float>* vec);
	_vector* set(const _vec4<float>* v);
	// Packs 3D vector v with scalar _w into XYZW components.
	_vector* set3fw(const _vec3<float>* v, double _w);
	_vector* set_w0();
	_vector* set_w1();
	_vector* set_zero();
	_vector* set_all(float s);
	_vector* set_angle_y(float y);
	// Sets direction vector from pitch (_x) and yaw (_y) angles in radians.
	_vector* set_angles_xy(float _x, float _y);

	_vector* vec3();
	_vector* vec4();

	_vector* add(const _vector* v);
	_vector* add(const _vector* a, const _vector* v);
	_vector* sub(const _vector* v);
	_vector* sub(const _vector* a, const _vector* v);
	_vector* mul(float s);
	_vector* mul(const _vector* v);
	_vector* mul(const _vector* a, float s);
	_vector* mul(const _vector* a, const _vector* v);
	_vector* div(float s);
	_vector* div(const _vector* v);

	// Computes this = this + d * s component-wise.
	_vector* mad(const _vector* d, float s);
	// Computes this = p + d * s component-wise.
	_vector* mad(const _vector* p, const _vector* d, float s);
	// Linearly interpolates between p1 and p2 by factor t.
	_vector* lerp(const _vector* p1, const _vector* p2, float t);

	_vector* abs();
	_vector* negate();
	_vector* negate3();
	_vector* negate3(const _vector* a);

	_vector* max(const _vector* v);
	_vector* max(const _vector* v1, const _vector* v2);
	// Copies v1 and sets x to max(v1->x, v2->x).
	_vector* max_1(const _vector* v1, const _vector* v2);
	_vector* min(const _vector* v);
	_vector* min(const _vector* v1, const _vector* v2);
	// Copies v1 and sets x to min(v1->x, v2->x).
	_vector* min_1(const _vector* v1, const _vector* v2);

	_vector* splat_x(const _vector* v);
	_vector* splat_y(const _vector* v);
	_vector* splat_z(const _vector* v);

	float dp2(const _vector* v, const _vector* d);
	float dp3(const _vector* v);
	float dp3(const _vector* v, const _vector* d);
	float dp4(const _vector* v, const _vector* d);

	float len2sq();
	float len2_xz();
	float len2sq_xz();
	float len3();
	float len3sq();
	float len4sq();

	float distance2sq(const _vector* v);
	float distance2_xz(const _vector* v);
	float distance2sq_xz(const _vector* v);
	float distance3(const _vector* v);
	float distance3sq(const _vector* v);

	_vector* cross3(const _vector* v0, const _vector* v1);
	_vector* reflect3(const _vector* dir, const _vector* norm);

	_vector* nrm3();
	_vector* nrm3(const _vector* v);
	// Normalizes XYZ in-place and returns the original 3D length.
	float nrm3m();
	// Normalizes v's XYZ into this and returns v's original 3D length.
	float nrm3m(const _vector* v);
	// Safe-normalizes XYZ (zeroes vector if length is zero) and returns original length.
	float nrm3ms();
	_vector* nrm4();

	bool equal(const _vector* vector);
	bool similar3(const _vector* v, float E);

	float get_angle_x();
	float get_angle_y();
	void get_angles_xy(float* _x, float* _y);

	// One Newton-Raphson refinement step for scalar reciprocal square root of a using initial guess f.
	__m128* _nr1_ss(__m128* result, const __m128* f, const __m128* a);
	// Adds X and Z lanes of a into result->x.
	__m128* _hadd2_xz(__m128* result, const __m128* a);

	// Builds orthonormal basis (up, right) from arbitrary dir without normalizing dir.
	void generate_orthonormal_basis(const _vector* dir, _vector* up, _vector* right);
	// Normalizes dir and builds orthonormal up and right basis vectors.
	void generate_orthonormal_basis_normalized(_vector* dir, _vector* up, _vector* right);
	// Orthonormalizes dir, right, and up in place without zero-length checks.
	void make_ortho_unsafe(_vector* dir, _vector* up, _vector* right);

	// Generates a uniformly distributed unit direction vector on the sphere using R.
	_vector* random_dir(urandom::simple* R);
	// Generates a random unit direction within cone_angle radians of cone_axis using R.
	_vector* random_dir(const _vector* cone_axis, float cone_angle, urandom::simple* R);
	// Generates a random point inside [-box_size, +box_size] using R.
	_vector* random_point_box(const _vector* box_size, urandom::simple* R);
};

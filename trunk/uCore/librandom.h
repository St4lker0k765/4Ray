#pragma once

#include <algorithm>
#include <cmath>

namespace urandom
{
	class simple
	{
	protected:
		volatile int holdrand = 0;

	public:
		explicit simple(int _seed = 0) : holdrand(_seed) {}

		inline float f()
		{
			const int rand = 214013L * holdrand + 2531011L;
			holdrand = rand;
			return static_cast<float>((rand >> 16) & 0x7FFF) / max_f();
		}

		inline u32 i()
		{
			const int rand = 214013L * holdrand + 2531011L;
			holdrand = rand;
			return static_cast<u32>((rand >> 16) & 0x7FFF);
		}

		inline static float max_f() { return 32767.0f; }
		inline void seed(int val) { holdrand = val; }
	};
	static_assert(sizeof(simple) == 4, "urandom::simple must be 4 bytes");

	class UCORE_API normal : public simple
	{
	public:
		normal(int seed = 0) : simple(seed) {}

		float f(float max)
		{
			return simple::f() * max;
		}

		float f(float min, float max)
		{
			return simple::f() * (max - min) + min;
		}

		// Generates a Box-Muller normal sample with rejection radius >= min_r2.
		float f_norm(float sigma, float min_r2)
		{
			double v1 = 0.0;
			double r2 = 0.0;
			do
			{
				const double u1 = simple::f() * 2.0 - 1.0;
				const double u2 = simple::f() * 2.0 - 1.0;
				v1 = u1;
				r2 = u1 * u1 + u2 * u2;
			} while (r2 <= static_cast<double>(min_r2) || r2 > 1.0);

			const double scale = std::sqrt(-2.0 * std::log(r2) / r2);
			return static_cast<float>(v1 * scale * static_cast<double>(sigma));
		}

		float f()
		{
			return std::clamp(f_norm(0.5f, 0.60644531f) + 0.5f, 0.0f, 1.0f);
		}

		float fs(float range)
		{
			return simple::f() * (2.0f * range) - range;
		}

		float fs(float range, float offs)
		{
			return offs + fs(range);
		}
	};
	static_assert(sizeof(normal) == 4, "urandom::normal must be 4 bytes");

	extern UCORE_API simple game;
	extern UCORE_API simple primary;
}

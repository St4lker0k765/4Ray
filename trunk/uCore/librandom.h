#pragma once

#include <algorithm>
#include <cmath>

namespace urandom
{
	class simple
	{
	protected:
		static volatile int holdrand;
	public:
		inline static float f()
		{
			const int rand = 214013L * holdrand + 2531011L;
			holdrand = rand;
			return static_cast<float>((rand >> 16) & 0x7FFF) / max_f();
		}

		inline static u64 i()
		{
			const int rand = 214013L * holdrand + 2531011L;
			holdrand = rand;
			return static_cast<u64>((rand >> 16) & 0x7FFF);
		}

		inline static float max_f() { return 32767.0f; }
		inline static void seed(volatile int val) { holdrand = val; }
		simple(volatile int _seed = 0) { holdrand = _seed; }
	};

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
		inline static float f_norm(const float sigma, float min_r2)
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

		inline static float f()
		{
			return std::clamp(f_norm(0.5f, 0.60644531f) + 0.5f, 0.0f, 1.0f);
		}

		inline static float fs(float range)
		{
			return simple::f() * (2.0f * range) - range;
		}

		inline static float fs(float range, float offs)
		{
			return offs + fs(range);
		}
	};

	extern UCORE_API simple game;
	extern UCORE_API simple primary;
}

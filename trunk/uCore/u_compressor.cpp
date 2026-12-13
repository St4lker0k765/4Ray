#include "stdafx.h"

#include <cmath>

namespace
{
	bool crc32_initialized = false;
	u32 crc32_table[256]{};
}

u64 compression::crc32_init()
{
	R_ASSERT(!crc32_initialized);

	u32 last_entry = 0;
	for (u32 i = 0; i < 256u; ++i)
	{
		u32 crc = i;
		for (int bit = 0; bit < 8; ++bit)
			crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
		crc32_table[i] = crc;
		last_entry = crc;
	}

	crc32_initialized = true;
	return last_entry;
}

u64 compression::crc32(u8* P, u32 len, u32 init)
{
	if (!crc32_initialized)
		compression::crc32_init();

	for (; len; --len)
		init = (init >> 8) ^ crc32_table[*P++ ^ static_cast<u8>(init)];

	return ~init;
}

u64 compression::crc32_inc(u8* P, u32 len, u32 init)
{
	if (!crc32_initialized)
		compression::crc32_init();

	for (; len; --len)
		init = (init >> 8) ^ crc32_table[*P++ ^ static_cast<u8>(init)];

	return init;
}

// upper 3 bits
#define pvSIGN_MASK		0xe000
#define pvXSIGN_MASK	0x8000
#define pvYSIGN_MASK	0x4000
#define pvZSIGN_MASK	0x2000

// middle 6 bits - xbits
#define pvTOP_MASK		0x1f80

// lower 7 bits - ybits
#define pvBOTTOM_MASK	0x007f

// static lookup table for unit vector3 decompression
float pvUVAdjustment[0x2000];
bool statics_initalized = false;

void pvInitializeStatics(void)
{
	for (int idx = 0; idx < 0x2000; idx++)
	{
		long xbits = idx >> 7;
		long ybits = idx & pvBOTTOM_MASK;

		// map the numbers back to the triangle (0,0)-(0,127)-(127,0)
		if ((xbits + ybits) >= 127)
		{
			xbits = 127 - xbits;
			ybits = 127 - ybits;
		}

		// convert to 3D vectors
		const float x = static_cast<float>(xbits);
		const float y = static_cast<float>(ybits);
		const float z = static_cast<float>(126 - xbits - ybits);

		// calculate the amount of normalization required
		pvUVAdjustment[idx] = 1.0f / std::sqrt(y * y + z * z + x * x);
	}
	statics_initalized = true;
}

u16 compression::compress::normal(const Fvector3 vec)
{
	if (!statics_initalized)
		pvInitializeStatics();

	Fvector3 tmp = vec;
	u16 mVec = 0;

	if (negative(tmp.x)) { mVec |= pvXSIGN_MASK; set_positive(tmp.x); }
	if (negative(tmp.y)) { mVec |= pvYSIGN_MASK; set_positive(tmp.y); }
	if (negative(tmp.z)) { mVec |= pvZSIGN_MASK; set_positive(tmp.z); }

	const float w = 126.0f / (tmp.x + tmp.y + tmp.z);
	int xbits = iFloor(tmp.x * w);
	int ybits = iFloor(tmp.y * w);

	// Transform triangle into a rectangle for sampling
	if (xbits >= 64)
	{
		xbits = 127 - xbits;
		ybits = 127 - ybits;
	}

	mVec |= static_cast<u16>(xbits << 7);
	mVec |= static_cast<u16>(ybits);
	return mVec;
}

Fvector3 compression::decompress::normal(Fvector3, u16 N)
{
	if (!statics_initalized)
		pvInitializeStatics();

	int xbits = (N & pvTOP_MASK) >> 7;
	int ybits = (N & pvBOTTOM_MASK);

	if ((xbits + ybits) >= 127)
	{
		xbits = 127 - xbits;
		ybits = 127 - ybits;
	}

	const float uvadj = pvUVAdjustment[N & ~pvSIGN_MASK];

	Fvector3 vec;
	vec.x = uvadj * static_cast<float>(xbits);
	vec.y = uvadj * static_cast<float>(ybits);
	vec.z = uvadj * static_cast<float>(126 - xbits - ybits);

	if (N & pvXSIGN_MASK) set_negative(vec.x);
	if (N & pvYSIGN_MASK) set_negative(vec.y);
	if (N & pvZSIGN_MASK) set_negative(vec.z);
	return vec;
}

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

u32 compression::crc32(const void* P, u32 len, u32 init)
{
	if (!crc32_initialized)
		compression::crc32_init();

	const u8* bytes = static_cast<const u8*>(P);
	for (; len; --len)
		init = (init >> 8) ^ crc32_table[*bytes++ ^ static_cast<u8>(init)];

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

u16 compression::compress::normal(const Fvector3& vec)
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

Fvector3 compression::decompress::normal(u16 N)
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

u16 compression::compress::float2half(float value)
{
	u32 bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	const u32 abs_bits = bits & 0x7FFFFFFFu;
	const u32 sign = (bits >> 16) & 0x8000u;
	if (abs_bits > 0x47FFEFFFu)
		return static_cast<u16>(sign | 0x7FFFu);
	u32 mant;
	if (abs_bits >= 0x38800000u)
		mant = abs_bits - 939524096u;
	else
		mant = ((bits & 0x7FFFFFu) | 0x800000u) >> (113u - (abs_bits >> 23));
	return static_cast<u16>(sign | (((mant + ((mant >> 13) & 1u) + 4095u) >> 13) & 0x7FFFu));
}

float compression::decompress::half2float(u16 value)
{
	int mant = value & 0x3FF;
	int exp;
	if ((value & 0x7C00) != 0)
	{
		exp = (value >> 10) & 0x1F;
	}
	else if (mant != 0)
	{
		exp = 1;
		do
		{
			mant <<= 1;
			--exp;
		} while ((mant & 0x400) == 0);
		mant &= 0x3FF;
	}
	else
	{
		exp = -112;
	}
	const u32 bits = (static_cast<u32>(mant) << 13) | (static_cast<u32>(exp + 112) << 23) | ((static_cast<u32>(value) << 16) & 0x80000000u);
	float out = 0.0f;
	std::memcpy(&out, &bits, sizeof(out));
	return out;
}

int compression::compress::lz4_max_dst_packet_size(int src_size)
{
	return src_size + (src_size / 255) + 16 + 8;
}

int compression::compress::lz4(const void* /*src*/, void* /*dst*/, int /*src_size*/, int /*hc*/)
{
	R_ASSERT2(false, "compression::compress::lz4 not implemented");
	return 0;
}

int compression::decompress::lz4(const void* /*src*/, void* /*dst*/, int /*dst_size*/)
{
	R_ASSERT2(false, "compression::decompress::lz4 not implemented");
	return 0;
}

int compression::decompress::lz4_stream(const void* /*src*/, void* /*dst*/, int /*src_size*/, int /*dst_size*/)
{
	R_ASSERT2(false, "compression::decompress::lz4_stream not implemented");
	return 0;
}

compression::compress::lz4_stream_compressor::lz4_stream_compressor(int hc) : _data(nullptr), _hc(hc) {}
compression::compress::lz4_stream_compressor::~lz4_stream_compressor() { if (_data) memory().main_realloc(_data, 0, 0, "lz4_stream", false); _data = nullptr; }
void compression::compress::lz4_stream_compressor::create(const void* /*src*/) {}
int compression::compress::lz4_stream_compressor::compress(const void* /*src*/, void* /*dst*/, int /*src_size*/) { return 0; }
const char* compression::compress::lz4_stream_compressor::slide() { return nullptr; }

u32 compression::compress::qlz_maxsize(u32 src_size) { return src_size + 400; }

compression::compress::qlz_context::qlz_context() { _scratch = static_cast<char*>(memory().main_realloc(nullptr, 65536, 0, "qlz_compress", false)); }
compression::compress::qlz_context::~qlz_context() { if (_scratch) memory().main_realloc(_scratch, 0, 0, "qlz_compress", false); _scratch = nullptr; }
void compression::compress::qlz_context::begin() { if (_scratch) std::memset(_scratch, 0, 65536); }

compression::decompress::qlz_context::qlz_context() { _scratch = static_cast<char*>(memory().main_realloc(nullptr, 65536, 0, "qlz_decompress", false)); }
compression::decompress::qlz_context::~qlz_context() { if (_scratch) memory().main_realloc(_scratch, 0, 0, "qlz_decompress", false); _scratch = nullptr; }
void compression::decompress::qlz_context::begin() { if (_scratch) std::memset(_scratch, 0, 65536); }

u32 compression::compress::qlz(qlz_context& /*ctx*/, void* /*dst*/, u32 /*dst_size*/, const void* /*src*/, u32 /*src_size*/)
{
	R_ASSERT2(false, "compression::compress::qlz not implemented");
	return 0;
}

u32 compression::decompress::qlz(qlz_context& /*ctx*/, void* /*dst*/, const void* /*src*/, u32 /*src_size*/)
{
	R_ASSERT2(false, "compression::decompress::qlz not implemented");
	return 0;
}

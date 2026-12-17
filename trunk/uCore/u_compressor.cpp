#include "stdafx.h"

#include <cmath>
#include <cstring>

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

namespace
{
	u32 lz4_hash4(const u8* p)
	{
		u32 val = 0;
		std::memcpy(&val, p, sizeof(val));
		return (val * 2654435761u) >> 20;
	}

	void lz4_write_len(u8*& op, size_t len)
	{
		while (len >= 255u)
		{
			*op++ = 255u;
			len -= 255u;
		}
		*op++ = static_cast<u8>(len);
	}

	int lz4_compress_block(const u8* src, u8* dst, int src_size)
	{
		if (src_size <= 0)
			return 0;

		const u8* const src_end = src + src_size;
		const u8* anchor = src;
		u8* op = dst;

		if (src_size >= 13)
		{
			u32 hash_table[4096]{};
			const u8* const mflimit = src_end - 12;
			const u8* const matchlimit = src_end - 5;

			const u8* ip = src;
			hash_table[lz4_hash4(ip)] = 0;
			++ip;

			while (ip <= mflimit)
			{
				const u32 h = lz4_hash4(ip);
				const u8* ref = src + hash_table[h];
				hash_table[h] = static_cast<u32>(ip - src);

				const size_t back = static_cast<size_t>(ip - ref);
				if (back == 0 || back > 65535u || std::memcmp(ref, ip, 4) != 0)
				{
					++ip;
					continue;
				}

				const size_t lit_len = static_cast<size_t>(ip - anchor);
				u8* token = op++;
				if (lit_len >= 15u)
				{
					*token = 0xF0u;
					lz4_write_len(op, lit_len - 15u);
				}
				else
				{
					*token = static_cast<u8>(lit_len << 4);
				}
				if (lit_len)
				{
					std::memcpy(op, anchor, lit_len);
					op += lit_len;
				}

				for (;;)
				{
					size_t match_len = 4;
					while (ip + match_len < matchlimit && ip[match_len] == ref[match_len])
						++match_len;

					const u16 offset = static_cast<u16>(ip - ref);
					*op++ = static_cast<u8>(offset & 0xFFu);
					*op++ = static_cast<u8>(offset >> 8);

					const size_t extra = match_len - 4u;
					if (extra >= 15u)
					{
						*token |= 0x0Fu;
						lz4_write_len(op, extra - 15u);
					}
					else
					{
						*token |= static_cast<u8>(extra);
					}

					ip += match_len;
					anchor = ip;
					if (ip > mflimit)
						goto emit_last_literals;

					hash_table[lz4_hash4(ip - 2)] = static_cast<u32>((ip - 2) - src);
					const u32 nh = lz4_hash4(ip);
					ref = src + hash_table[nh];
					hash_table[nh] = static_cast<u32>(ip - src);

					const size_t next_back = static_cast<size_t>(ip - ref);
					if (next_back == 0 || next_back > 65535u || std::memcmp(ref, ip, 4) != 0)
						break;

					token = op++;
					*token = 0;
				}

				++ip;
			}
		}

	emit_last_literals:
		const size_t last_run = static_cast<size_t>(src_end - anchor);
		if (last_run >= 15u)
		{
			*op++ = 0xF0u;
			lz4_write_len(op, last_run - 15u);
		}
		else
		{
			*op++ = static_cast<u8>(last_run << 4);
		}
		if (last_run)
		{
			std::memcpy(op, anchor, last_run);
			op += last_run;
		}
		return static_cast<int>(op - dst);
	}

	int lz4_decompress_block(const u8* src, u8* dst, int dst_size)
	{
		if (dst_size <= 0)
			return 0;

		const u8* ip = src;
		u8* op = dst;
		u8* const dst_end = dst + dst_size;

		for (;;)
		{
			const u8 token = *ip++;
			u32 lit_len = token >> 4;
			if (lit_len == 15u)
			{
				u8 s = 0;
				do
				{
					s = *ip++;
					lit_len += s;
				} while (s == 255u);
			}

			if (lit_len)
			{
				if (lit_len > static_cast<u32>(dst_end - op))
					return -1;
				std::memcpy(op, ip, lit_len);
				ip += lit_len;
				op += lit_len;
			}

			if (op >= dst_end)
				break;

			const u16 offset = static_cast<u16>(ip[0]) | (static_cast<u16>(ip[1]) << 8);
			ip += 2;
			if (offset == 0)
				return -1;

			const u8* match = op - offset;
			u32 match_len = (token & 0x0Fu) + 4u;
			if ((token & 0x0Fu) == 15u)
			{
				u8 s = 0;
				do
				{
					s = *ip++;
					match_len += s;
				} while (s == 255u);
			}

			if (match_len > static_cast<u32>(dst_end - op))
				return -1;

			for (u32 k = 0; k < match_len; ++k)
				op[k] = match[k];
			op += match_len;
		}

		return static_cast<int>(ip - src);
	}
}

int compression::compress::lz4(const void* src, void* dst, int src_size, int /*hc*/)
{
	R_ASSERT(src && dst && src_size > 0);
	const int res = lz4_compress_block(static_cast<const u8*>(src), static_cast<u8*>(dst) + 8, src_size);
	R_ASSERT(res > 0);
	auto* hdr = static_cast<u32*>(dst);
	hdr[0] = static_cast<u32>(res + 8);
	hdr[1] = static_cast<u32>(src_size);
	return res + 8;
}

int compression::decompress::lz4(const void* src, void* dst, int dst_size)
{
	R_ASSERT(src && dst);
	const auto* hdr = static_cast<const u32*>(src);
	R_ASSERT(dst_size == static_cast<int>(hdr[1]));
	const int consumed = lz4_decompress_block(static_cast<const u8*>(src) + 8, static_cast<u8*>(dst), dst_size);
	if (consumed < 0 || consumed + 8 != static_cast<int>(hdr[0]))
		return 0;
	return consumed + 8;
}

int compression::decompress::lz4_stream(const void* src, void* dst, int src_size, int dst_size)
{
	const u8* sp = static_cast<const u8*>(src);
	u8* dp = static_cast<u8*>(dst);
	int src_left = src_size;
	int dst_left = dst_size;

	while (src_left > 0)
	{
		const auto* hdr = reinterpret_cast<const u32*>(sp);
		const int pkt_dst = static_cast<int>(hdr[1]);
		const int consumed = lz4_decompress_block(sp + 8, dp, pkt_dst);
		const int pkt_src = (consumed >= 0 && consumed + 8 == static_cast<int>(hdr[0])) ? (consumed + 8) : 0;
		if (pkt_src == 0)
			break;
		dp += pkt_dst;
		dst_left -= pkt_dst;
		sp += pkt_src;
		src_left -= pkt_src;
	}

	R_ASSERT(src_left == 0 && dst_left == 0);
	return src_size - src_left;
}

compression::compress::lz4_stream_compressor::lz4_stream_compressor(int hc) : _data(nullptr), _hc(hc) {}
compression::compress::lz4_stream_compressor::~lz4_stream_compressor() { if (_data) memory().main_realloc(_data, 0, 0, "lz4_stream", false); _data = nullptr; }
void compression::compress::lz4_stream_compressor::create(const void* /*src*/) {}
int compression::compress::lz4_stream_compressor::compress(const void* src, void* dst, int src_size) { return compression::compress::lz4(src, dst, src_size, _hc); }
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

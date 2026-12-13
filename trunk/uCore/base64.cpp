#include "stdafx.h"

UCORE_API u32 base64_ascii_len(u32 len)
{
	const u32 bytes = (8 * len + 5) / 6;
	const u32 pad = (bytes & 3) ? (4 - (bytes & 3)) : 0;
	return bytes + pad + 1;
}

UCORE_API const char* base64_encode(const char* buf, u32 len, char* out, u32 out_len)
{
	static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	R_ASSERT(buf);
	R_ASSERT(len);
	R_ASSERT(out);

	const u32 bytes = (8 * len + 5) / 6;
	const u32 pad_bytes = (bytes & 3) ? (4 - (bytes & 3)) : 0;
	const u32 total = bytes + pad_bytes;

	R_ASSERT2(out_len == total + 1, "call base64_len");
	R_ASSERT(0 == ((out_len - 1) % 4));

	u32 out_idx = 0;
	u32 bit_offset = 0;
	for (; out_idx < bytes; ++out_idx, bit_offset += 6)
	{
		const u32 byte_idx = bit_offset >> 3;
		const u32 bit_in_byte = bit_offset & 7;
		const u32 cur = static_cast<u8>(buf[byte_idx]);

		u32 index = 0;
		if (bit_in_byte >= 3)
		{
			index = (cur << (bit_in_byte - 2)) & 0x3F;
			if (byte_idx + 1 < len)
				index |= static_cast<u8>(buf[byte_idx + 1]) >> (10 - bit_in_byte);
		}
		else
		{
			index = (cur >> (2 - bit_in_byte)) & 0x3F;
		}
		out[out_idx] = kAlphabet[index];
	}

	while (out_idx < total)
		out[out_idx++] = '=';

	out[out_idx] = '\0';
	return out;
}

namespace
{
	u8 decode_b64_char(char c)
	{
		if (c >= 'A' && c <= 'Z')
			return static_cast<u8>(c - 'A');
		if (c >= 'a' && c <= 'z')
			return static_cast<u8>(c - 'a' + 26);
		if (c >= '0' && c <= '9')
			return static_cast<u8>(c - '0' + 52);
		return (c == '+') ? 62 : 63;
	}
}

UCORE_API int base64_decode(const char* buf, u32 len, char* out, u32& out_len)
{
	R_ASSERT(buf);
	R_ASSERT(len);
	if ((len & 3) != 0)
	{
		R_ASSERT(0 == (len % 4));
		return 0;
	}

	char* dst = out;
	char* const dst_end = out + out_len;

	for (u32 i = 0; i < len; i += 4)
	{
		const u8 v0 = decode_b64_char(buf[i]);
		const u8 v1 = decode_b64_char(buf[i + 1]);
		const char c2 = buf[i + 2];
		const char c3 = buf[i + 3];
		const u8 v2 = decode_b64_char(c2);
		const u8 v3 = decode_b64_char(c3);

		if (dst >= dst_end)
			return 0;
		*dst++ = static_cast<char>((v0 << 2) | (v1 >> 4));

		if (c2 != '=')
		{
			if (dst >= dst_end)
				return 0;
			*dst++ = static_cast<char>((v1 << 4) | (v2 >> 2));
		}

		if (c3 != '=')
		{
			if (dst >= dst_end)
				return 0;
			*dst++ = static_cast<char>((v2 << 6) | v3);
		}
	}

	out_len = static_cast<u32>(dst - out);
	return 1;
}

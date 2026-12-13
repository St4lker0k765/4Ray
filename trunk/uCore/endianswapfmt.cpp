#include "stdafx.h"
#include <intrin.h>

void* EndianSwitchWords(volatile u16* pData, int count)
{
	for (int i = 0; i < count; ++i)
		pData[i] = _byteswap_ushort(pData[i]);
	return const_cast<u16*>(pData + count);
}

void* EndianSwitchDWords(volatile u32* pData, int count)
{
	for (int i = 0; i < count; ++i)
		pData[i] = _byteswap_ulong(pData[i]);
	return const_cast<u32*>(pData + count);
}

void* EndianSwitchQWords(u64* pData, int count)
{
	for (int i = 0; i < count; ++i)
		pData[i] = _byteswap_uint64(pData[i]);
	return pData + count;
}

// Byte-swaps a structured buffer according to a format string ('c', 's', 'i', 'f', 'd', 'q', and '(...)').
void* EndianSwitchWorker(void* pData, void* pEnd, const char* format, int blockRepeatCount, const char** updatedFormat)
{
	char* data = static_cast<char*>(pData);
	char* end = static_cast<char*>(pEnd);
	const char* fmt = format;

	if (blockRepeatCount > 0)
	{
		for (;;)
		{
			while (*fmt && *fmt != ')')
			{
				int count = 1;
				if (static_cast<u8>(*fmt - '0') <= 9u)
				{
					count = 0;
					do
					{
						const int next = count * 10 + (*fmt - '0');
						R_ASSERT(next >= count);
						count = next;
						++fmt;
					} while (static_cast<u8>(*fmt - '0') <= 9u);
				}

				const char code = *fmt++;
				switch (code)
				{
				case '(':
				{
					const char* sub_fmt = fmt;
					data = static_cast<char*>(EndianSwitchWorker(data, end, sub_fmt, count, &sub_fmt));
					fmt = sub_fmt;
					break;
				}
				case 'c':
					data += count;
					break;
				case 's':
					for (int i = 0; i < count; ++i)
					{
						u16* p = reinterpret_cast<u16*>(data + i * 2);
						*p = _byteswap_ushort(*p);
					}
					data += count * 2;
					break;
				case 'i':
				case 'f':
					for (int i = 0; i < count; ++i)
					{
						u32* p = reinterpret_cast<u32*>(data + i * 4);
						*p = _byteswap_ulong(*p);
					}
					data += count * 4;
					break;
				case 'd':
				case 'q':
					for (int i = 0; i < count; ++i)
					{
						u64* p = reinterpret_cast<u64*>(data + i * 8);
						*p = _byteswap_uint64(*p);
					}
					data += count * 8;
					break;
				default:
					R_ASSERT(0);
					break;
				}

				if (data > end)
					debug::fatal("Byte swapping error - format string doesn't match data length.\n");
			}

			--blockRepeatCount;
			if (*fmt)
			{
				R_ASSERT(*fmt == ')');
				++fmt;
				if (!blockRepeatCount)
					break;
			}
			if (blockRepeatCount <= 0)
			{
				R_ASSERT(data == end);
				break;
			}
			fmt = format;
		}
	}
	else
	{
		R_ASSERT(data == end);
	}

	if (updatedFormat)
		*updatedFormat = fmt;
	return data;
}

UCORE_API void endian_swap_worker(void* begin, void* end, const char* format, int repeat_count, const char** updated_fmt)
{
	EndianSwitchWorker(begin, end, format, repeat_count, updated_fmt);
}

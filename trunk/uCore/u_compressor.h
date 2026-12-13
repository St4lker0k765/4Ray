#pragma once

namespace compression
{
	UCORE_API u32 crc32(const void* P, u32 len, u32 init);
	u64 crc32_inc(u8* P, u32 len, u32 init);
	u64 crc32_init();

	namespace compress
	{
		UCORE_API u16 normal(const Fvector3& vec);
		UCORE_API u16 float2half(float value);
		UCORE_API int lz4(const void* src, void* dst, int src_size, int hc);
		UCORE_API int lz4_max_dst_packet_size(int src_size);
		UCORE_API u32 qlz_maxsize(u32 src_size);

		class UCORE_API qlz_context
		{
		public:
			char* _scratch = nullptr;
			qlz_context();
			~qlz_context();
			void begin();
		};

		UCORE_API u32 qlz(qlz_context& ctx, void* dst, u32 dst_size, const void* src, u32 src_size);

		class UCORE_API lz4_stream_compressor
		{
		public:
			void* _data = nullptr;
			int _hc = 0;

			lz4_stream_compressor(int hc = 0);
			~lz4_stream_compressor();
			void create(const void* src);
			int compress(const void* src, void* dst, int src_size);
			const char* slide();
		};
	}

	namespace decompress
	{
		UCORE_API Fvector3 normal(u16 N);
		UCORE_API float half2float(u16 value);
		UCORE_API int lz4(const void* src, void* dst, int dst_size);
		UCORE_API int lz4_stream(const void* src, void* dst, int src_size, int dst_size);

		class UCORE_API qlz_context
		{
		public:
			char* _scratch = nullptr;
			qlz_context();
			~qlz_context();
			void begin();
		};

		UCORE_API u32 qlz(qlz_context& ctx, void* dst, const void* src, u32 src_size);
	}
}

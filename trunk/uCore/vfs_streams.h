#pragma once

#include <fcntl.h>
#include <sys/stat.h>

namespace vfs
{
	UCORE_API void path_build_os(const char* path);

	class ireader;
	class autofree_reader;

	// Abstract chunked stream writer exported across engine modules.
	class UCORE_API iwriter : public gtl::intrusive_base
	{
	protected:
		u_stack<u32, u_hvector<u32, 1, allocator_t, u16>> chunk_pos{};
		str_shared f_name = "";
	public:
		virtual ~iwriter() = default;
		void chunk_close();
		void chunk_open(u32 type);
		// Returns payload size of the currently open chunk, or 0 if none is open.
		u32 chunk_size();
		void chunk_write(u32 type, void* data, u32 size);
		inline str_shared file_name() { return f_name; }
		virtual bool valid() = 0;
		virtual void seek(u32 pos) = 0;
		virtual u32 tell() = 0;
		virtual void w(const void* ptr, u32 count) = 0;
		virtual void space(u32) {}
		inline void w1(const void* ptr) { w(ptr, 1); }
		inline void w12(const void* ptr) { w(ptr, 12); }
		// Writes three 32-bit signed integers sequentially.
		inline void w12_4(s32 v0, s32 v1, s32 v2)
		{
			w(&v0, sizeof(v0));
			w(&v1, sizeof(v1));
			w(&v2, sizeof(v2));
		}
		inline void w16(const void* ptr) { w(ptr, 16); }
		// Writes four 32-bit signed integers sequentially.
		inline void w12_4(s32 v0, s32 v1, s32 v2, s32 v3)
		{
			w(&v0, sizeof(v0));
			w(&v1, sizeof(v1));
			w(&v2, sizeof(v2));
			w(&v3, sizeof(v3));
		}
		inline void w2(const void* ptr) { w(ptr, 2); }
		inline void w4(const void* ptr) { w(ptr, 4); }
		inline void w4_4(s32 v) { w(&v, sizeof(v)); }
		inline void w8(const void* ptr) { w(ptr, 8); }
		// Writes two 32-bit signed integers sequentially.
		inline void w8_4(s32 v0, s32 v1)
		{
			w(&v0, sizeof(v0));
			w(&v1, sizeof(v1));
		}
		// Formats and writes up to 1023 characters to the stream.
		inline void w_printf(const char* format, ...)
		{
			string1024 buf;
			va_list va;
			va_start(va, format);
			int len = vsnprintf(buf, sizeof(buf), format, va);
			va_end(va);
			if (len > 0)
			{
				const size_t clamped = (static_cast<size_t>(len) < sizeof(buf)) ? static_cast<size_t>(len) : (sizeof(buf) - 1);
				w(buf, static_cast<u32>(clamped));
			}
		}

		inline void w_angle16(float a) { w_fp32_q16(angle_normalize(a), 0, PI_MUL_2); }
		inline void w_angle8(float a) { w_fp32_q8(angle_normalize(a), 0, PI_MUL_2); }
		// Closes an 8-bit size-prefixed chunk started at the given stream position.
		void w_chunk_close8(u32 position);
		// Opens an 8-bit size-prefixed chunk and stores its header offset in position.
		void w_chunk_open8(u32* position);
		inline void w_dir(Fvector3 D) { w_u16(compression::compress::normal(D)); }
		inline void w_fp32(float v) { w(&v, sizeof(v)); }
		// Quantizes a float in [min, max] to 16 bits and writes it.
		inline void w_fp32_q16(float a, float min, float max)
		{
			VERIFY2(a >= min && a <= max, make_string("incorrect values for quantize [%f] <= [%f] <= [%f]", min, a, max));
			float q = (a - min) / (max - min);
			w_u16(u16(iFloor(q * 65535.f + .5f)));
		}
		// Quantizes a float in [min, max] to 8 bits and writes it.
		inline void w_fp32_q8(float a, float min, float max)
		{
			VERIFY2(a >= min && a <= max, make_string("incorrect values for quantize [%f] <= [%f] <= [%f]", min, a, max));
			float q = (a - min) / (max - min);
			w_u8(u8(iFloor(q * 255.f + .5f)));
		}
		inline void w_matrix(Fmatrix M) { w(&M, sizeof(M)); }
		inline void w_matrix_43T(Fmatrix43 M) { w(&M, sizeof(M)); }
		// Random-access write of count bytes at pos, then restores the previous cursor.
		void w_racc(u32 pos, const void* p, u32 count);

		inline void w_s16(s16 v) { w(&v, sizeof(v)); }
		inline void w_s32(s32 v) { w(&v, sizeof(v)); }
		inline void w_s64(s64 v) { w(&v, sizeof(v)); }
		inline void w_s8(s8 v) { w(&v, sizeof(v)); }
		void w16_4(int a, int b, int c, int d)
		{
			const s32 buf[4] = { a, b, c, d };
			w(buf, sizeof(buf));
		}

		inline void w_string(const char* p)
		{
			const char* s = p ? p : "";
			w(s, static_cast<u32>(strlen(s)));
			w_u8(13);
			w_u8(10);
		}
		void w_stringz(const char* p)
		{
			const char* s = p ? p : "";
			w(s, static_cast<u32>(strlen(s) + 1));
		}
		void w_stringz(str_shared& p)
		{
			const char* s = *p ? *p : "";
			w(s, static_cast<u32>(strlen(s) + 1));
		}
		void w_stringz(u_string<32>& p) { w(p.c_str() ? p.c_str() : "", static_cast<u32>(p.size())); w_u8(0); }

		inline void w_u16(u16 v) { w(&v, sizeof(v)); }
		inline void w_u32(u32 v) { w(&v, sizeof(v)); }
		inline void w_u64(u64 v) { w(&v, sizeof(v)); }
		inline void w_u8(u8 v) { w(&v, sizeof(v)); }

		inline void w_vec2f(Fvector2 v)
		{
			w_fp32(v.x);
			w_fp32(v.y);
		}
		inline void w_vec2i(Ivector2 v)
		{
			w_s32(v.x);
			w_s32(v.y);
		}

		inline void w_vec3f(Fvector3 v)
		{
			w_fp32(v.x);
			w_fp32(v.y);
			w_fp32(v.z);
		}
		inline void w_vec3i(Ivector3 v)
		{
			w_s32(v.x);
			w_s32(v.y);
			w_s32(v.z);
		}

		inline void w_vec4f(Fvector4 v)
		{
			w_fp32(v.x);
			w_fp32(v.y);
			w_fp32(v.z);
			w_fp32(v.w);
		}
		inline void w_vec4i(Ivector4 v)
		{
			w_s32(v.x);
			w_s32(v.y);
			w_s32(v.z);
			w_s32(v.w);
		}
	};
	static_assert(sizeof(iwriter) == 72, "vfs::iwriter size mismatch");

	// Base non-owning memory stream reader with chunk navigation helpers.
	struct UCORE_API reader_base
	{
	protected:
		const u8* __data;
		u32 __pos;
		u32 __size;
		u32 __iterpos;
	public:
		reader_base();
		// Initializes stream over [data, data + size) starting at pos 0 with iterator boundary iterpos.
		reader_base(const u8* data, u32 size, u32 iterpos);

		void advance(int cnt);
		// Advances past a line/CR/LF-terminated string and returns its character length.
		u64 advance_term_string();
		// Rewinds and locates a chunk by ID; returns payload size (0 if not found) and positions at payload.
		u32 chunk_find(u32 ID);
		gtl::intrusive_ptr<ireader> chunk_open(u32 ID);
		gtl::intrusive_ptr<ireader> chunk_open_at_current_position(u32 ID);
		u32 chunk_open_at_current_position(u32 ID, reader_base& result);
		gtl::intrusive_ptr<ireader> chunk_open_iterator(u32& ID, gtl::intrusive_ptr<ireader> prev);
		int chunk_read(u32 ID, void* dest, u32 dest_size);
		u32 chunk_skip_at_current_position(u32 ID);
		int chunk_test(u32 ID);
		int chunk_try_open_at_current_position(u32 ID, u32& size);
		int chunk_try_open_at_current_position(u32 ID, reader_base& result);
		const void* current_pointer() const;
		const void* data() const;
		// Returns remaining unread bytes in the stream.
		int elapsed() const;
		int eof() const;
		void init(const reader_base& from);
		void init(const reader_base* from);
		// Rebinds stream to [data, data + size) with explicit iterator end and read cursor.
		void init(const u8* data, u32 size, u32 iterpos, u32 pos);
		int length() const;
		// Reads c raw bytes into p and advances the cursor.
		void r(void* p, int c);
		float r_angle16();
		float r_angle8();
		void r_dir(Fvector3& A) { r_dir(&A); }
		void r_dir(Fvector3* A);
		float r_fp32();
		// Reads a 16-bit quantized float mapped to [min, max].
		float r_fp32_q16(float min, float max);
		// Reads an 8-bit quantized float mapped to [min, max].
		float r_fp32_q8(float min, float max);
		void r_matrix(Fmatrix& M);
		void r_matrix_43T(Fmatrix43& M);
		s16 r_s16();
		s32 r_s32();
		s64 r_s64();
		s8 r_s8();
		// Reads a line-terminated string into a fixed-size buffer of tgt_sz bytes.
		void r_string(char* dest, u32 tgt_sz);
		void r_string(u_string<32>& dest);
		// Reads a null-terminated string into a fixed-size buffer of tgt_sz bytes.
		void r_stringz(char* dest, u32 tgt_sz);
		// Reads a null-terminated string into shared string storage using str_type.
		void r_stringz(str_shared& dest, str_shared::str_type type);
		void r_stringz(u_string<32>& dest);
		u16 r_u16();
		u32 r_u32();
		u64 r_u64();
		u8 r_u8();
		void r_vec2f(Fvector2& v) { r_vec2f(&v); }
		void r_vec2f(Fvector2* v);
		void r_vec2i(Ivector2* v);
		void r_vec3f(Fvector3& v) { r_vec3f(&v); }
		void r_vec3f(Fvector3* v);
		void r_vec3i(Ivector3& v) { r_vec3i(&v); }
		void r_vec3i(Ivector3* v);
		void r_vec4f(Fvector4& v) { r_vec4f(&v); }
		void r_vec4f(Fvector4* v);
		void r_vec4i(Ivector4& v) { r_vec4i(&v); }
		void r_vec4i(Ivector4* v);
		void rewind();
		void seek(int ptr);
		void skip_stringz();
		int tell() const;
	};

	// Chunk-aware memory stream reader exported across engine modules.
	class UCORE_API ireader : public gtl::intrusive_base, public reader_base
	{
	public:
		ireader();
		// Constructs a sub-reader over [data, data + size) with iterator cursor iterpos.
		ireader(const void* data, int size, int iterpos);
		ireader(const ireader& other);
		ireader(const ireader* other);
		virtual ~ireader();
		virtual autofree_reader* dcast_autofree_reader() { return nullptr; }

		// Searches from stream start for chunk ID and opens it into result (or allocates if null).
		ireader* chunk_open(ireader* result, u32 ID);
		// Opens chunk at cursor (asserting ID matches if non-zero) into result (or allocates if null) and advances past it.
		ireader* chunk_open_at_current_position(ireader* result, u32 ID);
		// Opens chunk at cursor (asserting ID matches if non-zero) into result and returns chunk size.
		u32 chunk_open_at_current_position(u32 ID, ireader* result);
		// Iterates sequential chunks starting from prev->__iterpos (or start if prev is null), writing chunk ID.
		ireader* chunk_open_iterator(ireader* result, u32* ID, ireader* prev);
		// Checks current position for chunk ID first, falling back to full scan; populates result on success.
		bool chunk_open_try_current(u32 ID, ireader* result);
		// Finds chunk ID and copies up to dest_size bytes into dest; returns false if missing or oversized.
		bool chunk_read(u32 ID, void* dest, u32 dest_size);
		// Validates chunk ID at cursor (if non-zero), skips its payload, and returns its size.
		u64 chunk_skip_at_current_position(u32 ID);
		// Tests if chunk ID exists in the stream and returns its payload size (0 if absent).
		u64 chunk_test(u32 ID);
		// Attempts to open chunk ID at cursor without asserting on mismatch; populates result on match.
		ireader* chunk_try_open_at_current_position(ireader* result, u32 ID);
		// Checks if chunk ID is at cursor; writes its payload size to *size on match without advancing past payload.
		bool chunk_try_open_at_current_position(u32 ID, u32* size);
		// Attempts to open chunk ID at cursor into result; restores cursor if header mismatches or overflows.
		bool chunk_try_open_at_current_position(u32 ID, ireader* result);
	};

	class UCORE_API autofree_reader : public ireader
	{
	public:
		autofree_reader(void* data, int size, int iterpos);
		virtual ~autofree_reader();
		autofree_reader* dcast_autofree_reader() override { return this; }
		void release(const u8*& data, int& size);
	};

	// Dynamic growable memory buffer backing memory-based writers.
	class UCORE_API istorage : public iwriter
	{
	protected:
		u8** __data = nullptr;
		u8* __pointer = nullptr;
		int __mem_size = 0;
		int __file_size = 0;
		u8* _data = nullptr;
	public:
		istorage();
		istorage(u32 size, bool exact);
		istorage(u8* buf, u32 size);
		virtual ~istorage();
		u8* release();
		int write(const char* fn, int flag);

		// Computes 128-byte-aligned capacity >= req_mem_size by scaling cur_mem_size by mul/div.
		u64 calc_mem_size(u32 cur_mem_size, u32 req_mem_size, const u32 mul, const u32 div)
		{
			R_ASSERT(div > 0 && mul > div);
			u64 sz = (cur_mem_size < 128u) ? 128ull : static_cast<u64>(cur_mem_size);
			while (sz <= req_mem_size)
				sz = (sz * mul) / div;
			return (sz + 127ull) & ~127ull;
		}
		void clear()
		{
			if (__mem_size < 0)
				reserve_cold(0, 0, 0);
			__file_size = 0;
			R_ASSERT(__data);
			__pointer = *__data;
		}
		u8* data()
		{
			R_ASSERT(__data);
			return *__data;
		}
		void freemem()
		{
			R_ASSERT(__data);
			if (*__data)
			{
				memory().xmem_realloc(reinterpret_cast<char*>(*__data), 0, 0, "storage_data_t::freemem");
				*__data = nullptr;
			}
			__mem_size = 0;
			__file_size = 0;
			__pointer = nullptr;
		}
		// Binds external buffer pointer slot and initial allocated/file size.
		void init(u8** data, int size)
		{
			R_ASSERT(data);
			__data = data;
			__mem_size = size;
			__pointer = *data;
			__file_size = size;
		}
		u8* pointer()
		{
			return data() ? __pointer : nullptr;
		}
		// Ensures capacity for at least reserve_mem_size bytes; exact skips exponential growth.
		void reserve(int reserve_mem_size, int exact, int allow_out_of_memory)
		{
			if (reserve_mem_size > __mem_size)
				reserve_cold(reserve_mem_size, exact, allow_out_of_memory);
		}
		// Reallocates the backing buffer (plus 16-byte guard) preserving cursor and existing bytes.
		void reserve_cold(int reserve_mem_size, const int exact, const int allow_out_of_memory)
		{
			R_ASSERT(__data);
			R_ASSERT(reserve_mem_size >= 0);

			const u32 old_pos = (*__data && __pointer) ? tell() : 0;
			const u32 old_mem_size = (__mem_size > 0) ? static_cast<u32>(__mem_size) : 0;
			const u32 required = static_cast<u32>(reserve_mem_size) + 16u;

			u32 mem_size = 0;
			char* new_buf = nullptr;

			if (exact)
			{
				mem_size = required;
				new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
			}
			else
			{
				mem_size = static_cast<u32>(calc_mem_size(old_mem_size, required, 3, 2));
				new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
				if (!new_buf)
				{
					mem_size = static_cast<u32>(calc_mem_size(old_mem_size, required, 11, 10));
					new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
					if (!new_buf)
					{
						mem_size = required;
						new_buf = static_cast<char*>(memory().xmem_realloc(nullptr, mem_size, 0x80u, "storage"));
					}
				}
			}

			R_ASSERT(mem_size >= 16u);
			if (!new_buf)
			{
				if (allow_out_of_memory)
					return;
				debug::fatal("! out of memory");
			}

			if (*__data)
			{
				const size_t copy_bytes = static_cast<size_t>(old_mem_size) + 16u;
				memcpy(new_buf, *__data, copy_bytes);
				memory().xmem_realloc(reinterpret_cast<char*>(*__data), 0, 0, "storage_data_t::reserve_cold");
			}

			*__data = reinterpret_cast<u8*>(new_buf);
			__pointer = *__data + old_pos;
			__mem_size = static_cast<int>(mem_size - 16u);
		}
		void resize(int count)
		{
			if (count > __mem_size)
				reserve_cold(count, 0, 0);
			__file_size = count;
			__pointer = data();
		}
		size_t size()
		{
			const int pos = static_cast<int>(tell());
			return static_cast<size_t>((pos > __file_size) ? pos : __file_size);
		}

		bool valid() override
		{
			return __data && *__data;
		}
		void seek(u32 pos) override
		{
			if (!__data || !*__data)
				reserve_cold(static_cast<int>(pos), 0, 0);
			R_ASSERT(data());
			__pointer = data() + pos;
		}
		u32 tell() override
		{
			if (!__data || !*__data)
				return 0;
			R_ASSERT(__pointer >= *__data);
			return static_cast<u32>(__pointer - *__data);
		}
		void w(const void* ptr, u32 count) override
		{
			if (!count)
				return;

			R_ASSERT(ptr);
			const u32 cur_pos = tell();
			if (static_cast<u64>(cur_pos) + count > static_cast<u64>(__mem_size))
				reserve_cold(static_cast<int>(cur_pos + count), 0, 0);

			memcpy(__pointer, ptr, static_cast<size_t>(count));
			__pointer += count;
		}
		// Ensures at least size + 16 bytes of backing capacity with exact allocation.
		void space(u32 size) override
		{
			if (static_cast<int>(size + 16u) > __mem_size)
				reserve_cold(static_cast<int>(size + 16u), 1, 0);
		}
		static void check_layout()
		{
			static_assert(sizeof(istorage) == 104, "vfs::istorage size mismatch");
			static_assert(offsetof(istorage, __pointer) == 0x50, "istorage::__pointer offset mismatch");
			static_assert(offsetof(istorage, __mem_size) == 0x58, "istorage::__mem_size offset mismatch");
			static_assert(offsetof(istorage, __file_size) == 0x5C, "istorage::__file_size offset mismatch");
			static_assert(offsetof(istorage, _data) == 0x60, "istorage::_data offset mismatch");
		}
	};

	// Unbuffered OS file writer backed by a CRT file descriptor.
	class file_writer : public iwriter
	{
	protected:
		int hf;
		void* _excluder_pad = nullptr;
	public:
		file_writer(const char* name)
		{
			//vfs::path_notifier::excluder::excluder(&_excluder, name);
			hf = 0;
			if (name && *name)
			{
				f_name = name;
				vfs::path_build_os(f_name.c_str());
				_sopen_s(&hf, f_name.c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _SH_DENYNO, _S_IREAD | _S_IWRITE);
			}
		}
		virtual ~file_writer()
		{
			if (hf > 0)
				_close(hf);

			//if (vfs::path_notifier::_instance)
			//	vfs::path_notifier::exclude_end(vfs::path_notifier::_instance, &this->_excluder._file);
		}
		virtual void seek(u32 pos) override
		{
			R_ASSERT(valid());
			_lseek(hf, static_cast<long>(pos), SEEK_SET);
		}
		virtual u32 tell() override
		{
			R_ASSERT(valid());
			return static_cast<u32>(_tell(hf));
		}
		virtual bool valid() override
		{
			return hf > 0;
		}
		virtual void w(const void* _ptr, u32 count) override
		{
			R_ASSERT(hf > 0);
			if (count)
			{
				R_ASSERT(_ptr);
				int res = _write(hf, _ptr, static_cast<unsigned int>(count));
				R_ASSERT2(res == static_cast<int>(count), "Can't write mem block to file. Disk maybe full.");
			}
		}
	};
}

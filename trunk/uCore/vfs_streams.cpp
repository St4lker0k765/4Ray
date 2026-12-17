#include "stdafx.h"
#include "vfs_streams.h"

vfs::reader_base::reader_base()
{
	__data = nullptr;
	__pos = 0;
	__size = 0;
	__iterpos = 0;
}

vfs::reader_base::reader_base(const u8* data, u32 size, u32 iterpos)
{
	__data = data;
	__pos = 0;
	__size = size;
	__iterpos = iterpos;
}

void vfs::reader_base::init(const vfs::reader_base& from)
{
	__data = from.__data;
	__pos = from.__pos;
	__size = from.__size;
	__iterpos = from.__iterpos;
}

void vfs::reader_base::init(const vfs::reader_base* from)
{
	R_ASSERT(from);
	__data = from->__data;
	__pos = from->__pos;
	__size = from->__size;
	__iterpos = from->__iterpos;
}

void vfs::reader_base::init(const u8* data, u32 size, u32 iterpos, u32 pos)
{
	R_ASSERT(pos <= size);
	__data = data;
	__size = size;
	__pos = pos;
	__iterpos = iterpos;
}

void vfs::reader_base::advance(int cnt)
{
	const s64 next_pos = static_cast<s64>(__pos) + static_cast<s64>(cnt);
	R_ASSERT(next_pos >= 0 && next_pos <= static_cast<s64>(__size));
	__pos = static_cast<u32>(next_pos);
}

u64 vfs::reader_base::advance_term_string()
{
	u32 sz = 0;
	const char* src = reinterpret_cast<const char*>(__data);
	while (!eof())
	{
		__pos++;
		sz++;
		if (!eof() && is_term(src[__pos]))
		{
			while (!eof() && is_term(src[__pos]))
				__pos++;
			break;
		}
	}
	return sz;
}

u32 vfs::reader_base::chunk_find(u32 ID)
{
	rewind();
	while (elapsed() >= static_cast<int>(sizeof(u32) * 2))
	{
		const u32 dwType = r_u32();
		const u32 dwSize = r_u32();

		if (dwType == ID)
			return dwSize;

		advance(static_cast<int>(dwSize));
	}
	return 0;
}

gtl::intrusive_ptr<vfs::ireader> vfs::reader_base::chunk_open(u32 ID)
{
	return static_cast<ireader*>(this)->chunk_open(nullptr, ID);
}

gtl::intrusive_ptr<vfs::ireader> vfs::reader_base::chunk_open_at_current_position(u32 ID)
{
	return static_cast<ireader*>(this)->chunk_open_at_current_position(nullptr, ID);
}

u32 vfs::reader_base::chunk_open_at_current_position(u32 ID, reader_base& result)
{
	return static_cast<ireader*>(this)->chunk_open_at_current_position(ID, static_cast<ireader*>(&result));
}

gtl::intrusive_ptr<vfs::ireader> vfs::reader_base::chunk_open_iterator(u32& ID, gtl::intrusive_ptr<ireader> prev)
{
	return static_cast<ireader*>(this)->chunk_open_iterator(nullptr, &ID, prev.get());
}

int vfs::reader_base::chunk_read(u32 ID, void* dest, u32 dest_size)
{
	return static_cast<ireader*>(this)->chunk_read(ID, dest, dest_size) ? 1 : 0;
}

u32 vfs::reader_base::chunk_skip_at_current_position(u32 ID)
{
	return static_cast<u32>(static_cast<ireader*>(this)->chunk_skip_at_current_position(ID));
}

int vfs::reader_base::chunk_test(u32 ID)
{
	return static_cast<int>(static_cast<ireader*>(this)->chunk_test(ID));
}

int vfs::reader_base::chunk_try_open_at_current_position(u32 ID, u32& size)
{
	return static_cast<ireader*>(this)->chunk_try_open_at_current_position(ID, &size) ? 1 : 0;
}

int vfs::reader_base::chunk_try_open_at_current_position(u32 ID, reader_base& result)
{
	return static_cast<ireader*>(this)->chunk_try_open_at_current_position(ID, static_cast<ireader*>(&result)) ? 1 : 0;
}

const void* vfs::reader_base::current_pointer() const
{
	return __data ? (__data + __pos) : nullptr;
}

const void* vfs::reader_base::data() const
{
	return __data;
}

int vfs::reader_base::elapsed() const
{
	return (__pos <= __size) ? static_cast<int>(__size - __pos) : 0;
}

int vfs::reader_base::eof() const
{
	return __pos >= __size;
}

int vfs::reader_base::length() const
{
	return static_cast<int>(__size);
}

void vfs::reader_base::r(void* p, int c)
{
	R_ASSERT(c >= 0);
	R_ASSERT(static_cast<u64>(__pos) + static_cast<u64>(c) <= static_cast<u64>(__size));
	if (c > 0)
	{
		R_ASSERT(p && __data);
		memcpy(p, __data + __pos, static_cast<size_t>(c));
		advance(c);
	}
}

float vfs::reader_base::r_angle16()
{
	return r_fp32_q16(0.0f, PI_MUL_2);
}

float vfs::reader_base::r_angle8()
{
	return r_fp32_q8(0.0f, PI_MUL_2);
}

void vfs::reader_base::r_dir(Fvector3* A)
{
	R_ASSERT(A);
	const u16 packed = r_u16();
	*A = compression::decompress::normal(packed);
}

float vfs::reader_base::r_fp32()
{
	float tmp = 0.0f;
	r(&tmp, sizeof(tmp));
	return tmp;
}

float vfs::reader_base::r_fp32_q16(float min, float max)
{
	const u16 val = r_u16();
	const float result = (static_cast<float>(val) * (max - min)) / 65535.f + min; // floating-point-error possible
	VERIFY((result >= min - EPS_S) && (result <= max + EPS_S));
	return result;
}

float vfs::reader_base::r_fp32_q8(float min, float max)
{
	const u8 val = r_u8();
	const float result = (static_cast<float>(val) / 255.0001f) * (max - min) + min; // floating-point-error possible
	VERIFY((result >= min) && (result <= max));
	return result;
}

void vfs::reader_base::r_matrix(Fmatrix& M)
{
	r(&M, sizeof(M));
}

void vfs::reader_base::r_matrix_43T(Fmatrix43& M)
{
	r(&M, sizeof(M));
}

s8 vfs::reader_base::r_s8()
{
	s8 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

s16 vfs::reader_base::r_s16()
{
	s16 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

s32 vfs::reader_base::r_s32()
{
	s32 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

s64 vfs::reader_base::r_s64()
{
	s64 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

void vfs::reader_base::r_string(char* dest, u32 tgt_sz)
{
	R_ASSERT(dest && tgt_sz > 0);
	const char* src = reinterpret_cast<const char*>(__data + __pos);
	const u32 sz = static_cast<u32>(advance_term_string());
	R_ASSERT2(sz < tgt_sz, "Dest string less than needed.");
	if (sz > 0)
		memcpy(dest, src, sz);
	dest[sz] = 0;
}

void vfs::reader_base::r_string(u_string<32>& dest)
{
	const char* src = reinterpret_cast<const char*>(__data + __pos);
	const u32 sz = static_cast<u32>(advance_term_string());
	dest.assign(src, sz);
}

void vfs::reader_base::r_stringz(char* dest, u32 tgt_sz)
{
	R_ASSERT(dest && tgt_sz > 0);
	R_ASSERT(__data || eof());

	const char* src = reinterpret_cast<const char*>(__data + __pos);
	const u32 rem = elapsed();
	u32 len = 0;
	while (len < rem && src[len] != '\0')
		++len;

	R_ASSERT2(len < tgt_sz, "Dest string less than needed.");
	if (len > 0)
		memcpy(dest, src, len);
	dest[len] = '\0';

	__pos += len;
	if (!eof())
		++__pos;
}

void vfs::reader_base::r_stringz(str_shared& dest, str_type type)
{
	R_ASSERT(__data || eof());
	const char* src = reinterpret_cast<const char*>(__data + __pos);
	const u32 rem = elapsed();
	u32 len = 0;
	while (len < rem && src[len] != '\0')
		++len;
	R_ASSERT(len < rem); // Require null terminator within stream bounds

	dest._set(src, type);
	__pos += len + 1;
}

void vfs::reader_base::r_stringz(u_string<32>& dest)
{
	R_ASSERT(__data || eof());
	const char* src = reinterpret_cast<const char*>(__data + __pos);
	const u32 rem = elapsed();
	u32 len = 0;
	while (len < rem && src[len] != '\0')
		++len;
	R_ASSERT(len < rem); // Require null terminator within stream bounds

	dest.assign(src, len);
	__pos += len + 1;
}

u8 vfs::reader_base::r_u8()
{
	u8 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

u16 vfs::reader_base::r_u16()
{
	u16 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

u32 vfs::reader_base::r_u32()
{
	u32 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

u64 vfs::reader_base::r_u64()
{
	u64 tmp = 0;
	r(&tmp, sizeof(tmp));
	return tmp;
}

void vfs::reader_base::r_vec2f(Fvector2* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::r_vec2i(Ivector2* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::r_vec3f(Fvector3* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::r_vec3i(Ivector3* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::r_vec4f(Fvector4* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::r_vec4i(Ivector4* v)
{
	R_ASSERT(v);
	r(v, sizeof(*v));
}

void vfs::reader_base::rewind()
{
	seek(0);
}

void vfs::reader_base::seek(int ptr)
{
	R_ASSERT(ptr >= 0 && static_cast<u32>(ptr) <= __size);
	__pos = static_cast<u32>(ptr);
}

void vfs::reader_base::skip_stringz()
{
	while (!eof() && __data[__pos] != 0)
		++__pos;
	if (!eof())
		++__pos;
}

int vfs::reader_base::tell() const
{
	return static_cast<int>(__pos);
}

vfs::ireader::ireader()
{
	__data = nullptr;
	__pos = 0;
	__size = 0;
	__iterpos = 0;
}

vfs::ireader::ireader(const void* data, int size, int iterpos)
{
	__data = static_cast<const u8*>(data);
	__pos = 0;
	__size = static_cast<u32>(size);
	__iterpos = static_cast<u32>(iterpos);
}

vfs::ireader::ireader(const ireader& other)
	: gtl::intrusive_base()
	, reader_base(other)
{
}

vfs::ireader::ireader(const vfs::ireader* other)
{
	R_ASSERT(other);
	__data = other->__data;
	__pos = other->__pos;
	__size = other->__size;
	__iterpos = other->__iterpos;
}

vfs::ireader::~ireader() = default;

vfs::autofree_reader::autofree_reader(void* data, int size, int iterpos)
	: ireader(data, size, iterpos)
{
}

vfs::autofree_reader::~autofree_reader()
{
	if (__data)
	{
		memory().main_realloc(const_cast<u8*>(__data), 0, 0, "autofree_reader", false);
		__data = nullptr;
	}
}

void vfs::autofree_reader::release(const u8*& data, int& size)
{
	data = __data;
	size = static_cast<int>(__size);
	__data = nullptr;
	__size = 0;
	__pos = 0;
	__iterpos = 0;
}

vfs::istorage::istorage()
{
	__data = &_data;
}

vfs::istorage::istorage(u32 size, bool exact)
{
	__data = &_data;
	if (size)
		reserve_cold(static_cast<int>(size), exact ? 1 : 0, 0);
}

vfs::istorage::istorage(u8* buf, u32 size)
{
	_data = buf;
	__data = &_data;
	__pointer = buf;
	__mem_size = static_cast<int>(size);
	__file_size = static_cast<int>(size);
}

vfs::istorage::~istorage()
{
	freemem();
}

u8* vfs::istorage::release()
{
	u8* ptr = _data;
	_data = nullptr;
	__pointer = nullptr;
	__mem_size = 0;
	__file_size = 0;
	return ptr;
}

int vfs::istorage::write(const char* fn, int /*flag*/)
{
	if (!fn || !*fn || !__data || !*_data)
		return 0;
	vfs::iwriter* w = vfs::wopen_os(nullptr, fn);
	if (!w)
		return 0;
	w->w(*__data, static_cast<u32>(size()));
	delete w;
	return 1;
}

vfs::ireader* vfs::ireader::chunk_open(vfs::ireader* result, u32 ID)
{
	const u32 sz = static_cast<u32>(chunk_find(ID));
	if (sz > 0)
	{
		R_ASSERT(sz <= elapsed());
		const u8* chunk_data = __data + __pos;
		const u32 chunk_end = __pos + sz;
		if (result)
		{
			result->init(chunk_data, sz, chunk_end, 0);
			return result;
		}
		return new vfs::ireader(chunk_data, sz, chunk_end);
	}

	if (result)
	{
		result->init(nullptr, 0, 0, 0);
		return result;
	}
	return nullptr;
}

vfs::ireader* vfs::ireader::chunk_open_at_current_position(vfs::ireader* result, u32 ID)
{
	R_ASSERT(elapsed() >= sizeof(u32) * 2);
	const u32 type = r_u32();
	R_ASSERT2(!ID || type == ID, "incorrect chunk ID");
	const u32 sz = r_u32();
	if (sz > 0)
	{
		const u8* chunk_data = __data + __pos;
		const u32 chunk_end = __pos + sz;
		advance(static_cast<int>(sz));
		if (result)
		{
			result->init(chunk_data, sz, chunk_end, 0);
			return result;
		}
		return new vfs::ireader(chunk_data, sz, chunk_end);
	}

	if (result)
	{
		result->init(nullptr, 0, 0, 0);
		return result;
	}
	return nullptr;
}

u32 vfs::ireader::chunk_open_at_current_position(u32 ID, vfs::ireader* result)
{
	R_ASSERT(elapsed() >= sizeof(u32) * 2);
	const u32 type = r_u32();
	R_ASSERT2(!ID || type == ID, "incorrect chunk ID");

	const u32 sz = r_u32();
	if (!sz)
		return 0;

	if (result)
		result->init(__data + __pos, sz, __pos + sz, 0);

	advance(static_cast<int>(sz));
	return sz;
}

vfs::ireader* vfs::ireader::chunk_open_iterator(vfs::ireader* result, u32* ID, vfs::ireader* prev)
{
	if (prev)
		seek(prev->__iterpos);
	else
		rewind();

	if (elapsed() >= sizeof(u32) * 2)
	{
		const u32 id = r_u32();
		if (ID)
			*ID = id;
		const u32 sz = r_u32();
		const u8* chunk_data = __data + __pos;
		const u32 chunk_end = __pos + sz;
		advance(static_cast<int>(sz));

		if (result)
		{
			result->init(chunk_data, sz, chunk_end, 0);
			return result;
		}
		return new vfs::ireader(chunk_data, sz, chunk_end);
	}

	if (result)
		result->init(nullptr, 0, 0, 0);
	return result;
}

bool vfs::ireader::chunk_open_try_current(u32 ID, vfs::ireader* result)
{
	u32 sz = 0;
	if (elapsed() >= sizeof(u32) * 2)
	{
		const u32 saved_pos = __pos;
		const u32 type = r_u32();
		if (type == ID)
		{
			sz = r_u32();
		}
		else
		{
			__pos = saved_pos;
			sz = static_cast<u32>(chunk_find(ID));
		}
	}
	else
	{
		sz = static_cast<u32>(chunk_find(ID));
	}

	if (!sz)
		return false;

	R_ASSERT(sz <= elapsed());
	if (result)
		result->init(__data + __pos, sz, __pos + sz, 0);

	return true;
}

bool vfs::ireader::chunk_read(u32 ID, void* dest, u32 dest_size)
{
	R_ASSERT(dest);
	const u32 sz = static_cast<u32>(chunk_find(ID));
	if (!sz || sz > dest_size)
		return false;

	r(dest, static_cast<int>(sz));
	return true;
}

u64 vfs::ireader::chunk_skip_at_current_position(u32 ID)
{
	R_ASSERT(elapsed() >= sizeof(u32) * 2);
	const u32 type = r_u32();
	R_ASSERT2(!ID || type == ID, "incorrect chunk ID");

	const u32 sz = r_u32();
	advance(static_cast<int>(sz));
	return sz;
}

u64 vfs::ireader::chunk_test(u32 ID)
{
	return chunk_find(ID);
}

vfs::ireader* vfs::ireader::chunk_try_open_at_current_position(vfs::ireader* result, u32 ID)
{
	if (elapsed() < sizeof(u32) * 2)
	{
		if (result)
			result->init(nullptr, 0, 0, 0);
		return result;
	}

	const u32 saved_pos = __pos;
	const u32 type = r_u32();
	if (type != ID)
	{
		__pos = saved_pos;
		if (result)
			result->init(nullptr, 0, 0, 0);
		return result;
	}

	const u32 sz = r_u32();
	if (sz > 0)
	{
		const u8* chunk_data = __data + __pos;
		const u32 chunk_end = __pos + sz;
		advance(static_cast<int>(sz));
		if (result)
		{
			result->init(chunk_data, sz, chunk_end, 0);
			return result;
		}
		return new vfs::ireader(chunk_data, sz, chunk_end);
	}

	if (result)
		result->init(nullptr, 0, 0, 0);
	return result;
}

bool vfs::ireader::chunk_try_open_at_current_position(u32 ID, u32* size)
{
	if (elapsed() < sizeof(u32) * 2)
		return false;

	const u32 saved_pos = __pos;
	const u32 type = r_u32();
	if (type != ID)
	{
		__pos = saved_pos;
		return false;
	}

	const u32 sz = r_u32();
	if (size)
		*size = sz;
	return true;
}

bool vfs::ireader::chunk_try_open_at_current_position(u32 ID, vfs::ireader* result)
{
	if (elapsed() < sizeof(u32) * 2)
		return false;

	const u32 saved_pos = __pos;
	const u32 id_search = r_u32();
	if (id_search != ID)
	{
		__pos = saved_pos;
		return false;
	}

	const u32 sz = r_u32();
	if (sz > elapsed())
	{
		__pos = saved_pos;
		return false;
	}

	if (result)
		result->init(__data + __pos, sz, __pos + sz, 0);

	advance(static_cast<int>(sz));
	return true;
}

void vfs::iwriter::chunk_open(u32 type)
{
	w_u32(type);
	chunk_pos.push(tell());
	w_u32(0); // Placeholder for chunk payload size
}

void vfs::iwriter::chunk_close()
{
	VERIFY(!chunk_pos.empty());

	const u32 pos = tell();
	const u32 size_offset = chunk_pos.top();
	R_ASSERT(pos >= size_offset + sizeof(u32));

	seek(size_offset);
	w_u32(pos - size_offset - sizeof(u32));
	seek(pos);
	chunk_pos.pop();
}

u32 vfs::iwriter::chunk_size()
{
	if (chunk_pos.empty())
		return 0;

	return tell() - chunk_pos.top() - sizeof(u32);
}

void vfs::iwriter::chunk_write(u32 type, void* data, u32 size)
{
	chunk_open(type);
	w(data, size);
	chunk_close();
}

void vfs::iwriter::w_chunk_close8(u32 position)
{
	const u32 pos = tell();
	R_ASSERT(pos > position);
	const u32 size = pos - position - 1;
	R_ASSERT(size < 256);

	seek(position);
	w_u8(static_cast<u8>(size));
	seek(pos);
}

void vfs::iwriter::w_chunk_open8(u32* position)
{
	R_ASSERT(position);
	*position = tell();
	w_u8(0); // Placeholder for 8-bit chunk size
}

void vfs::iwriter::w_racc(u32 pos, const void* p, u32 count)
{
	const u32 saved_pos = tell();
	seek(pos);
	w(p, count);
	seek(saved_pos);
}

#pragma once

//////////////////////////////////////////////////////////////////////////
typedef const char* str_c;
//////////////////////////////////////////////////////////////////////////
#pragma warning(disable : 4200)
struct __declspec(align(8)) UCORE_API	str_value
{
	str_value*			next;
	volatile long		refs;
	u16					length;
	u16					str_type;
	u32					crc;
	char				value[];
};
struct		UCORE_API	str_value_cmp
{ // less
	inline bool		operator ()	(const str_value* A, const str_value* B) const { return A->crc < B->crc; };
};
#pragma warning(default : 4200)
//////////////////////////////////////////////////////////////////////////
class UCORE_API			str_shared
{
public:
	enum str_type : u16
	{
		default_string = 0,
		object_clsid,
		script_clsid,
		locator_id,
		sdata_key,
		texture_set,
		type_count,
	};
	static const str_shared empty;
private:
	str_value* p_;
protected:
	// ref-counting
	void				_dec() { if (0 == p_) return; if (_InterlockedDecrement(&p_->refs) == 0) p_ = 0; else p_ = p_; }
public:
	void				_set(str_value* rhs);
	void				_set(str_c rhs, u16 type = default_string);
	void				_set(u32 len, str_c rhs, u16 type = default_string);
	void				_set(str_shared const& rhs, u16 type);
	void				_set(str_shared const& rhs) { str_value* v = rhs.p_; if (0 != v) _InterlockedIncrement(&v->refs); _dec(); p_ = v; }
	const str_value*	_get() const { return p_; }
public:
	// construction
	str_shared() { p_ = 0; }
	str_shared(str_c rhs, str_type type = default_string) { p_ = 0; _set(rhs, type); }
	str_shared(u32 len, str_c rhs, str_type type = default_string) { p_ = 0; _set(len, rhs, type); }
	str_shared(str_shared const& rhs) { p_ = 0; _set(rhs); }
	str_shared(str_shared const& rhs, str_type type) { p_ = 0; _set(rhs, type); }
	~str_shared() { _dec(); }

	// assignment & accessors
	str_shared& operator=	(str_c rhs) { _set(rhs); return (str_shared&)*this; }
	str_shared& operator=	(str_shared const& rhs) { _set(rhs); return (str_shared&)*this; }
	str_c				operator*	() const { return p_ ? p_->value : 0; }
	int					operator!	() const { return p_ == 0; }
	char				operator[]	(size_t id) const { return p_->value[id]; }
	u32					crc() const;
	str_c				c_str() const { return p_ ? p_->value : 0; }
	str_c				c_str_safe(const char* const default_value) const { return p_ ? p_->value : default_value; }

	// misc func
	void				clear() { _dec(); p_ = 0; }
	static str_shared	crc2str(u32 crc_value, str_type stype);
	u32					size() const { if (0 == p_) return 0; else return p_->length; }
	void				swap(str_shared& rhs) { str_value* tmp = p_; p_ = rhs.p_; rhs.p_ = tmp; }
	int					equal(const str_shared& rhs) const { return (p_ == rhs.p_); }
	int					equal(const char* rhs) const;
	str_shared& __cdecl	sprintf(const char* format, ...)
	{
		string4096 	buf;
		va_list		p;
		va_start(p, format);
		int vs_sz = _vsnprintf_s(buf, sizeof(buf) - 1, format, p); buf[sizeof(buf) - 1] = 0;
		va_end(p);
		if (vs_sz)	_set(buf);
		return 		(str_shared&)*this;
	}
};

using str_type = str_shared::str_type;
using enum str_shared::str_type;

class UCORE_API u_identifier
{
protected:
	str_shared _text;
	void _set(const str_shared& rhs);
	void _set(u32 crc_val, str_shared::str_type type);
public:
	u_identifier();
	u_identifier(const u_identifier& rhs);
	u_identifier(const str_shared& rhs);
	u_identifier(u32 crc_val, str_shared::str_type type);
	u_identifier(const char* rhs, str_shared::str_type type);
	~u_identifier();

	u_identifier& operator=(const u_identifier& rhs);
	int operator!=(const u_identifier& rhs) const;
	const char* c_str() const;
	int is_initialized() const;
	int is_valid() const;
	u32 value() const;
};
static_assert(sizeof(u_identifier) == 8, "u_identifier must be 8 bytes");

// res_ptr == res_ptr
// res_ptr != res_ptr
// const res_ptr == ptr
// const res_ptr != ptr
// ptr == const res_ptr
// ptr != const res_ptr
// res_ptr < res_ptr
// res_ptr > res_ptr
inline bool operator	==	(str_shared const& a, str_shared const& b) { return a._get() == b._get(); }
inline bool operator	!=	(str_shared const& a, str_shared const& b) { return a._get() != b._get(); }
inline bool operator	<	(str_shared const& a, str_shared const& b) { return a._get() < b._get(); }
inline bool operator	>	(str_shared const& a, str_shared const& b) { return a._get() > b._get(); }

//////////////////////////////////////////////////////////////////////////
class		UCORE_API	str_container : public threading::mutex
{
private:
	u_vector<str_value*> buckets;
	str_value*			gc_iterator;
	u32					gc_bucket;
	u32					amount;
	str_value*			zero_len_str;
public:
	str_container();
	str_container(const str_container* other);
	~str_container();

	str_value*			do_dock(str_c value, u32 s_len, str_type s_type);
	str_value*			dock(str_c value, u32 len, str_type s_type);
	str_value*			dock(str_c value, str_type s_type);
	str_value*			dock_crc(u32 s_crc, u16 s_type);
	void				clean();
	void				dump();
	void				gc_step();
	void				integrity();
	void				integrity_type(str_type str_type);
	// Debug function :(
	void				load_stable() {}
	u64					stats();
};
UCORE_API	extern		str_container* g_string_container;
UCORE_API	str_container* ensure_string_container();

inline void str_shared::_set(str_c rhs, u16 type)
{
	str_value* v = ensure_string_container()->dock(rhs, static_cast<str_type>(type));
	if (0 != v)
		_InterlockedIncrement(&v->refs);
	_dec();
	p_ = v;
}
//////////////////////////////////////////////////////////////////////////
struct UCORE_API smem_value // sizeof=0x20;variable_size
{
	smem_value * next;
	volatile long reference;
	u32 crc;
	u32 length;
	void* padding;
	char value[];

	void inc() { _InterlockedIncrement(&reference); }
	void dec() { _InterlockedDecrement(&reference); }
};
//////////////////////////////////////////////////////////////////////////
class UCORE_API smem_container : public threading::mutex
{
protected:
	u_vector<smem_value*> buckets;
public:
	smem_container();
	smem_container(const smem_container* other);
	~smem_container();

	void clean();
	smem_value* dock(u32 crc, u32 count, u32 elen, void* ptr, const char* _);
	void integrity() {}
};
static_assert(sizeof(str_container) == 104, "str_container must be 104 bytes");
static_assert(sizeof(smem_value) == 32, "smem_value must be 32 bytes");
static_assert(sizeof(smem_container) == 80, "smem_container must be 80 bytes");

UCORE_API extern smem_container* g_shared_memory_container;

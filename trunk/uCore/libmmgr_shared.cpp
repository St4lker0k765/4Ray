#include "stdafx.h"
#include "u_string.h"

UCORE_API	str_container* g_string_container = nullptr;
UCORE_API smem_container* g_shared_memory_container = nullptr;

UCORE_API str_container* ensure_string_container()
{
	if (!g_string_container)
		g_string_container = new (malloc(sizeof(str_container))) str_container();
	return g_string_container;
}

namespace
{
	str_value* s_str_buckets[4096]{};
}

str_container::str_container() : threading::mutex("memory::shared::string")
{
	buckets.clear();
	gc_bucket = 0;
	gc_iterator = 0;
	amount = 1;

	zero_len_str = static_cast<str_value*>(calloc(1, sizeof(str_value) + 1));
	R_ASSERT(zero_len_str);
	zero_len_str->next = nullptr;
	zero_len_str->length = 0;
	zero_len_str->str_type = default_string;
	zero_len_str->crc = 0;
	zero_len_str->value[0] = 0;
}

str_container::str_container(const str_container* other) : threading::mutex("memory::shared::string")
{

	_os = other->_os;
	buckets = other->buckets;
	gc_iterator = other->gc_iterator;
	gc_bucket = other->gc_bucket;
	amount = other->amount;
	zero_len_str = other->zero_len_str;
}

str_container::~str_container()
{
	clean();
	buckets.clear();
}

#define		S_HEADER		sizeof(str_value)

str_value* str_container::do_dock(str_c value, u32 s_len, str_type s_type)
{
    lock();

	str_value* result = 0;

	u32	s_len_with_zero = (u32)s_len + 1;
	R_ASSERT(S_HEADER + s_len_with_zero < 4096);

	char header[24];
	str_value* sv = (str_value*) header;
	sv->crc = compression::crc32((u8*)value, s_len, 0xFFFFFFFF);
	sv->length = s_len;
	sv->str_type = s_type;
	sv->refs = 0;

    gc_step();

	const u32 b = sv->crc & 4095u;
	for (str_value* temp = s_str_buckets[b]; temp; temp = temp->next)
	{
		if (sv->crc == temp->crc &&
			sv->length == temp->length &&
			sv->str_type == temp->str_type &&
			memcmp(temp->value, value, s_len) == 0)
		{
			result = temp;
			break;
		}
	}

	if (!result)
	{
		result = (str_value*)malloc(S_HEADER+s_len_with_zero);

		result->crc = sv->crc;
		result->length = sv->length;
		result->next = s_str_buckets[b];
		result->str_type = sv->str_type;
		result->refs = 0;

		memcpy(result->value, value, s_len);
		result->value[s_len] = '\0';

		s_str_buckets[b] = result;
	}

    unlock();
	return result;
}

str_value* str_container::dock(str_c value, u32 len, str_type s_type)
{
	if (!value)
		return 0;

	if (len)
		return do_dock(value, len, s_type);

	return zero_len_str;
}

str_value* str_container::dock(str_c value, str_type s_type)
{
	if (!value)
		return 0;

	if (*value)
	{
		return do_dock(value, static_cast<u32>(strlen(value)), s_type);
	}
	return zero_len_str;
}

void str_container::clean()
{
	lock();

	for (s32 i = amount; i > 0; --i)
	{
		gc_step();
	}
	unlock();
}

void str_container::dump()
{
	FILE* F = fopen("u:\\strings.txt", "wt");
	lock();
	for (u32 i = 0; i < buckets.size(); ++i)
	{
		if (buckets[i])
			fprintf(F, "%s\n", buckets[i]->value);
	}
	fclose(F);
	unlock();
}

void str_container::integrity_type(str_type str_type)
{
#pragma todo("Determine meaning of this function")
	/*
	for (int i = 0; i < buckets.size(); i++)
	{
		buckets[i]->str_type == str_type;
	}*/
}

u64 str_container::stats()
{
#pragma todo("Implement str_allocator")
	return 0;
//	return alloc.pool.memsize * alloc.pool.pools.size();
}

void str_container::integrity()
{
    lock();

	for (u16 j = object_clsid; j < type_count; ++j)
	{
		integrity_type((str_type)j);
	}
    unlock();
}

void str_container::gc_step()
{
#pragma todo("This code looks like absolute nonsense, refactor later")
	/*
    if (!gc_iterator)
    {
        ++gc_bucket;
        gc_iterator = buckets.back();
    }
    if (gc_iterator)
    {
		u32 crc = compression::crc32((u8*)gc_iterator->value, gc_iterator->length, 0xFFFFFFFF);
		R_ASSERT2(crc==gc_iterator->crc, "!P mem_corrupt: shared-strings");
        if (_InterlockedCompareExchange(&gc_iterator->refs, -1, 0) || gc_iterator->str_type)
        {
            gc_iterator = gc_iterator->next;
        }
        else
        {
            --amount;
			str_value* next = gc_iterator->next;
            if (buckets.back() == gc_iterator)
            {
                next = buckets.back();
            }
            gc_iterator = next;
        }
    }*/
}

smem_container::smem_container() : threading::mutex("memory::shared::block")
{
	buckets.clear();
}

smem_container::~smem_container()
{
	clean();
	buckets.clear();
}

void smem_container::clean()
{
    lock();
    for (int i = 0; i < buckets.size(); i++)
    {
		buckets.pop_back();
    }
    unlock();
}

smem_container::smem_container(const smem_container* other)
{
	_os = other->_os;
	buckets = other->buckets;
}

const str_shared str_shared::empty;

void str_shared::_set(str_value* rhs)
{
	if (rhs)
		_InterlockedIncrement(&rhs->refs);
	_dec();
	p_ = rhs;
}

void str_shared::_set(u32 len, str_c rhs, u16 type)
{
	str_value* v = nullptr;
	if (rhs)
	{
		str_container* sc = ensure_string_container();
		if (len)
			v = sc->do_dock(rhs, len, static_cast<str_type>(type));
		else
		{
			v = sc->dock("", static_cast<str_type>(type));
		}
		if (v)
			_InterlockedIncrement(&v->refs);
	}
	_dec();
	p_ = v;
}

void str_shared::_set(str_shared const& rhs, u16 type)
{
	str_value* p = rhs.p_;
	if (p)
	{
		if (p->str_type != type)
		{
			_set(p->value, type);
			return;
		}
		_InterlockedIncrement(&p->refs);
	}
	_dec();
	p_ = p;
}

u32 str_shared::crc() const
{
	return p_ ? p_->crc : 0;
}

int str_shared::equal(const char* rhs) const
{
	if (!p_)
		return rhs == nullptr;
	if (!rhs)
		return 0;
	return strcmp(p_->value, rhs) == 0;
}

str_shared str_shared::crc2str(u32 crc_value, str_type stype)
{
	str_shared result;
	if (crc_value)
	{
		str_value* v = ensure_string_container()->dock_crc(crc_value, static_cast<u16>(stype));
		if (!v)
			debug::fatal("cannot dock crc for type %d (%8X) ", static_cast<int>(stype), crc_value);
		result._set(v);
	}
	return result;
}

str_value* str_container::dock_crc(u32 s_crc, u16 s_type)
{
	lock();
	gc_step();
	str_value* result = nullptr;
	const u32 b = s_crc & 4095u;
	for (str_value* cur = s_str_buckets[b]; cur; cur = cur->next)
	{
		if (cur->crc == s_crc && cur->str_type == s_type)
		{
			_InterlockedIncrement(&cur->refs);
			result = cur;
			break;
		}
	}
	unlock();
	if (!result && s_crc == 0xFFFFFFFFu)
		result = do_dock("", 0, static_cast<str_type>(s_type));
	return result;
}

smem_value* smem_container::dock(u32 crc, u32 count, u32 elen, void* ptr, const char* /*_*/)
{
	lock();
	const u32 total_bytes = count * elen;
	smem_value* found = nullptr;
	for (u32 i = 0; i < buckets.size(); ++i)
	{
		for (smem_value* cur = buckets[i]; cur; cur = cur->next)
		{
			if (cur->crc == crc && cur->length == total_bytes && (!total_bytes || memcmp(cur->value, ptr, total_bytes) == 0))
			{
				cur->inc();
				found = cur;
				break;
			}
		}
		if (found)
			break;
	}
	if (!found)
	{
		smem_value* nv = static_cast<smem_value*>(malloc(sizeof(smem_value) + total_bytes));
		R_ASSERT(nv);
		nv->next = buckets.empty() ? nullptr : buckets[0];
		nv->reference = 1;
		nv->crc = crc;
		nv->length = total_bytes;
		nv->padding = nullptr;
		if (total_bytes && ptr)
			memcpy(nv->value, ptr, total_bytes);
		if (buckets.empty())
			buckets.push_back(nv);
		else
			buckets[0] = nv;
		found = nv;
	}
	unlock();
	return found;
}

u_identifier::u_identifier() = default;
u_identifier::u_identifier(const u_identifier& rhs) : _text(rhs._text) {}
u_identifier::u_identifier(const str_shared& rhs) : _text(rhs) {}
u_identifier::u_identifier(u32 crc_val, str_shared::str_type type) { _set(crc_val, type); }
u_identifier::u_identifier(const char* rhs, str_shared::str_type type) : _text(rhs, type) {}
u_identifier::~u_identifier() = default;

u_identifier& u_identifier::operator=(const u_identifier& rhs)
{
	_text = rhs._text;
	return *this;
}

int u_identifier::operator!=(const u_identifier& rhs) const
{
	return _text._get() != rhs._text._get();
}

void u_identifier::_set(const str_shared& rhs)
{
	_text = rhs;
}

void u_identifier::_set(u32 crc_val, str_shared::str_type type)
{
	_text = str_shared::crc2str(crc_val, type);
}

const char* u_identifier::c_str() const { return _text.c_str(); }
int u_identifier::is_initialized() const { return _text._get() != nullptr; }
int u_identifier::is_valid() const { return _text._get() != nullptr && _text.size() > 0; }
u32 u_identifier::value() const { return _text.crc(); }
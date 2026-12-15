#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>
#include "utils.h"

UCORE_API void* u_abi_realloc(void* p, u64 size, u64 align);

// Runtime read/write concurrency checker embedded in every uvector_base (sizeof == 12).
struct threading_rw_check
{
	struct state_holder
	{
		volatile int readers = 0;
		volatile int writers = 0;
		volatile int mt_writers = 0;
	} _state;

	struct read_guard
	{
		const threading_rw_check* _owner;
		explicit read_guard(const threading_rw_check* o) : _owner(o) {}
		~read_guard() {}
	};

	struct write_guard
	{
		threading_rw_check* _owner;
		explicit write_guard(threading_rw_check* o) : _owner(o) {}
		~write_guard() {}
	};

	struct mt_write_guard
	{
		threading_rw_check* _owner;
		explicit mt_write_guard(threading_rw_check* o) : _owner(o) {}
		~mt_write_guard() {}
	};
};
static_assert(sizeof(threading_rw_check) == 12, "threading_rw_check must be 12 bytes");

// Default engine heap allocator template (EBO-eligible, sizeof == 1).
template <size_t S, size_t A>
class allocator_t
{
public:
	allocator_t& operator=(const allocator_t&) = default;

	void* allocate(u32 count, const char* /*desc*/ = nullptr) const
	{
		if (count == 0)
			return nullptr;
		return u_abi_realloc(nullptr, static_cast<u64>(count) * S, A);
	}

	void deallocate(void* ptr, u32 /*count*/ = 0, const char* /*desc*/ = nullptr) const
	{
		if (ptr)
			u_abi_realloc(ptr, 0, A);
	}
};

// Raw OS heap allocator template (used by u_vector32<u8, heap_alloc, u32>).
template <size_t S, size_t A>
class heap_alloc
{
public:
	heap_alloc& operator=(const heap_alloc&) = default;

	void* allocate(u32 count, const char* /*desc*/ = nullptr) const
	{
		if (count == 0)
			return nullptr;
		return _aligned_malloc(static_cast<size_t>(count) * S, A > 0 ? A : 1);
	}

	void deallocate(void* ptr, u32 /*count*/ = 0, const char* /*desc*/ = nullptr) const
	{
		if (ptr)
			_aligned_free(ptr);
	}
};

// Inline fixed-buffer allocator for svector_base / sarray_base.
template <u32 N>
struct static_allocator
{
	template <size_t S, size_t A>
	class allocator
	{
	protected:
		alignas(A) u8 _buffer[S * N];

	public:
		static constexpr u32 static_cap = N;

		void* static_data() { return _buffer; }
		const void* static_data() const { return _buffer; }

		void* allocate(u32 count, const char* /*desc*/ = nullptr)
		{
			return (count <= N) ? static_cast<void*>(_buffer) : nullptr;
		}

		void deallocate(void* /*ptr*/, u32 /*count*/ = 0, const char* /*desc*/ = nullptr) {}
	};
};

// Small-buffer + dynamic fallback allocator for hvector_base.
template <u32 N, template <size_t, size_t> class Allocator = allocator_t>
struct hybrid_allocator
{
	template <size_t S, size_t A>
	class allocator : public Allocator<S, A>
	{
	protected:
		alignas(A) u8 _buffer[S * N];

	public:
		static constexpr u32 static_cap = N;

		void* static_data() { return _buffer; }
		const void* static_data() const { return _buffer; }

		bool is_static(const void* p) const { return p == static_cast<const void*>(_buffer); }

		void* allocate(u32 count, const char* desc = nullptr)
		{
			if (count == 0)
				return nullptr;
			if (count <= N)
				return static_cast<void*>(_buffer);
			return Allocator<S, A>::allocate(count, desc);
		}

		void deallocate(void* ptr, u32 count = 0, const char* desc = nullptr)
		{
			if (!ptr || is_static(ptr))
				return;
			Allocator<S, A>::deallocate(ptr, count, desc);
		}
	};
};

// Dynamic vector storage base (sizeof == 16 for u16/u32 SizeType).
template <typename Allocator, typename SizeType = u16>
struct vector_base : public Allocator
{
	typedef SizeType size_type;
	typedef Allocator allocator_type;

	void* _array = nullptr;
	SizeType _capacity = 0;
	SizeType _size = 0;

	vector_base() : _array(nullptr), _capacity(0), _size(0) {}
	vector_base& operator=(const vector_base&) = default;

	void* array() { return _array; }
	const void* array() const { return _array; }
	void array(void* p) { _array = p; }

	void* data_ptr() { return _array; }
	const void* data_ptr() const { return _array; }
	void data_ptr(void* p) { _array = p; }

	u32 count() const { return static_cast<u32>(_size); }
	void count(u32 n) { _size = static_cast<SizeType>(n); }

	u32 amount() const { return static_cast<u32>(_capacity); }
	void amount(u32 n) { _capacity = static_cast<SizeType>(n); }

	u32 volume() const { return static_cast<u32>(_capacity); }
	void volume(u32 n) { _capacity = static_cast<SizeType>(n); }

	u32 static_capacity() const { return 0; }
	u32 static_volume() const { return 0; }

	bool dynamic_ptr() const { return _array != nullptr; }
	bool static_ptr() const { return false; }

	void check_capacity(u32 n)
	{
		VERIFY(n <= static_cast<u32>(std::numeric_limits<SizeType>::max()));
	}
	void check_volume(u32 n) { check_capacity(n); }
};
static_assert(sizeof(vector_base<allocator_t<4, 4>, u16>) == 16, "vector_base<u16> must be 16 bytes");
static_assert(sizeof(vector_base<allocator_t<4, 4>, u32>) == 16, "vector_base<u32> must be 16 bytes");

// Static inline vector storage base.
template <size_t S, size_t A, u32 N, typename SizeType = u16>
struct svector_base : public static_allocator<N>::template allocator<S, A>
{
	typedef SizeType size_type;
	typedef typename static_allocator<N>::template allocator<S, A> allocator_type;

	SizeType _size = 0;

	svector_base() : _size(0) {}

	void* array() { return this->static_data(); }
	const void* array() const { return this->static_data(); }
	void array(void*) {}

	void* data_ptr() { return this->static_data(); }
	const void* data_ptr() const { return this->static_data(); }
	void data_ptr(void*) {}

	u32 count() const { return static_cast<u32>(_size); }
	void count(u32 n) { _size = static_cast<SizeType>(n); }

	u32 amount() const { return N; }
	void amount(u32) {}

	u32 volume() const { return N; }
	void volume(u32) {}

	u32 static_capacity() const { return N; }
	u32 static_volume() const { return N; }

	bool dynamic_ptr() const { return false; }
	bool static_ptr() const { return true; }

	void check_capacity(u32 n) { VERIFY(n <= N); }
	void check_volume(u32 n) { VERIFY(n <= N); }
};

// Hybrid (small-buffer + heap) vector storage base.
template <size_t S, size_t A, u32 N, template <size_t, size_t> class Allocator = allocator_t, typename SizeType = u16>
struct hvector_base : public hybrid_allocator<N, Allocator>::template allocator<S, A>
{
	typedef SizeType size_type;
	typedef typename hybrid_allocator<N, Allocator>::template allocator<S, A> allocator_type;

	void* _array = nullptr;
	SizeType _capacity = N;
	SizeType _size = 0;

	hvector_base() : _array(this->static_data()), _capacity(static_cast<SizeType>(N)), _size(0) {}

	void* array() { return _array; }
	const void* array() const { return _array; }
	void array(void* p) { _array = p; }

	void* data_ptr() { return _array; }
	const void* data_ptr() const { return _array; }
	void data_ptr(void* p) { _array = p; }

	u32 count() const { return static_cast<u32>(_size); }
	void count(u32 n) { _size = static_cast<SizeType>(n); }

	u32 amount() const { return static_cast<u32>(_capacity); }
	void amount(u32 n) { _capacity = static_cast<SizeType>(n); }

	u32 volume() const { return static_cast<u32>(_capacity); }
	void volume(u32 n) { _capacity = static_cast<SizeType>(n); }

	u32 static_capacity() const { return N; }
	u32 static_volume() const { return N; }

	bool dynamic_ptr() const { return _array != nullptr && !this->is_static(_array); }
	bool static_ptr() const { return this->is_static(_array); }

	void check_capacity(u32 n)
	{
		VERIFY(n <= static_cast<u32>(std::numeric_limits<SizeType>::max()));
	}
	void check_volume(u32 n) { check_capacity(n); }
};

// Fixed-size array storage base (no dynamic _size; always N).
template <size_t S, size_t A, u32 N>
struct sarray_base : public static_allocator<N>::template allocator<S, A>
{
	typedef u32 size_type;
	typedef typename static_allocator<N>::template allocator<S, A> allocator_type;

	sarray_base() = default;

	void* array() { return this->static_data(); }
	const void* array() const { return this->static_data(); }
	void array(void*) {}

	void* data_ptr() { return this->static_data(); }
	const void* data_ptr() const { return this->static_data(); }
	void data_ptr(void*) {}

	u32 count() const { return N; }
	void count(u32) {}

	u32 amount() const { return N; }
	void amount(u32) {}

	u32 volume() const { return N; }
	void volume(u32) {}

	u32 static_capacity() const { return N; }
	u32 static_volume() const { return N; }

	bool dynamic_ptr() const { return false; }
	bool static_ptr() const { return true; }

	void check_capacity(u32 n) { VERIFY(n <= N); }
	void check_volume(u32 n) { VERIFY(n <= N); }
};

// Type-erased vector engine base (inherits Base and threading_rw_check; sizeof == 32 for vector_base).
template <size_t ElemSize, size_t ElemAlign, typename Base>
class uvector_base : public Base, public threading_rw_check
{
public:
	typedef typename Base::size_type size_type;

	uvector_base() : Base() {}

protected:
	~uvector_base() {}

	void inner_clear(const void* /*dummy*/, _scalar_ptr__tag)
	{
		this->count(0);
	}

	template <typename T>
	void inner_clear(const T* /*dummy*/, _non_scalar_ptr__tag)
	{
		T* p = static_cast<T*>(this->array());
		_destroy(p, p + this->count());
		this->count(0);
	}

	void inner_release(const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_clear(dummy, tag);
		if (this->dynamic_ptr())
		{
			this->deallocate(this->array(), this->amount(), desc);
			this->array(this->static_capacity() ? this->data_ptr() : nullptr);
			this->amount(this->static_capacity());
		}
	}

	template <typename T>
	void inner_release(const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_clear(dummy, tag);
		if (this->dynamic_ptr())
		{
			this->deallocate(this->array(), this->amount(), desc);
			this->array(nullptr);
			this->amount(this->static_capacity());
		}
	}

private:
	int inner_reserve(u32 new_cap, const void* /*dummy*/, _relocable_ptr__tag, const char* desc = nullptr)
	{
		if (new_cap <= this->amount())
			return 0;
		this->check_capacity(new_cap);
		void* new_mem = this->allocate(new_cap, desc);
		if (!new_mem)
			return 0;
		const u32 cur = this->count();
		if (cur && this->array())
			u_memcpy(new_mem, this->array(), static_cast<size_t>(cur) * ElemSize);
		if (this->dynamic_ptr())
			this->deallocate(this->array(), this->amount(), desc);
		this->array(new_mem);
		this->amount(new_cap);
		return 1;
	}

	template <typename T>
	int inner_reserve(u32 new_cap, const T* /*dummy*/, _non_relocable_ptr__tag, const char* desc = nullptr)
	{
		if (new_cap <= this->amount())
			return 0;
		this->check_capacity(new_cap);
		T* new_mem = static_cast<T*>(this->allocate(new_cap, desc));
		if (!new_mem)
			return 0;
		const u32 cur = this->count();
		T* old_mem = static_cast<T*>(this->array());
		if (cur && old_mem)
			relocate_construct(new_mem, old_mem, old_mem + cur, _non_relocable_ptr__tag{});
		if (this->dynamic_ptr())
			this->deallocate(old_mem, this->amount(), desc);
		this->array(new_mem);
		this->amount(new_cap);
		return 1;
	}

	int inner_reserve_grow(u32 min_cap, const void* dummy, _relocable_ptr__tag tag, const char* desc = nullptr)
	{
		if (min_cap <= this->amount())
			return 0;
		u32 cap = this->amount();
		u32 next = cap ? (cap + (cap >> 1) + 1) : 4;
		if (next < min_cap)
			next = min_cap;
		const u32 max_v = static_cast<u32>(std::numeric_limits<size_type>::max());
		if (next > max_v)
			next = max_v;
		return inner_reserve(next, dummy, tag, desc);
	}

	template <typename T>
	int inner_reserve_grow(u32 min_cap, const T* dummy, _non_relocable_ptr__tag tag, const char* desc = nullptr)
	{
		if (min_cap <= this->amount())
			return 0;
		u32 cap = this->amount();
		u32 next = cap ? (cap + (cap >> 1) + 1) : 4;
		if (next < min_cap)
			next = min_cap;
		const u32 max_v = static_cast<u32>(std::numeric_limits<size_type>::max());
		if (next > max_v)
			next = max_v;
		return inner_reserve(next, dummy, tag, desc);
	}

	void inner_push_back(const void* elem, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			inner_reserve_grow(cur + 1, nullptr, _relocable_ptr__tag{}, desc);
		u8* dst = static_cast<u8*>(this->array()) + static_cast<size_t>(cur) * ElemSize;
		u_memcpy(dst, elem, ElemSize);
		this->count(cur + 1);
	}

public:
	static ptrdiff_t idiff(const void* a, const void* b)
	{
		return (static_cast<const u8*>(a) - static_cast<const u8*>(b)) / static_cast<ptrdiff_t>(ElemSize);
	}

	void* iat(u32 idx) { return static_cast<u8*>(this->array()) + static_cast<size_t>(idx) * ElemSize; }
	const void* iat(u32 idx) const { return static_cast<const u8*>(this->array()) + static_cast<size_t>(idx) * ElemSize; }

	u32 size() const { return this->count(); }
	u32 capacity() const { return this->amount(); }
	void capacity(u32 n) { this->amount(n); }
	bool empty() const { return this->count() == 0; }

	u32 unsafe_size() const { return this->count(); }
	bool unsafe_empty() const { return this->count() == 0; }
	const void* unsafe_ptr() const { return this->array(); }

	void clear_nodestroy() { this->count(0); }
	void release_nodestroynofree()
	{
		this->array(nullptr);
		this->amount(0);
		this->count(0);
	}

	void clear(int free_mem, const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		if (free_mem)
			inner_release(dummy, tag, desc);
		else
			inner_clear(dummy, tag);
	}

	template <typename T>
	void clear(int free_mem, const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		if (free_mem)
			inner_release(dummy, tag, desc);
		else
			inner_clear(dummy, tag);
	}

	void release(const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_release(dummy, tag, desc);
	}

	template <typename T>
	void release(const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_release(dummy, tag, desc);
	}

	void reserve(u32 n, const void* dummy, _relocable_ptr__tag tag, const char* desc = nullptr)
	{
		inner_reserve(n, dummy, tag, desc);
	}

	template <typename T>
	void reserve(u32 n, const T* dummy, _non_relocable_ptr__tag tag, const char* desc = nullptr)
	{
		inner_reserve(n, dummy, tag, desc);
	}

	void reserve_grow(u32 n, const void* dummy, _relocable_ptr__tag tag, const char* desc = nullptr)
	{
		inner_reserve_grow(n, dummy, tag, desc);
	}

	template <typename T>
	void reserve_grow(u32 n, const T* dummy, _non_relocable_ptr__tag tag, const char* desc = nullptr)
	{
		inner_reserve_grow(n, dummy, tag, desc);
	}

	bool try_reserve(u32 n, const void* dummy, _relocable_ptr__tag tag, const char* desc = nullptr)
	{
		if (n <= this->amount())
			return true;
		return inner_reserve(n, dummy, tag, desc) != 0;
	}

	template <typename T>
	bool try_reserve(u32 n, const T* dummy, _non_relocable_ptr__tag tag, const char* desc = nullptr)
	{
		if (n <= this->amount())
			return true;
		return inner_reserve(n, dummy, tag, desc) != 0;
	}

	void reserve_uninit(u32 n, const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_clear(dummy, tag);
		if (n > this->amount())
		{
			if (this->dynamic_ptr())
				this->deallocate(this->array(), this->amount(), desc);
			this->array(this->allocate(n, desc));
			this->amount(n);
		}
	}

	template <typename T>
	void reserve_uninit(u32 n, const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		inner_clear(dummy, tag);
		if (n > this->amount())
		{
			if (this->dynamic_ptr())
				this->deallocate(this->array(), this->amount(), desc);
			this->array(this->allocate(n, desc));
			this->amount(n);
		}
	}

	void shrink(const void* /*dummy*/, _relocable_ptr__tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur == this->amount() || !this->dynamic_ptr())
			return;
		if (cur == 0)
		{
			this->deallocate(this->array(), this->amount(), desc);
			this->array(nullptr);
			this->amount(0);
			return;
		}
		void* new_mem = this->allocate(cur, desc);
		if (new_mem)
		{
			u_memcpy(new_mem, this->array(), static_cast<size_t>(cur) * ElemSize);
			this->deallocate(this->array(), this->amount(), desc);
			this->array(new_mem);
			this->amount(cur);
		}
	}

	template <typename T>
	void shrink(const T* /*dummy*/, _non_relocable_ptr__tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur == this->amount() || !this->dynamic_ptr())
			return;
		if (cur == 0)
		{
			this->deallocate(this->array(), this->amount(), desc);
			this->array(nullptr);
			this->amount(0);
			return;
		}
		T* new_mem = static_cast<T*>(this->allocate(cur, desc));
		if (new_mem)
		{
			T* old_mem = static_cast<T*>(this->array());
			relocate_construct(new_mem, old_mem, old_mem + cur, _non_relocable_ptr__tag{});
			this->deallocate(old_mem, this->amount(), desc);
			this->array(new_mem);
			this->amount(cur);
		}
	}

	void push_back(const void* elem, _scalar_ptr__tag, _relocable_ptr__tag, const char* desc = nullptr)
	{
		inner_push_back(elem, desc);
	}

	template <typename T, typename RelTag>
	void push_back(const T* elem, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
		{
			// Handle aliasing when elem points inside our own array.
			const T* base = static_cast<const T*>(this->array());
			const bool aliased = (base && elem >= base && elem < base + cur);
			const ptrdiff_t offset = aliased ? (elem - base) : 0;
			inner_reserve_grow(cur + 1, static_cast<const T*>(nullptr), rel_tag, desc);
			if (aliased)
				elem = static_cast<const T*>(this->array()) + offset;
		}
		_construct(static_cast<T*>(this->array()) + cur, *elem);
		this->count(cur + 1);
	}

	void push_backe(const void* /*dummy*/, _scalar_ptr__tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			inner_reserve_grow(cur + 1, nullptr, rel_tag, desc);
		std::memset(iat(cur), 0, ElemSize);
		this->count(cur + 1);
	}

	template <typename T, typename RelTag>
	void push_backe(const T* /*dummy*/, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			inner_reserve_grow(cur + 1, static_cast<const T*>(nullptr), rel_tag, desc);
		_construct(static_cast<T*>(this->array()) + cur);
		this->count(cur + 1);
	}

	void push_back_swap(void* elem, _scalar_ptr__tag tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		push_back(elem, tag, rel_tag, desc);
	}

	template <typename T, typename RelTag>
	void push_back_swap(T* elem, _non_scalar_ptr__tag tag, RelTag rel_tag, const char* desc = nullptr)
	{
		push_backe(static_cast<const T*>(nullptr), tag, rel_tag, desc);
		u_swap(*(static_cast<T*>(this->array()) + (this->count() - 1)), *elem);
	}

	void pop_back(void* /*dummy*/, _scalar_ptr__tag)
	{
		if (this->count() > 0)
			this->count(this->count() - 1);
	}

	template <typename T>
	void pop_back(T* /*dummy*/, _non_scalar_ptr__tag)
	{
		if (this->count() > 0)
		{
			const u32 idx = this->count() - 1;
			_destroy(static_cast<T*>(this->array()) + idx);
			this->count(idx);
		}
	}

	void resize(u32 new_size, const void* val, _scalar_ptr__tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (new_size > cur)
		{
			if (new_size > this->amount())
				inner_reserve(new_size, nullptr, rel_tag, desc);
			u8* dst = static_cast<u8*>(this->array()) + static_cast<size_t>(cur) * ElemSize;
			for (u32 i = cur; i < new_size; ++i, dst += ElemSize)
				u_memcpy(dst, val, ElemSize);
		}
		this->count(new_size);
	}

	template <typename T, typename RelTag>
	void resize(u32 new_size, const T* val, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (new_size < cur)
		{
			T* arr = static_cast<T*>(this->array());
			_destroy(arr + new_size, arr + cur);
			this->count(new_size);
		}
		else if (new_size > cur)
		{
			if (new_size > this->amount())
				inner_reserve(new_size, static_cast<const T*>(nullptr), rel_tag, desc);
			T* arr = static_cast<T*>(this->array());
			for (u32 i = cur; i < new_size; ++i)
				_construct(arr + i, *val);
			this->count(new_size);
		}
	}

	void resizee(u32 new_size, const void* /*dummy*/, _scalar_ptr__tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (new_size > cur)
		{
			if (new_size > this->amount())
				inner_reserve(new_size, nullptr, rel_tag, desc);
			std::memset(iat(cur), 0, static_cast<size_t>(new_size - cur) * ElemSize);
		}
		this->count(new_size);
	}

	template <typename T, typename RelTag>
	void resizee(u32 new_size, const T* /*dummy*/, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (new_size < cur)
		{
			T* arr = static_cast<T*>(this->array());
			_destroy(arr + new_size, arr + cur);
			this->count(new_size);
		}
		else if (new_size > cur)
		{
			if (new_size > this->amount())
				inner_reserve(new_size, static_cast<const T*>(nullptr), rel_tag, desc);
			T* arr = static_cast<T*>(this->array());
			for (u32 i = cur; i < new_size; ++i)
				_construct(arr + i);
			this->count(new_size);
		}
	}

	void resize_nocreate(u32 new_size)
	{
		if (new_size > this->amount())
			inner_reserve(new_size, nullptr, _relocable_ptr__tag{}, nullptr);
		this->count(new_size);
	}

	void assign(const uvector_base& other, const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		if (this == &other)
			return;
		const u32 n = other.count();
		reserve_uninit(n, dummy, tag, desc);
		if (n)
			u_memcpy(this->array(), other.array(), static_cast<size_t>(n) * ElemSize);
		this->count(n);
	}

	template <typename T>
	void assign(const uvector_base& other, const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		if (this == &other)
			return;
		const u32 n = other.count();
		reserve_uninit(n, dummy, tag, desc);
		T* dst = static_cast<T*>(this->array());
		const T* src = static_cast<const T*>(other.array());
		for (u32 i = 0; i < n; ++i)
			_construct(dst + i, src[i]);
		this->count(n);
	}

	void assign(u32 n, const void* val, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		reserve_uninit(n, nullptr, tag, desc);
		u8* dst = static_cast<u8*>(this->array());
		for (u32 i = 0; i < n; ++i, dst += ElemSize)
			u_memcpy(dst, val, ElemSize);
		this->count(n);
	}

	template <typename T>
	void assign(u32 n, const T* val, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		reserve_uninit(n, val, tag, desc);
		T* dst = static_cast<T*>(this->array());
		for (u32 i = 0; i < n; ++i)
			_construct(dst + i, *val);
		this->count(n);
	}

	void assign(const void* first, const void* last, const void* dummy, _scalar_ptr__tag tag, const char* desc = nullptr)
	{
		const u32 n = static_cast<u32>(idiff(last, first));
		reserve_uninit(n, dummy, tag, desc);
		if (n)
			u_memcpy(this->array(), first, static_cast<size_t>(n) * ElemSize);
		this->count(n);
	}

	template <typename T>
	void assign(const T* first, const T* last, const T* dummy, _non_scalar_ptr__tag tag, const char* desc = nullptr)
	{
		const u32 n = static_cast<u32>(last - first);
		reserve_uninit(n, dummy, tag, desc);
		T* dst = static_cast<T*>(this->array());
		for (u32 i = 0; i < n; ++i)
			_construct(dst + i, first[i]);
		this->count(n);
	}

	void append(const void* first, const void* last, _scalar_ptr__tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 add_n = static_cast<u32>(idiff(last, first));
		if (!add_n)
			return;
		const u32 cur = this->count();
		if (cur + add_n > this->amount())
			inner_reserve_grow(cur + add_n, nullptr, rel_tag, desc);
		u_memcpy(iat(cur), first, static_cast<size_t>(add_n) * ElemSize);
		this->count(cur + add_n);
	}

	template <typename T, typename RelTag>
	void append(const T* first, const T* last, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 add_n = static_cast<u32>(last - first);
		if (!add_n)
			return;
		const u32 cur = this->count();
		if (cur + add_n > this->amount())
			inner_reserve_grow(cur + add_n, static_cast<const T*>(nullptr), rel_tag, desc);
		T* dst = static_cast<T*>(this->array()) + cur;
		for (u32 i = 0; i < add_n; ++i)
			_construct(dst + i, first[i]);
		this->count(cur + add_n);
	}

	void append_erase(uvector_base& other, const void* /*dummy*/, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 add_n = other.count();
		if (!add_n)
			return;
		const u32 cur = this->count();
		if (cur + add_n > this->amount())
			inner_reserve_grow(cur + add_n, nullptr, rel_tag, desc);
		u_memcpy(iat(cur), other.array(), static_cast<size_t>(add_n) * ElemSize);
		this->count(cur + add_n);
		other.count(0);
	}

	template <typename T>
	void append_erase(uvector_base& other, const T* /*dummy*/, _non_relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 add_n = other.count();
		if (!add_n)
			return;
		const u32 cur = this->count();
		if (cur + add_n > this->amount())
			inner_reserve_grow(cur + add_n, static_cast<const T*>(nullptr), rel_tag, desc);
		T* dst = static_cast<T*>(this->array()) + cur;
		T* src = static_cast<T*>(other.array());
		relocate_construct(dst, src, src + add_n, rel_tag);
		this->count(cur + add_n);
		other.count(0);
	}

	void insert(ptrdiff_t idx, const void* val, _scalar_ptr__tag, _relocable_ptr__tag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			inner_reserve_grow(cur + 1, nullptr, rel_tag, desc);
		u8* pos = static_cast<u8*>(iat(static_cast<u32>(idx)));
		if (static_cast<u32>(idx) < cur)
			u_memmove(pos + ElemSize, pos, static_cast<size_t>(cur - static_cast<u32>(idx)) * ElemSize);
		u_memcpy(pos, val, ElemSize);
		this->count(cur + 1);
	}

	template <typename T, typename RelTag>
	void insert(ptrdiff_t idx, const T* val, _non_scalar_ptr__tag, RelTag rel_tag, const char* desc = nullptr)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			inner_reserve_grow(cur + 1, static_cast<const T*>(nullptr), rel_tag, desc);
		T* arr = static_cast<T*>(this->array());
		if (static_cast<u32>(idx) < cur)
			relocate_move_backward(arr + cur + 1, arr + idx, arr + cur, rel_tag);
		_construct(arr + idx, *val);
		this->count(cur + 1);
	}

	void erase(ptrdiff_t idx, const void* /*dummy*/, _scalar_ptr__tag, _relocable_ptr__tag)
	{
		const u32 cur = this->count();
		if (static_cast<u32>(idx) >= cur)
			return;
		u8* pos = static_cast<u8*>(iat(static_cast<u32>(idx)));
		if (static_cast<u32>(idx) + 1 < cur)
			u_memmove(pos, pos + ElemSize, static_cast<size_t>(cur - static_cast<u32>(idx) - 1) * ElemSize);
		this->count(cur - 1);
	}

	template <typename T, typename RelTag>
	void erase(ptrdiff_t idx, const T* /*dummy*/, _non_scalar_ptr__tag, RelTag rel_tag)
	{
		const u32 cur = this->count();
		if (static_cast<u32>(idx) >= cur)
			return;
		T* arr = static_cast<T*>(this->array());
		_destroy(arr + idx);
		if (static_cast<u32>(idx) + 1 < cur)
			relocate_construct(arr + idx, arr + idx + 1, arr + cur, rel_tag);
		this->count(cur - 1);
	}

	void erase(void* first, void* last, _scalar_ptr__tag, _relocable_ptr__tag)
	{
		if (first >= last)
			return;
		const u32 cur = this->count();
		void* end_p = iat(cur);
		const size_t tail_bytes = static_cast<size_t>(static_cast<u8*>(end_p) - static_cast<u8*>(last));
		if (tail_bytes)
			u_memmove(first, last, tail_bytes);
		this->count(cur - static_cast<u32>(idiff(last, first)));
	}

	template <typename T, typename RelTag>
	void erase(T* first, T* last, _non_scalar_ptr__tag, RelTag rel_tag)
	{
		if (first >= last)
			return;
		const u32 cur = this->count();
		T* end_p = static_cast<T*>(this->array()) + cur;
		_destroy(first, last);
		if (last < end_p)
			relocate_construct(first, last, end_p, rel_tag);
		this->count(cur - static_cast<u32>(last - first));
	}

	void erase_fast(ptrdiff_t idx, const void* /*dummy*/, _scalar_ptr__tag, _relocable_ptr__tag)
	{
		const u32 cur = this->count();
		if (static_cast<u32>(idx) >= cur)
			return;
		if (static_cast<u32>(idx) + 1 < cur)
			u_memcpy(iat(static_cast<u32>(idx)), iat(cur - 1), ElemSize);
		this->count(cur - 1);
	}

	template <typename T, typename RelTag>
	void erase_fast(ptrdiff_t idx, const T* /*dummy*/, _non_scalar_ptr__tag, RelTag rel_tag)
	{
		const u32 cur = this->count();
		if (static_cast<u32>(idx) >= cur)
			return;
		T* arr = static_cast<T*>(this->array());
		_destroy(arr + idx);
		if (static_cast<u32>(idx) + 1 < cur)
			relocate_construct(arr + idx, arr + cur - 1, arr + cur, rel_tag);
		this->count(cur - 1);
	}

	void erase_swap(ptrdiff_t idx, const void* dummy, _scalar_ptr__tag tag, _relocable_ptr__tag rel_tag)
	{
		erase_fast(idx, dummy, tag, rel_tag);
	}

	template <typename T, typename RelTag>
	void erase_swap(ptrdiff_t idx, const T* /*dummy*/, _non_scalar_ptr__tag, RelTag)
	{
		const u32 cur = this->count();
		if (static_cast<u32>(idx) >= cur)
			return;
		T* arr = static_cast<T*>(this->array());
		if (static_cast<u32>(idx) + 1 < cur)
			u_swap(arr[idx], arr[cur - 1]);
		_destroy(arr + cur - 1);
		this->count(cur - 1);
	}

	void erase_tail(void* first, _scalar_ptr__tag)
	{
		this->count(static_cast<u32>(idiff(first, this->array())));
	}

	template <typename T>
	void erase_tail(T* first, _non_scalar_ptr__tag)
	{
		T* arr = static_cast<T*>(this->array());
		_destroy(first, arr + this->count());
		this->count(static_cast<u32>(first - arr));
	}
};
static_assert(sizeof(uvector_base<4, 4, vector_base<allocator_t<4, 4>, u16>>) == 32, "uvector_base must be 32 bytes");

// Typed vector wrapper over uvector_base.
template <typename T, typename Base>
class u_vector_base : public uvector_base<sizeof(T), alignof(T), Base>
{
	typedef uvector_base<sizeof(T), alignof(T), Base> inherited;

public:
	typedef T value_type;
	typedef T* iterator;
	typedef const T* const_iterator;
	typedef T& reference;
	typedef const T& const_reference;
	typedef typename Base::size_type size_type;
	typedef typename Base::allocator_type allocator_type;
	typedef ptrdiff_t difference_type;

	u_vector_base() : inherited() {}
	explicit u_vector_base(u32 n) : inherited() { resize(n); }
	u_vector_base(u32 n, const T& val) : inherited() { assign(n, val); }
	u_vector_base(const T* first, const T* last) : inherited() { assign(first, last); }
	u_vector_base(const T* first, u32 n) : inherited() { assign(first, n); }
	u_vector_base(const u_vector_base& other) : inherited() { assign(other); }
	u_vector_base(std::initializer_list<T> il) : inherited() { assign(il.begin(), il.end()); }

	~u_vector_base() { release(); }

	u_vector_base& operator=(const u_vector_base& other)
	{
		assign(other);
		return *this;
	}

	iterator begin() { return static_cast<T*>(this->array()); }
	const_iterator begin() const { return static_cast<const T*>(this->array()); }
	iterator end() { return static_cast<T*>(this->array()) + this->count(); }
	const_iterator end() const { return static_cast<const T*>(this->array()) + this->count(); }

	T* data() { return static_cast<T*>(this->array()); }
	const T* data() const { return static_cast<const T*>(this->array()); }

	reference front() { return *begin(); }
	const_reference front() const { return *begin(); }
	reference back() { return *(end() - 1); }
	const_reference back() const { return *(end() - 1); }

	reference at(u32 idx) { return begin()[idx]; }
	const_reference at(u32 idx) const { return begin()[idx]; }
	reference unsafe_at(u32 idx) { return begin()[idx]; }
	const_reference unsafe_at(u32 idx) const { return begin()[idx]; }

	reference operator[](u32 idx) { return begin()[idx]; }
	const_reference operator[](u32 idx) const { return begin()[idx]; }

	void clear(int free_mem = 0)
	{
		inherited::clear(free_mem, static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)));
	}
	void clear_and_free() { clear(1); }
	void clear_not_free() { clear(0); }
	void clear_and_reserve()
	{
		if (this->capacity() <= this->size() + (this->size() >> 2))
			clear_not_free();
		else
		{
			const u32 old = this->size();
			clear_and_free();
			reserve(old);
		}
	}

	void release()
	{
		inherited::release(static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)));
	}

	void shrink()
	{
		inherited::shrink(static_cast<const T*>(nullptr), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void shrink_to_fit() { shrink(); }

	void reserve(u32 n)
	{
		inherited::reserve(n, static_cast<const T*>(nullptr), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void reserve_grow(u32 n)
	{
		inherited::reserve_grow(n, static_cast<const T*>(nullptr), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	bool try_reserve(u32 n)
	{
		return inherited::try_reserve(n, static_cast<const T*>(nullptr), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void reserve_uninit(u32 n)
	{
		inherited::reserve_uninit(n, static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)));
	}

	void resize(u32 n)
	{
		inherited::resizee(n, static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void resize(u32 n, const T& val)
	{
		inherited::resize(n, &val, _ptr_cat(&val), _ptr_rel_cat(&val));
	}

	void push_back(const T& val)
	{
		inherited::push_back(&val, _ptr_cat(&val), _ptr_rel_cat(&val));
	}
	reference push_back()
	{
		inherited::push_backe(static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
		return back();
	}
	void push_back_swap(T& val)
	{
		inherited::push_back_swap(&val, _ptr_cat(&val), _ptr_rel_cat(&val));
	}
	template <typename... Args>
	reference emplace_back(Args&&... args)
	{
		const u32 cur = this->count();
		if (cur >= this->amount())
			reserve_grow(cur + 1);
		T* slot = begin() + cur;
		::new (static_cast<void*>(slot)) T(std::forward<Args>(args)...);
		this->count(cur + 1);
		return *slot;
	}

	void pop_back()
	{
		inherited::pop_back(static_cast<T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)));
	}

	void assign(const u_vector_base& other)
	{
		inherited::assign(other, static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)));
	}
	void assign(u32 n, const T& val)
	{
		inherited::assign(n, &val, _ptr_cat(&val));
	}
	void assign(const T* first, const T* last)
	{
		inherited::assign(first, last, static_cast<const T*>(nullptr), _ptr_cat(first));
	}
	void assign(const T* first, u32 n)
	{
		assign(first, first + n);
	}

	void append(const T* first, const T* last)
	{
		inherited::append(first, last, _ptr_cat(first), _ptr_rel_cat(first));
	}
	void append_erase(u_vector_base& other)
	{
		inherited::append_erase(other, static_cast<const T*>(nullptr), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}

	void insert(int idx, const T& val)
	{
		inherited::insert(static_cast<ptrdiff_t>(idx), &val, _ptr_cat(&val), _ptr_rel_cat(&val));
	}
	iterator insert(iterator pos, const T& val)
	{
		const ptrdiff_t idx = pos - begin();
		inherited::insert(idx, &val, _ptr_cat(&val), _ptr_rel_cat(&val));
		return begin() + idx;
	}
	void insert_after(int idx, const T& val)
	{
		insert(idx + 1, val);
	}

	void erase(int idx)
	{
		inherited::erase(static_cast<ptrdiff_t>(idx), static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	iterator erase(const_iterator pos)
	{
		const ptrdiff_t idx = pos - begin();
		inherited::erase(idx, static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
		return begin() + idx;
	}
	iterator erase(iterator first, iterator last)
	{
		const ptrdiff_t idx = first - begin();
		inherited::erase(first, last, _ptr_cat(first), _ptr_rel_cat(first));
		return begin() + idx;
	}

	void erase_fast(int idx)
	{
		inherited::erase_fast(static_cast<ptrdiff_t>(idx), static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void erase_fast(iterator pos) { erase_fast(static_cast<int>(pos - begin())); }

	void erase_swap(int idx)
	{
		inherited::erase_swap(static_cast<ptrdiff_t>(idx), static_cast<const T*>(nullptr), _ptr_cat(static_cast<const T*>(nullptr)), _ptr_rel_cat(static_cast<const T*>(nullptr)));
	}
	void erase_swap(iterator pos) { erase_swap(static_cast<int>(pos - begin())); }

	void erase_tail(iterator pos)
	{
		inherited::erase_tail(pos, _ptr_cat(pos));
	}

	T tempe() { return T(); }
};

template <typename T, typename Base>
inline bool operator==(const u_vector_base<T, Base>& a, const u_vector_base<T, Base>& b)
{
	if (a.size() != b.size())
		return false;
	for (u32 i = 0; i < a.size(); ++i)
		if (!(a[i] == b[i]))
			return false;
	return true;
}

template <typename T, typename Base>
inline bool operator!=(const u_vector_base<T, Base>& a, const u_vector_base<T, Base>& b)
{
	return !(a == b);
}

// Primary 2014 ABI dynamic vector (sizeof == 32).
template <typename T, template <size_t, size_t> class Allocator = allocator_t, typename SizeType = u16>
class u_vector : public u_vector_base<T, vector_base<Allocator<sizeof(T), alignof(T)>, SizeType>>
{
	typedef u_vector_base<T, vector_base<Allocator<sizeof(T), alignof(T)>, SizeType>> inherited;

public:
	u_vector() : inherited() {}
	explicit u_vector(u32 n) : inherited(n) {}
	u_vector(u32 n, const T& val) : inherited(n, val) {}
	u_vector(const T* first, const T* last) : inherited(first, last) {}
	u_vector(const T* first, u32 n) : inherited(first, n) {}
	u_vector(const u_vector& other) : inherited(other) {}
	u_vector(std::initializer_list<T> il) : inherited(il) {}
	~u_vector() = default;

	u_vector& operator=(const u_vector& other)
	{
		inherited::operator=(other);
		return *this;
	}

	void swap(u_vector& other)
	{
		std::swap(this->_array, other._array);
		std::swap(this->_capacity, other._capacity);
		std::swap(this->_size, other._size);
	}
};

template <typename T, template <size_t, size_t> class Allocator = allocator_t, typename SizeType = u16>
class u_vector16 : public u_vector<T, Allocator, SizeType>
{
public:
	using u_vector<T, Allocator, SizeType>::u_vector;
};

template <typename T, template <size_t, size_t> class Allocator = allocator_t, typename SizeType = u32>
class u_vector32 : public u_vector<T, Allocator, SizeType>
{
public:
	using u_vector<T, Allocator, SizeType>::u_vector;
};

template <typename T, u32 N, typename SizeType = u16>
class u_svector : public u_vector_base<T, svector_base<sizeof(T), alignof(T), N, SizeType>>
{
public:
	using u_vector_base<T, svector_base<sizeof(T), alignof(T), N, SizeType>>::u_vector_base;
};

template <typename T, u32 N, template <size_t, size_t> class Allocator = allocator_t, typename SizeType = u16>
class u_hvector : public u_vector_base<T, hvector_base<sizeof(T), alignof(T), N, Allocator, SizeType>>
{
public:
	using u_vector_base<T, hvector_base<sizeof(T), alignof(T), N, Allocator, SizeType>>::u_vector_base;
};

template <typename T, u32 N>
class u_sarray : public u_vector_base<T, sarray_base<sizeof(T), alignof(T), N>>
{
	typedef u_vector_base<T, sarray_base<sizeof(T), alignof(T), N>> inherited;
public:
	u_sarray() : inherited()
	{
		T* p = this->begin();
		for (u32 i = 0; i < N; ++i)
			_construct(p + i);
	}
};

static_assert(sizeof(u_vector<u32, allocator_t, u16>) == 32, "u_vector<u16> must be 32 bytes");
static_assert(sizeof(u_vector32<u32>) == 32, "u_vector32 must be 32 bytes");
static_assert(sizeof(u_vector16<u32>) == 32, "u_vector16 must be 32 bytes");

// Pool allocator used by gtl::shared_part_allocator, archive_stream_impl, archive_text_impl, vfs::package_cache::item (sizeof == 184).
template <typename T, u32 BlockSize, typename Lock = threading::spin_lock>
class segregated_storage : public Lock
{
	struct node { node* next; };

public:
	T* list = nullptr;
	u_hvector<T*, 16, allocator_t, u16> blocks;
	u32 counter = 0;

	segregated_storage() = default;

	~segregated_storage()
	{
		for (u32 i = 0; i < blocks.size(); ++i)
			u_abi_realloc(blocks[i], 0, alignof(T));
		blocks.clear(1);
		list = nullptr;
		counter = 0;
	}

	T* alloc()
	{
		this->lock();
		if (!list)
		{
			const size_t elem_sz = sizeof(T) >= sizeof(void*) ? sizeof(T) : sizeof(void*);
			T* block = static_cast<T*>(u_abi_realloc(nullptr, static_cast<u64>(BlockSize) * elem_sz, alignof(T)));
			blocks.push_back(block);
			u8* p = reinterpret_cast<u8*>(block);
			for (u32 i = 0; i + 1 < BlockSize; ++i)
				reinterpret_cast<node*>(p + i * elem_sz)->next = reinterpret_cast<node*>(p + (i + 1) * elem_sz);
			reinterpret_cast<node*>(p + (BlockSize - 1) * elem_sz)->next = nullptr;
			list = block;
		}
		T* res = list;
		list = reinterpret_cast<T*>(reinterpret_cast<node*>(res)->next);
		++counter;
		this->unlock();
		return res;
	}

	void free(T* ptr)
	{
		if (!ptr)
			return;
		this->lock();
		reinterpret_cast<node*>(ptr)->next = reinterpret_cast<node*>(list);
		list = ptr;
		--counter;
		this->unlock();
	}
};

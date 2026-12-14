#ifndef _STL_EXT_internal
#define _STL_EXT_internal

#include <algorithm>
#include <cctype>
#include <list>
#include <map>
#include <new>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

using std::swap;

// Standard-compliant engine allocator wrapper backed by global C++ new/delete operators.
template <class T>
class u_alloc
{
public:
	typedef size_t		size_type;
	typedef ptrdiff_t	difference_type;
	typedef T*			pointer;
	typedef const T*	const_pointer;
	typedef T&			reference;
	typedef const T&	const_reference;
	typedef T			value_type;

public:
	template <class _Other>
	struct rebind { typedef u_alloc<_Other> other; };

public:
	pointer address(reference _Val) const { return &_Val; }
	const_pointer address(const_reference _Val) const { return &_Val; }

	u_alloc() noexcept = default;
	u_alloc(const u_alloc<T>&) noexcept = default;
	template <class _Other>
	u_alloc(const u_alloc<_Other>&) noexcept {}

	template <class _Other>
	u_alloc<T>& operator=(const u_alloc<_Other>&) noexcept { return *this; }

	pointer allocate(size_type n, const void* = nullptr) const
	{
		if (n == 0)
			return nullptr;
		if (n > max_size())
			throw std::bad_alloc();
		return static_cast<pointer>(::operator new(n * sizeof(T)));
	}

	char* _charalloc(size_type n)
	{
		if (n == 0)
			return nullptr;
		return static_cast<char*>(::operator new(n));
	}

	void deallocate(pointer p, size_type) const noexcept
	{
		::operator delete(p);
	}

	void deallocate(void* p, size_type) const noexcept
	{
		::operator delete(p);
	}

	template <class U, class... Args>
	void construct(U* p, Args&&... args)
	{
		::new (static_cast<void*>(p)) U(std::forward<Args>(args)...);
	}

	template <class U>
	void destroy(U* p)
	{
		p->~U();
	}

	size_type max_size() const noexcept
	{
		const size_type count = static_cast<size_type>(-1) / sizeof(T);
		return (count > 0) ? count : 1;
	}
};

struct u_allocator
{
	template <typename T>
	struct helper
	{
		typedef u_alloc<T> result;
	};

	static void* alloc(const u32& n)
	{
		return ::operator new(static_cast<size_t>(n));
	}

	template <typename T>
	static void dealloc(T*& p) noexcept
	{
		::operator delete(p);
		p = nullptr;
	}
};

template <class _Ty, class _Other>
inline bool operator==(const u_alloc<_Ty>&, const u_alloc<_Other>&) noexcept { return true; }

template <class _Ty, class _Other>
inline bool operator!=(const u_alloc<_Ty>&, const u_alloc<_Other>&) noexcept { return false; }

class allocator_t {};

UCORE_API void* u_abi_realloc(void* p, u64 size, u64 align);

struct threading_rw_check
{
	struct state_holder
	{
		volatile long readers = 0;
		volatile long writers = 0;
		volatile long mt_writers = 0;
	} _state;
};

// 2014 ABI-compatible vector (sizeof == 32) matching u_vector32 / u_vector16 mangling.
template <typename T, typename Allocator = allocator_t, typename SizeType = u32>
class u_vector_abi
{
public:
	typedef T				value_type;
	typedef Allocator		allocator_type;
	typedef SizeType		size_type;
	typedef T*				iterator;
	typedef const T*		const_iterator;
	typedef T&				reference;
	typedef const T&		const_reference;

	T*						_array = nullptr;
	SizeType				_capacity = 0;
	SizeType				_size = 0;
	alignas(8) threading_rw_check _rw;

	u_vector_abi() = default;

	u_vector_abi(const u_vector_abi& other)
	{
		if (other._size)
		{
			reserve(other._size);
			for (SizeType i = 0; i < other._size; ++i)
				::new (static_cast<void*>(_array + i)) T(other._array[i]);
			_size = other._size;
		}
	}

	u_vector_abi& operator=(const u_vector_abi& other)
	{
		if (this != &other)
		{
			clear();
			reserve(other._size);
			for (SizeType i = 0; i < other._size; ++i)
				::new (static_cast<void*>(_array + i)) T(other._array[i]);
			_size = other._size;
		}
		return *this;
	}

	~u_vector_abi()
	{
		clear();
		if (_array)
		{
			u_abi_realloc(_array, 0, alignof(T));
			_array = nullptr;
		}
		_capacity = 0;
	}

	iterator begin() { return _array; }
	iterator end() { return _array + _size; }
	const_iterator begin() const { return _array; }
	const_iterator end() const { return _array + _size; }
	T* data() { return _array; }
	const T* data() const { return _array; }
	SizeType size() const { return _size; }
	SizeType capacity() const { return _capacity; }
	bool empty() const { return _size == 0; }
	reference operator[](SizeType i) { return _array[i]; }
	const_reference operator[](SizeType i) const { return _array[i]; }
	reference front() { return _array[0]; }
	const_reference front() const { return _array[0]; }
	reference back() { return _array[_size - 1]; }
	const_reference back() const { return _array[_size - 1]; }

	void clear()
	{
		for (SizeType i = 0; i < _size; ++i)
			_array[i].~T();
		_size = 0;
	}

	void reserve(SizeType new_cap)
	{
		if (new_cap <= _capacity)
			return;
		T* new_arr = static_cast<T*>(u_abi_realloc(nullptr, static_cast<u64>(new_cap) * sizeof(T), alignof(T)));
		for (SizeType i = 0; i < _size; ++i)
		{
			::new (static_cast<void*>(new_arr + i)) T(std::move(_array[i]));
			_array[i].~T();
		}
		if (_array)
			u_abi_realloc(_array, 0, alignof(T));
		_array = new_arr;
		_capacity = new_cap;
	}

	void push_back(const T& val)
	{
		if (_size >= _capacity)
			reserve(_capacity ? static_cast<SizeType>(_capacity * 2) : static_cast<SizeType>(4));
		::new (static_cast<void*>(_array + _size)) T(val);
		++_size;
	}

	void resize(SizeType new_size)
	{
		if (new_size < _size)
		{
			for (SizeType i = new_size; i < _size; ++i)
				_array[i].~T();
			_size = new_size;
		}
		else if (new_size > _size)
		{
			reserve(new_size);
			for (SizeType i = _size; i < new_size; ++i)
				::new (static_cast<void*>(_array + i)) T();
			_size = new_size;
		}
	}
	void erase(SizeType id)
	{
		std::move(_array + id + 1, _array + _size, _array + id);
		--_size;
	}
	void erase(iterator it) { erase(static_cast<SizeType>(it - begin())); }
	void insert(SizeType id, const_reference V)
	{
		std::move_backward(_array + id, _array + _size, _array + _size + 1);
		_array[id] = V;
		++_size;
	}
	void insert(iterator it, const_reference V) { insert(static_cast<SizeType>(it - begin()), V); }
};

template <typename T, typename Allocator = allocator_t, typename SizeType = u32>
class u_vector32 : public u_vector_abi<T, Allocator, SizeType>
{
public:
	using u_vector_abi<T, Allocator, SizeType>::u_vector_abi;
};

template <typename T, typename Allocator = allocator_t, typename SizeType = u16>
class u_vector16 : public u_vector_abi<T, Allocator, SizeType>
{
public:
	using u_vector_abi<T, Allocator, SizeType>::u_vector_abi;
};

static_assert(sizeof(u_vector32<int, allocator_t, u32>) == 32, "u_vector32 size must be 32");
static_assert(sizeof(u_vector16<int, allocator_t, u16>) == 32, "u_vector16 size must be 32");

// Engine vector wrapper adding 32-bit size() and explicit capacity-retention helpers.
template <typename T, typename allocator = u_alloc<T>, typename SizeType = void>
class u_vector : public std::vector<T, allocator>
{
private:
	typedef std::vector<T, allocator> inherited;

public:
	typedef allocator						allocator_type;
	using typename inherited::size_type;
	using typename inherited::reference;
	using typename inherited::const_reference;

public:
	u_vector() : inherited() {}
	u_vector(size_t _count, const T& _value) : inherited(_count, _value) {}
	explicit u_vector(size_t _count) : inherited(_count) {}

	u32 size() const { return static_cast<u32>(inherited::size()); }

	// Clears all elements and releases allocated storage.
	void clear_and_free()
	{
		inherited::clear();
		inherited::shrink_to_fit();
	}

	// Clears elements while preserving the allocated capacity buffer.
	void clear_not_free()
	{
		this->erase(this->begin(), this->end());
	}

	// Shrinks excess capacity if over 25% slack exists, otherwise clears in place.
	void clear_and_reserve()
	{
		if (this->capacity() <= (this->size() + this->size() / 4))
		{
			clear_not_free();
		}
		else
		{
			const u32 old = size();
			clear_and_free();
			this->reserve(old);
		}
	}

	void clear() { clear_not_free(); }

	const_reference operator[](size_type _Pos) const
	{
		VERIFY(_Pos < size());
		return *(this->begin() + _Pos);
	}

	reference operator[](size_type _Pos)
	{
		VERIFY(_Pos < size());
		return *(this->begin() + _Pos);
	}
};

template <typename T, typename SizeType>
class u_vector<T, allocator_t, SizeType> : public u_vector_abi<T, allocator_t, SizeType>
{
public:
	using u_vector_abi<T, allocator_t, SizeType>::u_vector_abi;
};

// vector<bool> specializations
template <>
class u_vector<bool, u_alloc<bool>, void> : public std::vector<bool, u_alloc<bool>>
{
private:
	typedef std::vector<bool, u_alloc<bool>> inherited;

public:
	u32 size() const { return static_cast<u32>(inherited::size()); }
	void clear() { this->erase(this->begin(), this->end()); }
};

template <typename allocator>
class u_vector<bool, allocator, void> : public std::vector<bool, allocator>
{
private:
	typedef std::vector<bool, allocator> inherited;

public:
	u32 size() const { return static_cast<u32>(inherited::size()); }
	void clear() { this->erase(this->begin(), this->end()); }
};

// stack
template <typename _Ty, class _C = u_vector<_Ty>>
class u_stack
{
public:
	typedef typename _C::allocator_type				allocator_type;
	typedef typename allocator_type::value_type		value_type;
	typedef typename allocator_type::size_type		size_type;

	allocator_type get_allocator() const { return c.get_allocator(); }
	bool empty() const { return c.empty(); }
	u32 size() const { return c.size(); }
	value_type& top() { return c.back(); }
	const value_type& top() const { return c.back(); }
	void push(const value_type& _X) { c.push_back(_X); }
	void pop() { c.pop_back(); }
	bool operator==(const u_stack<_Ty, _C>& _X) const { return c == _X.c; }
	bool operator!=(const u_stack<_Ty, _C>& _X) const { return !(*this == _X); }
	bool operator<(const u_stack<_Ty, _C>& _X) const { return c < _X.c; }
	bool operator>(const u_stack<_Ty, _C>& _X) const { return _X < *this; }
	bool operator<=(const u_stack<_Ty, _C>& _X) const { return !(_X < *this); }
	bool operator>=(const u_stack<_Ty, _C>& _X) const { return !(*this < _X); }

protected:
	_C c;
};

template <typename T, typename allocator = u_alloc<T>>
class u_list : public std::list<T, allocator>
{
public:
	u32 size() const { return static_cast<u32>(std::list<T, allocator>::size()); }
};

template <typename K, class P = std::less<K>, typename allocator = u_alloc<K>>
class u_set : public std::set<K, P, allocator>
{
public:
	u32 size() const { return static_cast<u32>(std::set<K, P, allocator>::size()); }
};

template <typename K, class P = std::less<K>, typename allocator = u_alloc<K>>
class u_multiset : public std::multiset<K, P, allocator>
{
public:
	u32 size() const { return static_cast<u32>(std::multiset<K, P, allocator>::size()); }
};

template <typename K, class V, class P = std::less<K>, typename allocator = u_alloc<std::pair<const K, V>>>
class u_map : public std::map<K, V, P, allocator>
{
public:
	u32 size() const { return static_cast<u32>(std::map<K, V, P, allocator>::size()); }
};

template <typename K, class V, class P = std::less<K>, typename allocator = u_alloc<std::pair<const K, V>>>
class u_multimap : public std::multimap<K, V, P, allocator>
{
public:
	u32 size() const { return static_cast<u32>(std::multimap<K, V, P, allocator>::size()); }
};

#endif

template <class _Ty1, class _Ty2>
inline std::pair<_Ty1, _Ty2> mk_pair(_Ty1 _Val1, _Ty2 _Val2)
{
	return std::pair<_Ty1, _Ty2>(std::move(_Val1), std::move(_Val2));
}

struct pred_str
{
	inline bool operator()(const char* x, const char* y) const
	{
		return std::string_view(x ? x : "") < std::string_view(y ? y : "");
	}
};

struct pred_stri
{
	inline bool operator()(const char* x, const char* y) const
	{
		const std::string_view sx(x ? x : "");
		const std::string_view sy(y ? y : "");
		return std::lexicographical_compare(
			sx.begin(), sx.end(),
			sy.begin(), sy.end(),
			[](unsigned char a, unsigned char b)
			{
				return std::tolower(a) < std::tolower(b);
			});
	}
};

// STL extensions
#define DEF_VECTOR(N,T)				typedef u_vector< T > N;		typedef N::iterator N##_it;
#define DEF_LIST(N,T)				typedef u_list< T > N;			typedef N::iterator N##_it;
#define DEF_MAP(N,K,T)				typedef u_map< K, T > N;		typedef N::iterator N##_it;

#define DEFINE_LIST(T,N,I)			typedef u_list< T > N;			typedef N::iterator I;
#define DEFINE_VECTOR(T,N,I)		typedef u_vector< T > N;		typedef N::iterator I;
#define DEFINE_MAP(K,T,N,I)			typedef u_map< K , T > N;		typedef N::iterator I;
#define DEFINE_MAP_PRED(K,T,N,I,P)	typedef u_map< K, T, P > N;	typedef N::iterator I;
#define DEFINE_MMAP(K,T,N,I)		typedef u_multimap< K, T > N;	typedef N::iterator I;
#define DEFINE_SVECTOR(T,C,N,I)		typedef svector< T, C > N;		typedef N::iterator I;
#define DEFINE_SET(T,N,I)			typedef u_set< T > N;			typedef N::iterator I;
#define DEFINE_SET_PRED(T,N,I,P)	typedef u_set< T, P > N;		typedef N::iterator I;
#define DEFINE_STACK(T,N)			typedef u_stack< T > N;

#include "u_svector.h"
#include "u_string.h"

// auxilary definition
DEFINE_VECTOR(bool, boolVec, boolIt);
DEFINE_VECTOR(BOOL, BOOLVec, BOOLIt);
DEFINE_VECTOR(BOOL*, LPBOOLVec, LPBOOLIt);
DEFINE_VECTOR(LPSTR, LPSTRVec, LPSTRIt);
DEFINE_VECTOR(LPCSTR, LPCSTRVec, LPCSTRIt);
DEFINE_VECTOR(u_string<32>, SStringVec, SStringVecIt);

DEFINE_VECTOR(s8, S8Vec, S8It);
DEFINE_VECTOR(s8*, LPS8Vec, LPS8It);
DEFINE_VECTOR(s16, S16Vec, S16It);
DEFINE_VECTOR(s16*, LPS16Vec, LPS16It);
DEFINE_VECTOR(s32, S32Vec, S32It);
DEFINE_VECTOR(s32*, LPS32Vec, LPS32It);
DEFINE_VECTOR(u8, U8Vec, U8It);
DEFINE_VECTOR(u8*, LPU8Vec, LPU8It);
DEFINE_VECTOR(u16, U16Vec, U16It);
DEFINE_VECTOR(u16*, LPU16Vec, LPU16It);
DEFINE_VECTOR(u32, U32Vec, U32It);
DEFINE_VECTOR(u32*, LPU32Vec, LPU32It);
DEFINE_VECTOR(float, FloatVec, FloatIt);
DEFINE_VECTOR(float*, LPFloatVec, LPFloatIt);
DEFINE_VECTOR(int, IntVec, IntIt);
DEFINE_VECTOR(int*, LPIntVec, LPIntIt);

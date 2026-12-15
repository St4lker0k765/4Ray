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

#include "u_vector_base.h"

// stack
template <typename _Ty, class _C = u_vector<_Ty>>
class u_stack
{
public:
	typedef typename _C::allocator_type				allocator_type;
	typedef typename _C::value_type					value_type;
	typedef typename _C::size_type					size_type;

	bool empty() const { return c.empty(); }
	u32 size() const { return c.size(); }
	value_type& top() { return c.back(); }
	const value_type& top() const { return c.back(); }
	void push(const value_type& _X) { c.push_back(_X); }
	void pop() { c.pop_back(); }
	bool operator==(const u_stack<_Ty, _C>& _X) const { return c == _X.c; }
	bool operator!=(const u_stack<_Ty, _C>& _X) const { return !(*this == _X); }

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

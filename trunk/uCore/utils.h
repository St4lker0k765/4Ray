#pragma once

#include <new>
#include <type_traits>
#include <utility>
#include "memmove.h"

// Tag types matching original 2014 uCore_m.dll ABI mangling.
struct _scalar_ptr__tag {};
struct _non_scalar_ptr__tag {};
struct _relocable_ptr__tag {};
struct _non_relocable_ptr__tag {};

// Marker type used in uCore_m.dll explicit u_vector exports.
struct non_relocable_type {};

template <typename T>
struct is_relocable
{
	static constexpr bool value = std::is_trivially_copyable_v<T>;
};

template <>
struct is_relocable<non_relocable_type>
{
	static constexpr bool value = false;
};

template <typename T>
inline auto _ptr_cat(const T*)
{
	if constexpr (std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T> && is_relocable<T>::value)
		return _scalar_ptr__tag{};
	else
		return _non_scalar_ptr__tag{};
}

template <typename T>
inline auto _ptr_rel_cat(const T*)
{
	if constexpr (is_relocable<T>::value)
		return _relocable_ptr__tag{};
	else
		return _non_relocable_ptr__tag{};
}

template <typename T>
inline void _construct(T* p)
{
	::new (static_cast<void*>(p)) T();
}

template <typename T, typename U>
inline void _construct(T* p, const U& val)
{
	::new (static_cast<void*>(p)) T(val);
}

template <typename T>
inline void _destroy(T* p)
{
	if constexpr (!std::is_trivially_destructible_v<T>)
		p->~T();
}

template <typename T>
inline void _destroy(T* first, T* last)
{
	if constexpr (!std::is_trivially_destructible_v<T>)
	{
		for (; first != last; ++first)
			first->~T();
	}
}

template <typename T>
inline void _Copy_opt(const T* first, const T* last, T* dest, _scalar_ptr__tag)
{
	if (first < last)
		u_memmove(dest, first, static_cast<size_t>(last - first) * sizeof(T));
}

template <typename T>
inline void _Copy_opt(const T* first, const T* last, T* dest, _non_scalar_ptr__tag)
{
	for (; first != last; ++first, ++dest)
		*dest = *first;
}

template <typename T>
inline void _copy_opt(const T* first, const T* last, T* dest)
{
	_Copy_opt(first, last, dest, _ptr_cat(first));
}

template <typename T>
inline void _uninitialized_copy_opt(const T* first, const T* last, T* dest, _scalar_ptr__tag)
{
	if (first < last)
		u_memmove(dest, first, static_cast<size_t>(last - first) * sizeof(T));
}

template <typename T>
inline void _uninitialized_copy_opt(const T* first, const T* last, T* dest, _non_scalar_ptr__tag)
{
	for (; first != last; ++first, ++dest)
		_construct(dest, *first);
}

template <typename T>
inline void relocate_construct(T* dest, T* first, T* last, _relocable_ptr__tag)
{
	if (first < last)
		u_memmove(dest, first, static_cast<size_t>(last - first) * sizeof(T));
}

template <typename T>
inline void relocate_construct(T* dest, T* first, T* last, _non_relocable_ptr__tag)
{
	for (; first != last; ++first, ++dest)
	{
		_construct(dest, *first);
		_destroy(first);
	}
}

template <typename T>
inline void relocate_move_backward(T* dest_end, T* first, T* last, _relocable_ptr__tag)
{
	if (first < last)
	{
		const size_t n = static_cast<size_t>(last - first);
		u_memmove(dest_end - n, first, n * sizeof(T));
	}
}

template <typename T>
inline void relocate_move_backward(T* dest_end, T* first, T* last, _non_relocable_ptr__tag)
{
	while (last != first)
	{
		--last;
		--dest_end;
		_construct(dest_end, *last);
		_destroy(last);
	}
}

template <typename T>
inline void u_swap(T& a, T& b)
{
	std::swap(a, b);
}

// Global pair struct matching original 2014 uCore_m.dll ABI mangling (struct pair<T1, T2>).
template <typename T1, typename T2>
struct pair
{
	T1 first;
	T2 second;

	pair() : first(), second() {}
	pair(const T1& a, const T2& b) : first(a), second(b) {}
	pair(T1&& a, T2&& b) : first(std::move(a)), second(std::move(b)) {}
};

template <typename T1, typename T2>
inline pair<T1, T2> make_pair(const T1& a, const T2& b)
{
	return pair<T1, T2>(a, b);
}

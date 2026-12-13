#pragma once

#include <algorithm>
#include <utility>

// Fixed-capacity stack/inline vector holding up to dim elements without heap allocation.
template <class T, const int dim>
class svector
{
public:
	typedef size_t				size_type;
	typedef T					value_type;
	typedef value_type*			iterator;
	typedef const value_type*	const_iterator;
	typedef value_type&			reference;
	typedef const value_type&	const_reference;

private:
	value_type	array[dim];
	u32			count;

public:
	svector() : count(0) {}
	svector(const_iterator p, int c) : count(0) { assign(p, c); }

	inline iterator begin() { return array; }
	inline iterator end() { return array + count; }
	inline const_iterator begin() const { return array; }
	inline const_iterator end() const { return array + count; }
	inline u32 size() const { return count; }
	inline void clear() { count = 0; }
	inline void resize(int c) { VERIFY(c >= 0 && c <= dim); count = static_cast<u32>(c); }
	inline void reserve(int) {}

	inline void push_back(const_reference e) { VERIFY(count < static_cast<u32>(dim)); array[count++] = e; }
	inline void pop_back() { VERIFY(count > 0); --count; }

	inline reference operator[](u32 id) { VERIFY(id < count); return array[id]; }
	inline const_reference operator[](u32 id) const { VERIFY(id < count); return array[id]; }

	inline reference front() { VERIFY(count > 0); return array[0]; }
	inline reference back() { VERIFY(count > 0); return array[count - 1]; }
	// Returns writable reference to the next uninitialized/tail slot without incrementing count.
	inline reference last() { VERIFY(count < static_cast<u32>(dim)); return array[count]; }
	inline const_reference front() const { VERIFY(count > 0); return array[0]; }
	inline const_reference back() const { VERIFY(count > 0); return array[count - 1]; }
	inline const_reference last() const { VERIFY(count < static_cast<u32>(dim)); return array[count]; }
	// Increments active element count after writing directly to last().
	inline void inc() { VERIFY(count < static_cast<u32>(dim)); ++count; }
	inline bool empty() const { return count == 0; }

	inline void erase(u32 id)
	{
		VERIFY(id < count);
		std::move(array + id + 1, array + count, array + id);
		--count;
	}
	inline void erase(iterator it) { erase(static_cast<u32>(it - begin())); }

	inline void insert(u32 id, const_reference V)
	{
		VERIFY(count < static_cast<u32>(dim) && id <= count);
		std::move_backward(array + id, array + count, array + count + 1);
		array[id] = V;
		++count;
	}

	// Replaces elements with c items copied from range starting at p.
	inline void assign(const_iterator p, int c)
	{
		VERIFY(c >= 0 && c <= dim);
		if (c > 0)
		{
			VERIFY(p != nullptr);
			std::copy_n(p, static_cast<size_t>(c), array);
		}
		count = static_cast<u32>(c);
	}

	inline bool equal(const svector<value_type, dim>& base) const
	{
		return size() == base.size() && std::equal(begin(), end(), base.begin());
	}
};

template <class T, int dim, typename SizeType = u32>
class u_svector
{
public:
	T array[dim];
	SizeType count = 0;

	u_svector() = default;
	SizeType size() const { return count; }
	void clear() { count = 0; }
	void push_back(const T& v)
	{
		if (count < dim)
			array[count++] = v;
	}
	T& operator[](SizeType i) { return array[i]; }
	const T& operator[](SizeType i) const { return array[i]; }
};

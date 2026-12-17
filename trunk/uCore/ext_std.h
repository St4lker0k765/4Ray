#pragma once

#include <array>

// Token type definition
struct UCORE_API u_token
{
	LPCSTR	name;
	int		id;
};

struct thread_unsafe_incdec {};

// Fixed-size power-of-two ring buffer used by taskpool and mem_debugger queues.
template <class T, const int shift, typename IncDec = thread_unsafe_incdec>
struct circular_buffer
{
	static constexpr u32 capacity = 1u << shift;
	static constexpr u32 mask = capacity - 1u;

	u32 readptr = 0;
	u32 writeptr = 0;
	u32 counter = 0;
	u_sarray<T, capacity> buffer;

	bool empty() const { return counter == 0; }

	bool read(T* e)
	{
		if (!counter)
			return false;

		*e = buffer[readptr];
		readptr = (readptr + 1u) & mask;
		--counter;
		return true;
	}

	bool write_head(const T* e)
	{
		if (counter == capacity)
			return false;

		readptr = (readptr - 1u) & mask;
		buffer[readptr] = *e;
		++counter;
		return true;
	}

	bool write_tail(const T* e)
	{
		if (counter == capacity)
			return false;

		buffer[writeptr] = *e;
		writeptr = (writeptr + 1u) & mask;
		++counter;
		return true;
	}

	template <typename Pred>
	int exist_if(Pred pred) const
	{
		for (u32 i = 0; i < counter; ++i)
		{
			if (pred(buffer[(readptr + i) & mask]))
				return 1;
		}
		return 0;
	}

	template <typename Fn>
	void for_each(Fn fn)
	{
		for (u32 i = 0; i < counter; ++i)
			fn(buffer[(readptr + i) & mask]);
	}
};

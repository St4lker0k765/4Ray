#pragma once
#include <new>

#include "object_type_traits.h"
#include "../u_vector_base.h"

namespace gtl
{
	struct intrusive_base
	{
		struct shared_part
		{
			intrusive_base* _self = nullptr;
			volatile long _ref_count = 0;
			void(__fastcall* _on_change)(int, int) = nullptr;
		};

		struct shared_part_mt : public shared_part
		{
		};

		shared_part_mt* _shared_part_mt = nullptr;
		threading::spin_lock _shared_lock;
		volatile long _ref_count = 0;

		intrusive_base() = default;

		template <typename T>
		static inline void _release(T* object)
		{
			delete object;
		}
	};

	template <typename base_type>
	struct thread_safe_inc_dec
	{
		static inline void increment(base_type* object)
		{
			_InterlockedIncrement(&object->_ref_count);
		}
		static inline long decrement(base_type* object)
		{
			return _InterlockedDecrement(&object->_ref_count);
		}
	};

	template <typename base_type>
	struct thread_unsafe_inc_dec
	{
		static inline void increment(base_type* object)
		{
			++object->_ref_count;
		}
		static inline long decrement(base_type* object)
		{
			return --object->_ref_count;
		}
	};

	template <typename ptr_type, typename inc_dec_type>
	class intrusive_default_functionality
	{
	};

	struct getter
	{
	};

	template <
		typename object_type,
		typename base_type = intrusive_base,
		template <typename, typename> class functionality = intrusive_default_functionality,
		typename inc_dec = thread_safe_inc_dec<base_type>>
	class intrusive_ptr : public functionality<intrusive_ptr<object_type, base_type, functionality, inc_dec>, inc_dec>
	{
	private:
		typedef intrusive_ptr<object_type, base_type, functionality, inc_dec> self_type;
		typedef const object_type* (intrusive_ptr::* unspecified_bool_type)() const;
		object_type* _object = nullptr;

		inline void dec()
		{
			if (!_object)
				return;
			if (inc_dec::decrement(static_cast<base_type*>(_object)) == 0)
			{
				base_type::_release(_object);
				_object = nullptr;
			}
		}

	public:
		intrusive_ptr() = default;
		intrusive_ptr(object_type* rhs) { set(rhs); }
		intrusive_ptr(self_type const& rhs) { set(rhs); }
		~intrusive_ptr() { dec(); }

		self_type& operator=(object_type* rhs) { set(rhs); return *this; }
		self_type& operator=(self_type const& rhs) { set(rhs); return *this; }
		object_type& operator*() const { VERIFY(_object); return *_object; }
		object_type* operator->() const { VERIFY(_object); return _object; }
		bool operator!() const { return !_object; }
		operator unspecified_bool_type() const { return (!_object ? nullptr : static_cast<unspecified_bool_type>(&intrusive_ptr::get)); }

		void swap(self_type& rhs)
		{
			object_type* tmp = _object;
			_object = rhs._object;
			rhs._object = tmp;
		}

		bool equal(const self_type& rhs) const { return _object == rhs._object; }

		void set(object_type* rhs)
		{
			if (_object == rhs)
				return;
			if (rhs)
				inc_dec::increment(static_cast<base_type*>(rhs));
			dec();
			_object = rhs;
		}

		void set(self_type const& rhs) { set(rhs._object); }
		const object_type* get() const { return _object; }
		object_type* get() { return _object; }
	};

	template <typename object_type, typename base_type, template <typename, typename> class functionality, typename inc_dec>
	inline bool operator==(intrusive_ptr<object_type, base_type, functionality, inc_dec> const& a,
		intrusive_ptr<object_type, base_type, functionality, inc_dec> const& b)
	{
		return a.get() == b.get();
	}

	template <typename object_type, typename base_type, template <typename, typename> class functionality, typename inc_dec>
	inline bool operator!=(intrusive_ptr<object_type, base_type, functionality, inc_dec> const& a,
		intrusive_ptr<object_type, base_type, functionality, inc_dec> const& b)
	{
		return a.get() != b.get();
	}

	template <typename object_type, typename base_type, template <typename, typename> class functionality, typename inc_dec>
	inline bool operator<(intrusive_ptr<object_type, base_type, functionality, inc_dec> const& a,
		intrusive_ptr<object_type, base_type, functionality, inc_dec> const& b)
	{
		return a.get() < b.get();
	}

	template <typename object_type, typename base_type, template <typename, typename> class functionality, typename inc_dec>
	inline void swap(intrusive_ptr<object_type, base_type, functionality, inc_dec>& lhs,
		intrusive_ptr<object_type, base_type, functionality, inc_dec>& rhs)
	{
		lhs.swap(rhs);
	}

	template <
		typename object_type,
		typename base_type = intrusive_base,
		typename shared_part_type = intrusive_base::shared_part_mt,
		typename getter_type = getter>
	struct weak_ptr
	{
		shared_part_type* _shared_part = nullptr;
	};

	extern UCORE_API segregated_storage<intrusive_base::shared_part_mt, 512, threading::spin_lock> shared_part_allocator;
}

static_assert(sizeof(gtl::intrusive_base) == 16, "gtl::intrusive_base must be 16 bytes");

class UCORE_API intrusive_base_pool : public gtl::intrusive_base
{
public:
	intrusive_base_pool();

	static void* operator new(size_t size);
	static void* operator new(size_t size, std::align_val_t align);
	static void* operator new(size_t, void* ptr) noexcept { return ptr; }
	static void* operator new(size_t, std::align_val_t, void* ptr) noexcept { return ptr; }
	static void operator delete(void* ptr);
	static void operator delete(void* ptr, std::align_val_t) noexcept;
	static void operator delete(void*, void*) noexcept {}
	static void operator delete(void*, std::align_val_t, void*) noexcept {}

	template <typename T>
	static inline void _release(T* object)
	{
		object->destroy_me();
	}

	virtual void destroy_me() = 0;
protected:
	virtual ~intrusive_base_pool();
};
static_assert(sizeof(intrusive_base_pool) == 24, "intrusive_base_pool must be 24 bytes");
static_assert(sizeof(segregated_storage<gtl::intrusive_base::shared_part_mt, 512, threading::spin_lock>) == 184, "segregated_storage must be 184 bytes");

using gtl::intrusive_base;
using gtl::intrusive_ptr;

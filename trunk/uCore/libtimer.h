#pragma once

namespace timing 
{
	class UCORE_API timer
	{
		protected:
			u64 _start = 0;
		public:
			timer();
			void start();
			u64 get_elapsed_us() const;
			u64 get_elapsed_ticks() const;
			float get_elapsed_sec() const;
			u32 get_elapsed_ms() const;
	};
}

#pragma once

#include <algorithm>
#include <utility>
#include "gtl/intrusive_ptr.h"

#define chunk_data_id 1
#define chunk_stable 2
#define WHASH_SIZE 61

// String table for binary archives: deduplicates shared strings during write and maps IDs back on read.
class archive_stable : public intrusive_base
{
protected:
	u32 windex = 0;
	u_vector<pair<str_shared, u32>, allocator_t, u16> whash[WHASH_SIZE];
	u_vector<str_shared, allocator_t, u16> rtable;
public:
	void check_end()
	{
		R_ASSERT2(rtable.empty(), "call read_end first");
		R_ASSERT2(!windex, "call write_end first");
	}

	u64 crc2crc(const u32 crc) const
	{
		return crc | HIWORD(crc);
	}

	const str_shared read(u32 id)
	{
		return rtable[id];
	}

	bool read_begin(vfs::ireader r)
	{
		check_end();
		if (r.length() < 20)
			return false;

		const u32 pos = r.tell();
		u32 data_size = 0;
		if (!r.chunk_try_open_at_current_position(chunk_data_id, &data_size) ||
			data_size + pos >= r.length() - 12)
		{
			r.seek(pos);
			return false;
		}

		r.advance(static_cast<int>(data_size));
		u32 stable_size = 0;
		if (r.chunk_try_open_at_current_position(chunk_stable, &stable_size))
		{
			rtable.resize(r.r_u32());
			for (u32 i = 0; i < rtable.size(); ++i)
				r.r_stringz(rtable[i], default_string);

			r.seek(pos);
			R_ASSERT(r.chunk_try_open_at_current_position(chunk_data_id, &data_size));
			return true;
		}

		r.seek(pos);
		return false;
	}

	void read_end(vfs::ireader*)
	{
		rtable.clear();
	}

	// Interns string s into the write table and returns its stable string ID.
	size_t write(const str_shared s)
	{
		const u32 crc_val = s._get() ? s._get()->crc : 0;
		const u32 bucket = static_cast<u32>(crc2crc(crc_val) % WHASH_SIZE);
		auto& vec = whash[bucket];
		for (u32 i = 0; i < vec.size(); ++i)
		{
			if (vec[i].first == s)
				return vec[i].second;
		}

		const u32 id = windex++;
		vec.push_back(pair<str_shared, u32>(s, id));
		return id;
	}

	void write_begin(vfs::iwriter& w)
	{
		check_end();
		w.chunk_open(chunk_data_id);
	}

	// Closes data chunk, writes sorted string table chunk, and resets write state.
	void write_end(vfs::iwriter* w)
	{
		R_ASSERT(w);
		w->chunk_close();
		w->chunk_open(chunk_stable);

		u_vector<pair<str_shared, u32>> entries;
		entries.reserve(windex);

		for (u32 b = 0; b < WHASH_SIZE; ++b)
		{
			for (u32 i = 0; i < whash[b].size(); ++i)
				entries.push_back(whash[b][i]);
			whash[b].clear();
		}

		std::sort(entries.begin(), entries.end(),
			[](const pair<str_shared, u32>& a, const pair<str_shared, u32>& b)
			{
				return a.second < b.second;
			});

		w->w_u32(entries.size());
		for (u32 i = 0; i < entries.size(); ++i)
		{
			R_ASSERT(i == entries[i].second);
			w->w_stringz(entries[i].first);
		}

		windex = 0;
		w->chunk_close();
	}
};
static_assert(sizeof(archive_stable) == 2008, "archive_stable must be 2008 bytes");

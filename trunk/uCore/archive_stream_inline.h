#pragma once

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_debug_info_impl(u64 fl, const char* key, const char* type_info)
{
	R_ASSERT(this->reading());
	if (!debug_mode())
		return;

	u_string key_r;
	r_stringz(fl, key_r);
	if (key && *key && std::strcmp(key_r.c_str(), key) != 0)
		debug::fatal("archive_stream: [key_r: %s != key: %s]", key_r.c_str(), key);

	u_string type_info_r;
	r_stringz(fl, type_info_r);
	if (type_info && std::strcmp(type_info_r.c_str(), type_info) != 0)
		debug::fatal("archive_stream: [key_r(type_info_r): %s(%s) != key(type_info): %s(%s)]",
			key_r.c_str(), type_info_r.c_str(), key ? key : "", type_info);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_debug_info_impl(u64 fl, const char* key, const char* type_info)
{
	R_ASSERT(this->writing());
	if (debug_mode())
	{
		w_stringz(fl, key);
		w_stringz(fl, type_info);
	}
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_stringz(u64 fl, str_shared& p, str_type t)
{
	R_ASSERT(!stable_mode() || _stable);
	if (!stable_mode())
	{
		reader(fl).r_stringz(p, t);
		return;
	}
	const u32 id = reader(fl).r_u32();
	const str_shared s = _stable->read(id);
	if (s._get() && s._get()->str_type != t)
	{
		const char* val = s._get()->value;
		p = str_shared(val ? val : "");
	}
	else
	{
		p = s;
	}
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_stringz(u64 fl, const str_shared& p)
{
	R_ASSERT(!stable_mode() || _stable);
	if (!stable_mode())
	{
		writer(fl).w_stringz(const_cast<str_shared&>(p));
		return;
	}
	const u32 id = static_cast<u32>(_stable->write(p));
	writer(fl).w_u32(id);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::read_begin(vfs::ireader* data, const vfs::reader_base& reader_in, archive_stable* stable)
{
	R_ASSERT(!_write_chunks_opened[0]);
	vfs::ireader local;
	static_cast<vfs::reader_base&>(local) = reader_in;
	this->force_read_mode();

	if (!plain_mode())
	{
		_modes.flags = local.r_u8();
		multi_chunk((_modes.flags & archive_def::emode_multi_chunk) != 0);
	}

	_stable = stable;
	if (stable_mode())
	{
		if (!stable)
			_stable = u_new<archive_stable>();
		if (!_stable || (_stable->m_ref_count == 1 && !_stable->read_begin(local)))
		{
			_modes.set(archive_def::emode_stable, false);
			_stable = nullptr;
		}
	}
	else
	{
		_modes.set(archive_def::emode_stable, false);
		_stable = nullptr;
	}

	if (multi_chunk())
	{
		if (!local.chunk_try_open_at_current_position(arch_chunk_id(0), &_readers[0]))
		{
			_reader_datas[1] = data;
			static_cast<vfs::reader_base&>(_readers[0]) = static_cast<const vfs::reader_base&>(local);
			return;
		}
		_reader_datas[0] = data;
		_reader_datas[1] = data;
	}
	else
	{
		_reader_datas[0] = data;
		static_cast<vfs::reader_base&>(_readers[0]) = static_cast<const vfs::reader_base&>(local);
	}
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::read_begin(u32 arch_chunk_idx, const vfs::reader_base& reader_in, archive& iparent, u64 fl, const char* key)
{
	R_ASSERT(arch_chunk_idx < max_chunks);
	R_ASSERT(arch_chunk_idx > 0 || !_write_chunks_opened[0]);
	auto& parent = static_cast<archive_stream<Derived, Base>&>(iparent);
	_stable = parent._stable;
	_multi_chunk = parent._multi_chunk;
	_modes = parent._modes;
	if (arch_chunk_idx == 0)
	{
		_readers = parent._readers;
		_reader_datas = parent._reader_datas;
	}

	static_cast<vfs::reader_base&>(_readers[arch_chunk_idx]) = reader_in;
	_reader_datas[arch_chunk_idx] = parent._reader_datas[arch_chunk_idx];

	if (!multi_chunk())
		_modes.flags = _readers[arch_chunk_idx].r_u8();

	this->force_read_mode();
	if (debug_mode())
	{
		char chunk_name[1024]{};
		r_stringz(fl, chunk_name, sizeof(chunk_name));
		R_ASSERT(!key || !*key || std::strcmp(key, chunk_name) == 0);
	}
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_stable> archive_stream<Derived, Base>::read_end()
{
	if (!this->reading())
		return nullptr;

	if (_stable && _stable->m_ref_count == 1)
	{
		_stable->read_end(&_readers[0]);
		intrusive_ptr<archive_stable> res = _stable;
		_stable = nullptr;
		return res;
	}
	return nullptr;
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::write_begin(vfs::iwriter* data, archive_stable* stable)
{
	R_ASSERT(!_write_chunks_opened[0]);
	R_ASSERT(!_subsection);
	this->force_write_mode();
	if (!plain_mode())
		data->w_u8(_modes.flags);

	multi_chunk((_modes.flags & archive_def::emode_multi_chunk) != 0);
	_stable = stable;
	if (stable_mode())
	{
		if (!stable)
			_stable = u_new<archive_stable>();
		if (_stable && _stable->m_ref_count == 1)
		{
			_stable->check_end();
			_stable->write_begin(*data);
		}
	}
	else
	{
		_stable = nullptr;
	}

	if (multi_chunk())
		data->chunk_open(arch_chunk_id(0));

	_writer_datas[0] = data;
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::write_begin(u32 arch_chunk_idx, vfs::iwriter* data, archive& iparent, u64 fl, const char* key)
{
	R_ASSERT(arch_chunk_idx == 0);
	_subsection = true;
	auto& parent = static_cast<archive_stream<Derived, Base>&>(iparent);
	_stable = parent._stable;
	_multi_chunk = parent._multi_chunk;
	_modes = parent._modes;
	_writer_datas = parent._writer_datas;
	_writer_datas[arch_chunk_idx] = data;
	R_ASSERT(!_write_chunks_opened[arch_chunk_idx]);
	this->force_write_mode();
	if (!multi_chunk() && !plain_mode())
		writer_idx(arch_chunk_idx).w_u8(_modes.flags);

	_write_chunks_opened[arch_chunk_idx] = true;
	if (debug_mode())
		w_stringz(fl, key);
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_stable> archive_stream<Derived, Base>::write_end()
{
	if (!this->writing())
		return nullptr;

	if (!_subsection && multi_chunk())
		writer_idx(0).chunk_close();

	if (_stable && _stable->m_ref_count == 1)
	{
		_stable->write_end(&writer_idx(0));
		intrusive_ptr<archive_stable> res = _stable;
		_stable = nullptr;
		return res;
	}
	return nullptr;
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_stable> archive_stream<Derived, Base>::op_end()
{
	return this->reading() ? read_end() : write_end();
}

template <typename Derived, typename Base>
inline archive_stream<Derived, Base>::~archive_stream()
{
	if (this->_mode == archive_def::write && _write_chunks_opened[0])
		writer_idx(0).chunk_close();
	op_end();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::skip_section(u64 fl, const char* key)
{
	R_ASSERT2(!plain_mode(), "cannot skip anything in plain mode");
	R_ASSERT2(!no_sections_mode(), "cannot skip anything in no-sections mode");
	if (no_sections_mode())
		debug::fatal("cannot skip section [%s] in no-sections mode", key);
	reader(fl).chunk_skip_at_current_position(key_crc(key));
}

template <typename Derived, typename Base>
inline ARCHIVE_PTR archive_stream<Derived, Base>::do_r_section_s(archive* arch, u64 fl, const char* key)
{
	R_ASSERT(this->reading());
	if (plain_mode())
		return arch;

	if (no_sections_mode())
	{
		if (is_empty())
			return nullptr;
		r_debug_info(fl, key, "section");
		return arch;
	}

	const u32 chunk_idx = flag_to_save_chunk(fl);
	const u32 id = key_crc(key);
	vfs::ireader& rd = reader_idx(chunk_idx);
	vfs::ireader sub_reader;
	archive_stream_impl* sub = nullptr;
	if (rd.elapsed() > 0 && rd.chunk_open_at_current_position(id, &sub_reader))
		sub = archive_stream_impl::create(chunk_idx, sub_reader, *arch, fl, key);

	if (!sub)
		R_ASSERT(!key || !*key);
	return sub;
}

template <typename Derived, typename Base>
inline ARCHIVE_PTR archive_stream<Derived, Base>::do_w_section_s(archive* arch, u64 fl, const char* key, const char*)
{
	R_ASSERT(this->writing());
	if (plain_mode())
		return arch;

	if (no_sections_mode())
	{
		w_debug_info(fl, key, "section");
		return arch;
	}

	const u32 chunk_idx = flag_to_save_chunk(fl);
	const u32 id = key_crc(key);
	writer_idx(chunk_idx).chunk_open(id);
	return archive_stream_impl::create(chunk_idx, _writer_datas[chunk_idx], *arch, fl, key);
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_array_base<archive>>* archive_stream<Derived, Base>::r_array_s(u64 fl, const char* key, const char* value_key_format, bool sort_needed)
{
	r_debug_info(fl, key, "array");
	ARCHIVE_PTR sec = r_section_s(fl, key);
	if (!sec)
		return nullptr;

	ArchiveArrBase* arr = debug_mode()
		? static_cast<ArchiveArrBase*>(archive_array_stream<archive, 1>::create(sec, fl, 0, true, sort_needed))
		: static_cast<ArchiveArrBase*>(archive_array_stream<archive, 0>::create(sec, fl, 0, true, sort_needed));
	arr->_key_format = value_key_format;
	++arr->m_ref_count;
	return reinterpret_cast<intrusive_ptr<archive_array_base<archive>>*>(arr);
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_array_base<archive>>* archive_stream<Derived, Base>::r_array_i_s(u64 fl, const char* value_key_format, bool sort_needed)
{
	ArchiveArrBase* arr = debug_mode()
		? static_cast<ArchiveArrBase*>(archive_array_stream<archive, 1>::create(this, fl, 0, true, sort_needed))
		: static_cast<ArchiveArrBase*>(archive_array_stream<archive, 0>::create(this, fl, 0, true, sort_needed));
	arr->_key_format = value_key_format;
	++arr->m_ref_count;
	return reinterpret_cast<intrusive_ptr<archive_array_base<archive>>*>(arr);
}

template <typename Derived, typename Base>
inline ArchiveArrBase archive_stream<Derived, Base>::w_array_s(
	u64 fl, const char* key, const char* caption, u32 size,
	const char* value_key_format, const char* value_caption_format,
	const fastdelegate::FastDelegate2<u32, u32, void>*,
	const fastdelegate::FastDelegate2<u32, u32, void>*)
{
	w_debug_info(fl, key, "array");
	ARCHIVE_PTR sec = w_section_s(fl, key, caption);
	R_ASSERT(sec);
	archive_array_base<archive> res;
	res.construct(sec, fl);
	sec->w_u32(fl, "count", nullptr, size, 0, u32(-1), 0);
	res._count = size;
	res._key_format = value_key_format;
	res._caption_format = value_caption_format;
	return res;
}

template <typename Derived, typename Base>
inline ArchiveArrBase archive_stream<Derived, Base>::w_array_i_s(
	u64 fl, u32 size, const char* value_key_format, const char* value_caption_format,
	const fastdelegate::FastDelegate2<u32, u32, void>*,
	const fastdelegate::FastDelegate2<u32, u32, void>*)
{
	archive_array_base<archive> res;
	res.construct(this, fl);
	this->w_u32(fl, "count", nullptr, size, 0, u32(-1), 0);
	res._count = size;
	res._key_format = value_key_format;
	res._caption_format = value_caption_format;
	return res;
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_u8_array(u64 fl, const char* key, u8* arr, u32* arr_size)
{
	r_debug_info(fl, key, "u8_array");
	const u32 count = reader(fl).r_u32();
	if (arr_size)
		*arr_size = count;
	if (arr && count)
		reader(fl).r(arr, count);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_u8_array(u64 fl, const char* key, u_vector<u8>* arr)
{
	r_debug_info(fl, key, "u8_array");
	const u32 count = reader(fl).r_u32();
	arr->resize(count);
	for (u32 i = 0; i < count; ++i)
		(*arr)[i] = reader(fl).r_u8();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_u16_array(u64 fl, const char* key, u_vector<u16>* arr)
{
	r_debug_info(fl, key, "u16_array");
	const u32 count = reader(fl).r_u32();
	arr->resize(count);
	for (u32 i = 0; i < count; ++i)
		(*arr)[i] = reader(fl).r_u16();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_u32_array(u64 fl, const char* key, u32* arr, u32* arr_size)
{
	r_debug_info(fl, key, "u32_array");
	const u32 count = reader(fl).r_u32();
	if (arr_size)
		*arr_size = count;
	if (arr && count)
		reader(fl).r(arr, count * sizeof(u32));
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_u32_array(u64 fl, const char* key, u_vector<u32>* arr)
{
	r_debug_info(fl, key, "u32_array");
	const u32 count = reader(fl).r_u32();
	arr->resize(count);
	for (u32 i = 0; i < count; ++i)
		(*arr)[i] = reader(fl).r_u32();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_s32_array(u64 fl, const char* key, u_vector<int>* arr)
{
	r_debug_info(fl, key, "s32_array");
	const u32 count = reader(fl).r_u32();
	arr->resize(count);
	for (u32 i = 0; i < count; ++i)
		(*arr)[i] = reader(fl).r_s32();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::r_fp32_array(u64 fl, const char* key, u_vector<float>* arr)
{
	r_debug_info(fl, key, "fp32_array");
	const u32 count = reader(fl).r_u32();
	arr->resize(count);
	for (u32 i = 0; i < count; ++i)
		(*arr)[i] = reader(fl).r_fp32();
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_u8_array(u64 fl, const char* key, const char*, const u8* arr, const u32 arr_size, u8, u8, u8)
{
	w_debug_info(fl, key, "u8_array");
	writer(fl).w_u32(arr_size);
	if (arr && arr_size)
		writer(fl).w(arr, arr_size);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_u8_array(u64 fl, const char* key, const char*, const u_vector<u8> arr, u8, u8, u8)
{
	w_debug_info(fl, key, "u8_array");
	const u32 count = static_cast<u32>(arr.size());
	writer(fl).w_u32(count);
	for (u32 i = 0; i < count; ++i)
		writer(fl).w_u8(arr[i]);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_u16_array(u64 fl, const char* key, const char*, const u_vector<u16> arr, u16, u16, u16)
{
	w_debug_info(fl, key, "u16_array");
	const u32 count = static_cast<u32>(arr.size());
	writer(fl).w_u32(count);
	for (u32 i = 0; i < count; ++i)
		writer(fl).w_u16(arr[i]);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_u32_array(u64 fl, const char* key, const char*, const u32* arr, const u32 arr_size, u32, u32, u32)
{
	w_debug_info(fl, key, "u32_array");
	writer(fl).w_u32(arr_size);
	if (arr && arr_size)
		writer(fl).w(arr, arr_size * sizeof(u32));
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_u32_array(u64 fl, const char* key, const char*, const u_vector<u32> arr, u32, u32, u32)
{
	w_debug_info(fl, key, "u32_array");
	const u32 count = static_cast<u32>(arr.size());
	writer(fl).w_u32(count);
	for (u32 i = 0; i < count; ++i)
		writer(fl).w_u32(arr[i]);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_s32_array(u64 fl, const char* key, const char*, const u_vector<s32> arr, s32, s32, s32)
{
	w_debug_info(fl, key, "s32_array");
	const u32 count = static_cast<u32>(arr.size());
	writer(fl).w_u32(count);
	for (u32 i = 0; i < count; ++i)
		writer(fl).w_s32(arr[i]);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_fp32_array(u64 fl, const char* key, const char*, const u_vector<float>* arr, float, float, float)
{
	w_debug_info(fl, key, "fp32_array");
	const u32 count = arr ? static_cast<u32>(arr->size()) : 0;
	writer(fl).w_u32(count);
	for (u32 i = 0; i < count; ++i)
		writer(fl).w_fp32((*arr)[i]);
}

template <typename Derived, typename Base>
inline u32 archive_stream<Derived, Base>::r_choose_array(u64 fl, const char* key, u_vector<str_shared>* res, archive_def::array_item_type type)
{
	r_debug_info(fl, key, "choose_array");
	const u32 count = r_u32(fl, "count");
	if (res)
	{
		res->resize(count);
		for (u32 i = 0; i < count; ++i)
		{
			(*res)[i] = r_str(fl, "item", default_string);
			this->trace_item(fl, type, (*res)[i]);
		}
	}
	return count;
}

template <typename Derived, typename Base>
inline u32 archive_stream<Derived, Base>::r_choose_array(u64 fl, const char* key, u_string* res, archive_def::array_item_type type)
{
	u_vector<str_shared> items;
	const u32 count = r_choose_array(fl, key, &items, type);
	if (res)
	{
		res->clear();
		for (u32 i = 0; i < count; ++i)
		{
			if (i > 0)
				res->append(",");
			res->append(items[i].c_str());
		}
	}
	return count;
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_choose_array(u64 fl, const char* key, const char* caption, const u_vector<str_shared> val, u32, u32, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*)
{
	w_debug_info(fl, key, "choose_array");
	const u32 count = static_cast<u32>(val.size());
	w_u32(fl, "count", nullptr, count, 0, u32(-1), 0);
	for (u32 i = 0; i < count; ++i)
		w_str(fl, "item", caption, val[i], static_cast<const char*>(nullptr), 0);
}

template <typename Derived, typename Base>
inline void archive_stream<Derived, Base>::w_choose_array(u64 fl, const char* key, const char* caption, const u_string val, u32 min_c, u32 max_c, archive_def::array_item_type type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>* cb, const intrusive_ptr<choose::fill_data>* data)
{
	u_vector<str_shared> items;
	const char* s = val.c_str();
	while (s && *s)
	{
		const char* comma = std::strchr(s, ',');
		if (!comma)
		{
			items.push_back(str_shared(s));
			break;
		}
		u_string part;
		part.assign(s, comma);
		items.push_back(str_shared(part.c_str()));
		s = comma + 1;
	}
	w_choose_array(fl, key, caption, items, min_c, max_c, type, cb, data);
}

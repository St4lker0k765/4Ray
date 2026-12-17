#pragma once

template <typename Derived, typename Base>
inline archive_text<Derived, Base>::~archive_text()
{
	if (_subsection == u32(-1) && _data)
		u_delete(_data);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::construct(const char* file_name)
{
	reset_for_reading(nullptr);
	_data = u_new<archive_text_internal::text_data>();
	_data->data = vfs::ropen(file_name);
	if (_data->data)
	{
		parse_file(file_name, _data->data, _data->entries);
		_subsection = u32(-1);
		_index = 0;
	}
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::construct(u32 subsection_idx, archive_text_internal::text_data* data)
{
	reset_for_reading(nullptr);
	_data = data;
	_subsection = subsection_idx;
	_index = 0;
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::get_range(u32& start, u32& finish) const
{
	const auto& ents = entries();
	R_ASSERT(!ents.empty());
	if (_subsection == u32(-1))
	{
		start = 0;
		finish = static_cast<u32>(ents.size()) - 1;
	}
	else
	{
		const auto& e = ents[_subsection];
		R_ASSERT(e.type == archive_text_internal::eentry_type_sub);
		start = _subsection + 1;
		finish = _subsection + e.subvalue;
	}
}

template <typename Derived, typename Base>
inline bool archive_text<Derived, Base>::find_entry(int type, const char* key, u32& idx) const
{
	if (!_data || !_data->data || _data->entries.empty())
		return false;

	u32 start = 0, finish = 0;
	get_range(start, finish);
	if (start > finish)
		return false;

	const u32 loop = finish - start + 1;
	R_ASSERT(_index < loop);
	u32 index = _index;

	const u32 target_crc = key ? static_cast<u32>(compression::crc32(reinterpret_cast<u8*>(const_cast<char*>(key)), static_cast<u32>(std::strlen(key)), 0xFFFFFFFFu)) : 0;
	auto& ents = const_cast<u_hvector<archive_text_internal::entry, 256, allocator_t, u32>&>(entries());
	const u32 esize = static_cast<u32>(ents.size());

	u32 remaining = loop;
	while (remaining > 0)
	{
		const u32 pos = start + index;
		R_ASSERT(pos < esize);
		auto& e = ents[pos];
		if ((static_cast<int>(e.type) & type) != 0)
		{
			if (e.keycrc == u32(-1))
				e.keycrc = static_cast<u32>(compression::crc32(reinterpret_cast<u8*>(const_cast<char*>(e.key)), e.keysize, 0xFFFFFFFFu));
			if (target_crc == e.keycrc)
			{
				R_ASSERT2(str_shared(key ? key : "") == e.keystring(), "key CRC collision or mismatch");
				idx = pos;
				const_cast<archive_text<Derived, Base>*>(this)->_index = index;
				return true;
			}
		}
		if (e.type == archive_text_internal::eentry_type_sub)
		{
			if (remaining <= e.subvalue)
				break;
			remaining -= e.subvalue;
			index += e.subvalue;
		}
		index = (index + 1) % loop;
		--remaining;
	}
	return false;
}

template <typename Derived, typename Base>
template <typename NumT>
inline NumT archive_text<Derived, Base>::r_num(const archive_text_internal::entry& e, const char* format) const
{
	if (e.type == archive_text_internal::eentry_type_num)
		return static_cast<NumT>(e.numvalue);

	char buf[128]{};
	const u32 copy_len = e.valuesize < sizeof(buf) ? e.valuesize : static_cast<u32>(sizeof(buf) - 1);
	std::memcpy(buf, e.strvalue, copy_len);
	buf[copy_len] = '\0';
	NumT res{};
	if constexpr (std::is_same_v<NumT, float>)
	{
		u32 bits = 0;
		sscanf_s(buf, format, &bits);
		std::memcpy(&res, &bits, sizeof(res));
	}
	else if constexpr (std::is_same_v<NumT, int> || std::is_same_v<NumT, s32>)
	{
		int v = 0;
		sscanf_s(buf, format, &v);
		res = static_cast<NumT>(v);
	}
	else
	{
		unsigned int v = 0;
		sscanf_s(buf, format, &v);
		res = static_cast<NumT>(v);
	}
	return res;
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_str_entry(const archive_text_internal::entry& e, const char* key, str_shared& result, str_type t) const
{
	char buf[4096]{};
	R_ASSERT2(e.valuesize < sizeof(buf), key ? key : "string is too long");
	const char* src = e.strvalue;
	const char* end = src + e.valuesize;
	char* dst = buf;
	while (src < end)
	{
		if (*src == '\\' && ++src == end)
			break;
		*dst++ = *src++;
	}
	*dst = '\0';
	result = str_shared(buf);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_str_entry(const archive_text_internal::entry& e, const char* key, u_string<32>& result) const
{
	char buf[4096]{};
	R_ASSERT2(e.valuesize < sizeof(buf), key ? key : "string is too long");
	const char* src = e.strvalue;
	const char* end = src + e.valuesize;
	char* dst = buf;
	while (src < end)
	{
		if (*src == '\\' && ++src == end)
			break;
		*dst++ = *src++;
	}
	*dst = '\0';
	result = buf;
}

template <typename Derived, typename Base>
inline ARCHIVE_PTR archive_text<Derived, Base>::do_r_section_s(archive*, u64, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
		return nullptr;
	return create_archive_text(idx, _data);
}

template <typename Derived, typename Base>
inline bool archive_text<Derived, Base>::r_bool(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_bool(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	return entries()[idx].valuebool();
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_bool8(u64 fl, const char* key,
	const char* k0, bool* v0, const char* k1, bool* v1,
	const char* k2, bool* v2, const char* k3, bool* v3,
	const char* k4, bool* v4, const char* k5, bool* v5,
	const char* k6, bool* v6, const char* k7, bool* v7)
{
	(void)key;
	if (k0 && v0) *v0 = r_bool(fl, k0);
	if (k1 && v1) *v1 = r_bool(fl, k1);
	if (k2 && v2) *v2 = r_bool(fl, k2);
	if (k3 && v3) *v3 = r_bool(fl, k3);
	if (k4 && v4) *v4 = r_bool(fl, k4);
	if (k5 && v5) *v5 = r_bool(fl, k5);
	if (k6 && v6) *v6 = r_bool(fl, k6);
	if (k7 && v7) *v7 = r_bool(fl, k7);
}

template <typename Derived, typename Base>
inline u32 archive_text<Derived, Base>::r_u32(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str | archive_text_internal::eentry_type_num, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_u32(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	return r_num<u32>(entries()[idx], "%u");
}

template <typename Derived, typename Base>
inline s32 archive_text<Derived, Base>::r_s32(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str | archive_text_internal::eentry_type_num, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_s32(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	return r_num<int>(entries()[idx], "%d");
}

template <typename Derived, typename Base>
inline float archive_text<Derived, Base>::r_fp32(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str | archive_text_internal::eentry_type_num, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_fp32(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	return r_num<float>(entries()[idx], "%u");
}

template <typename Derived, typename Base>
inline Fvector2 archive_text<Derived, Base>::r_vec2f(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_vec2f(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 2);
	return Fvector2{ r_num<float>(ents[idx + 1], "%u"), r_num<float>(ents[idx + 2], "%u") };
}

template <typename Derived, typename Base>
inline Fvector3 archive_text<Derived, Base>::r_vec3f_idx(u32 idx, const char* key) const
{
	(void)key;
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 3);
	return Fvector3{
		r_num<float>(ents[idx + 1], "%u"),
		r_num<float>(ents[idx + 2], "%u"),
		r_num<float>(ents[idx + 3], "%u")
	};
}

template <typename Derived, typename Base>
inline Fvector3 archive_text<Derived, Base>::r_vec3f(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_vec3f(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	return r_vec3f_idx(idx, key);
}

template <typename Derived, typename Base>
inline Fvector4 archive_text<Derived, Base>::r_vec4f(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_vec4f(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 4);
	return Fvector4{
		r_num<float>(ents[idx + 1], "%u"),
		r_num<float>(ents[idx + 2], "%u"),
		r_num<float>(ents[idx + 3], "%u"),
		r_num<float>(ents[idx + 4], "%u")
	};
}

template <typename Derived, typename Base>
inline u32 archive_text<Derived, Base>::r_color_u32(u64 fl, const char* key)
{
	const Fvector4 c = r_color(fl, key);
	auto to_byte = [](float v) -> u32
	{
		const int iv = static_cast<int>(v * 255.0f + 0.5f);
		return static_cast<u32>(iv < 0 ? 0 : (iv > 255 ? 255 : iv));
	};
	return (to_byte(c.w) << 24) | (to_byte(c.x) << 16) | (to_byte(c.y) << 8) | to_byte(c.z);
}

template <typename Derived, typename Base>
inline Ivector3 archive_text<Derived, Base>::r_vec3i(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_vec3i(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 3);
	return Ivector3{
		r_num<int>(ents[idx + 1], "%d"),
		r_num<int>(ents[idx + 2], "%d"),
		r_num<int>(ents[idx + 3], "%d")
	};
}

template <typename Derived, typename Base>
inline Ivector4 archive_text<Derived, Base>::r_vec4i(u64 fl, const char* key)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_vec4i(fl, key);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 4);
	return Ivector4{
		r_num<int>(ents[idx + 1], "%d"),
		r_num<int>(ents[idx + 2], "%d"),
		r_num<int>(ents[idx + 3], "%d"),
		r_num<int>(ents[idx + 4], "%d")
	};
}

template <typename Derived, typename Base>
inline Svector4 archive_text<Derived, Base>::r_vec4s16(u64 fl, const char* key)
{
	const Ivector4 v = r_vec4i(fl, key);
	return Svector4{ static_cast<s16>(v.x), static_cast<s16>(v.y), static_cast<s16>(v.z), static_cast<s16>(v.w) };
}

template <typename Derived, typename Base>
inline str_shared archive_text<Derived, Base>::r_str(u64 fl, const char* key, str_type type)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str, key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_str(fl, key, type);
		R_ASSERT2(false, key ? key : "can't find key");
	}
	str_shared res;
	r_str_entry(entries()[idx], key, res, type);
	return res;
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_str(u64 fl, const char* key, u_string<32>* result)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_str, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_str(fl, key, result);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (result)
		r_str_entry(entries()[idx], key, *result);
}

template <typename Derived, typename Base>
inline bool archive_text<Derived, Base>::r_position_rotation(u64, const char* key, Fmatrix& result) const
{
	char full_key[4096]{};
	const u32 len = key ? static_cast<u32>(std::strlen(key)) : 0;
	if (len >= sizeof(full_key) - 16)
		return false;
	if (len)
		std::memcpy(full_key, key, len);

	std::strcpy(full_key + len, len ? "_position" : "position");
	u32 pos_idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, full_key, pos_idx))
		return false;
	const Fvector3 pos = r_vec3f_idx(pos_idx, full_key);

	std::strcpy(full_key + len, len ? "_rotation" : "rotation");
	u32 rot_idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, full_key, rot_idx))
		return false;
	const Fvector3 rot = r_vec3f_idx(rot_idx, full_key);

	result.setXYZ(rot.x, rot.y, rot.z);
	result.c.x = pos.x;
	result.c.y = pos.y;
	result.c.z = pos.z;
	return true;
}

template <typename Derived, typename Base>
inline Fmatrix archive_text<Derived, Base>::r_pose(u64 fl, const char* key)
{
	Fmatrix res = Fidentity;
	if (r_position_rotation(fl, key, res))
		return res;

	const char* effective_key = (key && *key) ? key : "pose";
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, effective_key, idx))
	{
		if (this->_default_arch_s)
			return this->_default_arch_s->r_pose(fl, effective_key);
		R_ASSERT2(false, effective_key);
	}
	const auto& ents = entries();
	R_ASSERT(ents[idx].subvalue >= 12);
	res.i.set(r_num<float>(ents[idx + 1], "%u"), r_num<float>(ents[idx + 2], "%u"), r_num<float>(ents[idx + 3], "%u"));
	res.j.set(r_num<float>(ents[idx + 4], "%u"), r_num<float>(ents[idx + 5], "%u"), r_num<float>(ents[idx + 6], "%u"));
	res.k.set(r_num<float>(ents[idx + 7], "%u"), r_num<float>(ents[idx + 8], "%u"), r_num<float>(ents[idx + 9], "%u"));
	res.c.set(r_num<float>(ents[idx + 10], "%u"), r_num<float>(ents[idx + 11], "%u"), r_num<float>(ents[idx + 12], "%u"));
	return res;
}

template <typename Derived, typename Base>
inline Fmatrix43 archive_text<Derived, Base>::r_pose_43T(u64 fl, const char* key)
{
	const Fmatrix m = r_pose(fl, key);
	Fmatrix43 res{};
	res.set_rapid(m);
	return res;
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_guid(u64 fl, const char* key, guid* value)
{
	if (!value)
		return;
	const str_shared s = r_str(fl, key, default_string);
	str2guid(s.c_str(), *value);
}

template <typename Derived, typename Base>
inline u32 archive_text<Derived, Base>::count_array_elements() const
{
	if (!_data || !_data->data || _data->entries.empty())
		return 0;

	u32 count_idx = 0;
	if (find_entry(archive_text_internal::eentry_type_str | archive_text_internal::eentry_type_num, "count", count_idx))
		return r_num<u32>(entries()[count_idx], "%u");

	u32 start = 0, finish = 0;
	get_range(start, finish);
	if (start > finish)
		return 0;

	const auto& ents = entries();
	u32 count = 0;
	for (u32 pos = start; pos <= finish; ++pos)
	{
		++count;
		if (ents[pos].type == archive_text_internal::eentry_type_sub)
			pos += ents[pos].subvalue;
	}
	return count;
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_array_base<archive>> archive_text<Derived, Base>::r_array_s(u64 fl, const char* key, const char* value_key_format, bool sort_needed)
{
	ARCHIVE_PTR sec = r_section_s(fl, key);
	if (!sec)
		return {};
	auto* sec_text = static_cast<Derived*>(sec.get());
	const u32 count = sec_text->count_array_elements();
	auto* arr = u_new<archive_array_impl_text<archive>>();
	arr->construct(sec, fl, count, false, sort_needed);
	arr->_key_format = value_key_format;
	return intrusive_ptr<archive_array_base<archive>>(arr);
}

template <typename Derived, typename Base>
inline intrusive_ptr<archive_array_base<archive>> archive_text<Derived, Base>::r_array_i_s(u64 fl, const char* value_key_format, bool sort_needed)
{
	const u32 count = count_array_elements();
	auto* arr = u_new<archive_array_impl_text<archive>>();
	arr->construct(this, fl, count, false, sort_needed);
	arr->_key_format = value_key_format;
	return intrusive_ptr<archive_array_base<archive>>(arr);
}

template <typename Derived, typename Base>
template <typename VecT>
inline void archive_text<Derived, Base>::r_array_old(u32 idx, VecT& arr) const
{
	typedef typename VecT::value_type ElemT;
	const auto& ents = entries();
	const u32 count = static_cast<u32>(arr.size());
	for (u32 i = 0; i < count; ++i)
		arr[i] = r_num<ElemT>(ents[idx + 2 + i], "%u");
}

template <typename Derived, typename Base>
template <typename VecT>
inline void archive_text<Derived, Base>::r_array(u32 idx, const char* key, VecT& arr) const
{
	typedef typename VecT::value_type ElemT;
	const auto& ents = entries();
	const auto& header = ents[idx];
	R_ASSERT2(header.subvalue >= 1, key ? key : "array has to have at least size");
	const u32 count = r_num<u32>(ents[idx + 1], "%u");
	arr.resize(count);
	if (!count)
		return;

	R_ASSERT2(header.subvalue >= 2, key ? key : "array has to have both size and data subsection");
	const auto& data_sub = ents[idx + 2];
	if (data_sub.type == archive_text_internal::eentry_type_sub)
	{
		R_ASSERT(data_sub.subvalue >= 1);
		const auto& str_entry = ents[idx + 3];
		R_ASSERT(str_entry.type == archive_text_internal::eentry_type_str && str_entry.valuesize > 0);
		u32 blen = count * static_cast<u32>(sizeof(ElemT));
		const bool ok = base64_decode(str_entry.strvalue, str_entry.valuesize, reinterpret_cast<char*>(arr.data()), blen) != 0;
		R_ASSERT(ok && blen == count * static_cast<u32>(sizeof(ElemT)));
	}
	else
	{
		R_ASSERT(count + 1 <= header.subvalue);
		r_array_old(idx, arr);
	}
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_u8_array(u64 fl, const char* key, u8* arr, u32* arr_size)
{
	u_vector32<u8> vec;
	r_u8_array(fl, key, &vec);
	if (arr_size)
		*arr_size = static_cast<u32>(vec.size());
	if (arr && !vec.empty())
		std::memcpy(arr, vec.data(), vec.size());
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_u8_array(u64 fl, const char* key, u_vector32<u8>* arr)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_u8_array(fl, key, arr);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (arr)
		r_array(idx, key, *arr);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_u16_array(u64 fl, const char* key, u_vector32<u16>* arr)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_u16_array(fl, key, arr);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (arr)
		r_array(idx, key, *arr);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_u32_array(u64 fl, const char* key, u32* arr, u32* arr_size)
{
	u_vector32<u32> vec;
	r_u32_array(fl, key, &vec);
	if (arr_size)
		*arr_size = static_cast<u32>(vec.size());
	if (arr && !vec.empty())
		std::memcpy(arr, vec.data(), vec.size() * sizeof(u32));
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_u32_array(u64 fl, const char* key, u_vector32<u32>* arr)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_u32_array(fl, key, arr);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (arr)
		r_array(idx, key, *arr);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_s32_array(u64 fl, const char* key, u_vector32<int>* arr)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_s32_array(fl, key, arr);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (arr)
		r_array(idx, key, *arr);
}

template <typename Derived, typename Base>
inline void archive_text<Derived, Base>::r_fp32_array(u64 fl, const char* key, u_vector32<float>* arr)
{
	u32 idx = 0;
	if (!find_entry(archive_text_internal::eentry_type_sub, key, idx))
	{
		if (this->_default_arch_s)
		{
			this->_default_arch_s->r_fp32_array(fl, key, arr);
			return;
		}
		R_ASSERT2(false, key ? key : "can't find key");
	}
	if (arr)
		r_array(idx, key, *arr);
}

template <typename Derived, typename Base>
inline u32 archive_text<Derived, Base>::r_choose_array(u64 fl, const char* key, u_vector32<str_shared>* res, archive_def::array_item_type)
{
	u_string<32> s;
	r_str(fl, key, &s);
	if (!res)
		return 0;
	res->clear();
	const char* p = s.c_str();
	while (p && *p)
	{
		const char* comma = std::strchr(p, ',');
		if (!comma)
		{
			res->push_back(str_shared(p));
			break;
		}
		u_string<32> part;
		part.assign(p, comma);
		res->push_back(str_shared(part.c_str()));
		p = comma + 1;
	}
	return static_cast<u32>(res->size());
}

template <typename Derived, typename Base>
inline u32 archive_text<Derived, Base>::r_choose_array(u64 fl, const char* key, u_string<32>* res, archive_def::array_item_type)
{
	if (!res)
		return 0;
	r_str(fl, key, res);
	if (res->empty())
		return 0;
	u32 count = 1;
	for (const char* p = res->c_str(); *p; ++p)
	{
		if (*p == ',')
			++count;
	}
	return count;
}

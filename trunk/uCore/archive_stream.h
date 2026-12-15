#pragma once

#include <array>
#include <cstdio>
#include <cstring>
#include "archive.h"
#include "archive_stable.h"
#include "vfs_streams.h"
#include "u_compressor.h"

// Base CRTP helper implementing access mode tracking and default archive pointer.
template <typename Derived, typename Base>
class archive_impl : public Base
{
protected:
	ARCHIVE_PTR _default_arch_s = nullptr;
	archive_def::access_mode _mode = archive_def::write;

	Derived* self() { return static_cast<Derived*>(this); }
	const Derived* self() const { return static_cast<const Derived*>(this); }

	void force_read_mode() { _mode = archive_def::read; }
	void force_write_mode() { _mode = archive_def::write; }

public:
	archive_impl() = default;
	virtual ~archive_impl() = default;

	archive_def::access_mode mode() const { return _mode; }
	bool reading() override { return _mode == archive_def::read; }
	bool writing() override { return _mode == archive_def::write; }

	const ARCHIVE_PTR default_archive_s() override { return _default_arch_s; }
	void default_archive_s(const ARCHIVE_PTR arch) override { _default_arch_s = arch; }
	u_archive* dcast_u_archive() override { return nullptr; }

	void trace_item(u64, archive_def::array_item_type, str_shared&) {}
};

// Stream-backed array helper matching archive_array_stream<T, Debug> in uCore_m.dll.
template <typename T, int Debug>
class archive_array_stream : public archive_array_base<T>
{
	typedef archive_array_base<T> inherited;
	typedef gtl::intrusive_ptr<T, intrusive_base_pool, gtl::intrusive_default_functionality, gtl::thread_unsafe_inc_dec<intrusive_base_pool>> ClassPtr;

public:
	static archive_array_stream<T, Debug>* create(
		const ClassPtr& array_archive,
		u64 attr_flag,
		u32 size,
		bool store_count,
		bool sort_needed)
	{
		(void)sort_needed;
		auto* arr = new archive_array_stream<T, Debug>();
		arr->inherited::construct(array_archive, attr_flag);
		if (array_archive->writing())
		{
			if (store_count)
				array_archive->w_u32(attr_flag, "count", nullptr, size, 0, u32(-1), 0);
			arr->_count = size;
		}
		else if (!store_count)
		{
			arr->_count = size;
		}
		else
		{
			arr->_count = array_archive->r_u32(attr_flag, "count");
		}
		return arr;
	}

	void destroy_me() override { delete this; }
	bool need_value_key_caption() override { return Debug != 0; }

	ClassPtr create_section_for_reading(
		const ClassPtr& array_archive,
		u64 attr_flag,
		u32 item_idx,
		const char* value_key) override
	{
		(void)item_idx;
		const char* key = (this->_count == u32(-1) && Debug) ? nullptr : value_key;
		return array_archive->r_section_s(attr_flag, key);
	}

	ClassPtr create_section_for_writing(
		const ClassPtr& array_archive,
		u64 attr_flag,
		u32 item_idx,
		const char* value_key,
		const char* value_caption) override
	{
		(void)item_idx;
		return array_archive->w_section_s(attr_flag, value_key, value_caption);
	}
};

// Binary stream archive implementation (supports single/multi-chunk, plain, no-sections, debug, and string-table modes).
template <typename Derived, typename Base>
class archive_stream : public archive_impl<Derived, Base>
{
protected:
	static constexpr u32 max_chunks = 2;

	u_sarray<vfs::ireader, max_chunks> _readers;
	u_sarray<vfs::ireader*, max_chunks> _reader_datas;
	u_sarray<vfs::iwriter*, 1> _writer_datas;
	intrusive_ptr<archive_stable> _stable = nullptr;
	int _multi_chunk = 0;
	flags8 _modes{};
	bool _subsection = false;
	u_sarray<bool, 1> _write_chunks_opened;

	archive_stream() { _modes.flags = 0; }

	int debug_mode() const { return (_modes.flags & archive_def::emode_debug) != 0; }
	int stable_mode() const { return (_modes.flags & archive_def::emode_stable) != 0; }
	int plain_mode() const { return (_modes.flags & archive_def::emode_plain) != 0; }
	int no_sections_mode() const { return (_modes.flags & archive_def::emode_no_sections) != 0; }
	int multi_chunk() const { return _multi_chunk != 0; }

	void multi_chunk(int val)
	{
		_multi_chunk = val ? -1 : 0;
		if (val)
			_modes.set(archive_def::emode_multi_chunk, true);
		else
			_modes.set(archive_def::emode_multi_chunk, false);
	}

	void stable_mode(int val) { _modes.set(archive_def::emode_stable, val != 0); }

	static u32 arch_chunk_id(u32 idx)
	{
		str_shared name;
		name.sprintf("arch_chunk_%d", idx);
		return name._get() ? name._get()->crc : 0;
	}

	u32 flag_to_save_chunk(u64 fl)
	{
		archive_def def;
		return def.save_chunk_no_from_flag(fl) & static_cast<u32>(_multi_chunk);
	}

	vfs::ireader& reader_idx(u32 idx)
	{
		R_ASSERT(idx < max_chunks);
		return _readers[idx];
	}

	const vfs::ireader& reader_idx(u32 idx) const
	{
		R_ASSERT(idx < max_chunks);
		return _readers[idx];
	}

	vfs::ireader& reader(u64 fl) { return reader_idx(flag_to_save_chunk(fl)); }

	vfs::iwriter& writer_idx(u32 idx)
	{
		R_ASSERT(idx == 0 && _writer_datas[0]);
		return *_writer_datas[0];
	}

	vfs::iwriter& writer(u64 fl)
	{
		return writer_idx(flag_to_save_chunk(fl));
	}

	static u32 key_crc(const char* key)
	{
		if (!key || !*key)
			return 0;
		return static_cast<u32>(compression::crc32(reinterpret_cast<u8*>(const_cast<char*>(key)), static_cast<u32>(std::strlen(key)), 0xFFFFFFFFu));
	}

	void r_debug_info_impl(u64 fl, const char* key, const char* type_info);
	void r_debug_info(u64 fl, const char* key, const char* type_info)
	{
		if (debug_mode())
			r_debug_info_impl(fl, key, type_info);
	}

	void w_debug_info_impl(u64 fl, const char* key, const char* type_info);
	void w_debug_info(u64 fl, const char* key, const char* type_info)
	{
		if (debug_mode())
			w_debug_info_impl(fl, key, type_info);
	}

	void r_stringz(u64 fl, u_string<32>& p) { reader(fl).r_stringz(p); }
	void r_stringz(u64 fl, char* p, u32 max_sz) { reader(fl).r_stringz(p, max_sz); }
	void r_stringz(u64 fl, str_shared& p, str_type t);

	void w_stringz(u64 fl, const char* p)
	{
		if (!stable_mode())
		{
			writer(fl).w_stringz(p ? p : "");
			return;
		}
		str_shared s(p ? p : "");
		w_stringz(fl, s);
	}
	void w_stringz(u64 fl, const u_string<32>& p) { w_stringz(fl, p.c_str()); }
	void w_stringz(u64 fl, const str_shared& p);

	void read_begin(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable);
	void read_begin(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& iparent, u64 fl, const char* key);
	intrusive_ptr<archive_stable> read_end();

	void write_begin(vfs::iwriter* data, archive_stable* stable);
	void write_begin(u32 arch_chunk_idx, vfs::iwriter* data, archive& iparent, u64 fl, const char* key);
	intrusive_ptr<archive_stable> write_end();

	intrusive_ptr<archive_stable> op_end();

public:
	virtual ~archive_stream();

	ARCHIVE_PTR do_r_section_s(archive* arch, u64 fl, const char* key);
	ARCHIVE_PTR do_w_section_s(archive* arch, u64 fl, const char* key, const char* caption);

	bool is_empty() override
	{
		return _readers[0].elapsed() <= 0;
	}
	int is_text() const override { return 0; }
	int enum_sections(u_vector16<u_string<32>, allocator_t, u16>&, bool, bool) override { return 0; }
	int enum_sections(u_vector16<str_shared, allocator_t, u16>&, bool, bool) override { return 0; }
	void delete_section(const char*) override {}
	void skip_section(u64 fl, const char* key) override;
	bool save_as(const char*) override
	{
		R_ASSERT2(false, "not implemented (yet?)");
		return false;
	}
	void reset_for_reading(archive_stable*) override
	{
		R_ASSERT(this->reading());
	}
	void reset_for_writing(archive_stable*) override
	{
		R_ASSERT(this->writing());
	}

	u16 r_version(u16 version) override
	{
		(void)version;
		r_debug_info(0x10000u, "version", "version16");
		return r_u16(0x10000u, "version");
	}
	bool r_bool(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "bool");
		return reader(fl).r_u8() != 0;
	}
	void r_bool8(u64 fl, const char* key,
		const char* k0, bool* v0,
		const char* k1, bool* v1,
		const char* k2, bool* v2,
		const char* k3, bool* v3,
		const char* k4, bool* v4,
		const char* k5, bool* v5,
		const char* k6, bool* v6,
		const char* k7, bool* v7) override
	{
		r_debug_info(fl, key, "bool8");
		const u8 packed = reader(fl).r_u8();
		if (k0) *v0 = (packed & 1) != 0;
		if (k1) *v1 = ((packed >> 1) & 1) != 0;
		if (k2) *v2 = ((packed >> 2) & 1) != 0;
		if (k3) *v3 = ((packed >> 3) & 1) != 0;
		if (k4) *v4 = ((packed >> 4) & 1) != 0;
		if (k5) *v5 = ((packed >> 5) & 1) != 0;
		if (k6) *v6 = ((packed >> 6) & 1) != 0;
		if (k7) *v7 = ((packed >> 7) & 1) != 0;
	}
	u8 r_u8(u64 fl, const char* key) override { r_debug_info(fl, key, "u8"); return reader(fl).r_u8(); }
	u16 r_u16(u64 fl, const char* key) override { r_debug_info(fl, key, "u16"); return reader(fl).r_u16(); }
	u32 r_u32(u64 fl, const char* key) override { r_debug_info(fl, key, "u32"); return reader(fl).r_u32(); }
	s32 r_s32(u64 fl, const char* key) override { r_debug_info(fl, key, "s32"); return reader(fl).r_s32(); }
	Fvector2 r_vec2f(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec2f");
		Fvector2 v{};
		reader(fl).r(&v, sizeof(v));
		return v;
	}
	Fvector3 r_vec3f(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec3f");
		Fvector3 v{};
		reader(fl).r(&v, 12);
		return v;
	}
	Fvector4 r_vec4f(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec4f");
		Fvector4 v{};
		reader(fl).r(&v, 16);
		return v;
	}
	Fvector2 r_ang2f(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "ang2f");
		Fvector2 v{};
		reader(fl).r(&v, sizeof(v));
		return v;
	}
	Fvector3 r_ang3f(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "ang3f");
		Fvector3 v{};
		reader(fl).r(&v, 12);
		return v;
	}
	Fvector4 r_color(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "color, vec4f");
		Fvector4 v{};
		reader(fl).r(&v, 16);
		return v;
	}
	u32 r_color_u32(u64 fl, const char* key) override { r_debug_info(fl, key, "color, u32"); return reader(fl).r_u32(); }
	Ivector3 r_vec3i(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec3i");
		Ivector3 v{};
		reader(fl).r(&v, 12);
		return v;
	}
	Ivector4 r_vec4i(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec4i");
		Ivector4 v{};
		reader(fl).r(&v, 16);
		return v;
	}
	Svector4 r_vec4s16(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "vec4s16");
		Svector4 v{};
		v.x = static_cast<s16>(reader(fl).r_u16());
		v.y = static_cast<s16>(reader(fl).r_u16());
		v.z = static_cast<s16>(reader(fl).r_u16());
		v.w = static_cast<s16>(reader(fl).r_u16());
		return v;
	}
	str_shared r_str(u64 fl, const char* key, str_type type) override
	{
		r_debug_info(fl, key, "stringz");
		str_shared res;
		r_stringz(fl, res, type);
		return res;
	}
	void r_str(u64 fl, const char* key, u_string<32>* result) override
	{
		r_debug_info(fl, key, "stringz");
		if (result)
			r_stringz(fl, *result);
	}
	float r_fp32(u64 fl, const char* key) override { r_debug_info(fl, key, "fp32"); return reader(fl).r_fp32(); }
	float r_fp32_q16(u64 fl, const char* key, float min, float max) override
	{
		r_debug_info(fl, key, "fp32_q16");
		return reader(fl).r_fp32_q16(min, max);
	}
	float r_fp32_q8(u64 fl, const char* key, float min, float max) override
	{
		r_debug_info(fl, key, "fp32_q8");
		return reader(fl).r_fp32_q8(min, max);
	}
	float r_angle(u64 fl, const char* key) override { r_debug_info(fl, key, "angle"); return reader(fl).r_fp32(); }
	float r_angle16(u64 fl, const char* key) override { r_debug_info(fl, key, "angle16"); return reader(fl).r_fp32_q16(0.f, 6.2831855f); }
	float r_angle8(u64 fl, const char* key) override { r_debug_info(fl, key, "angle8"); return reader(fl).r_fp32_q8(0.f, 6.2831855f); }
	Fvector3 r_dir(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "dir");
		Fvector3 v{};
		reader(fl).r_dir(&v);
		return v;
	}
	flags8 r_flags(u64 fl, const char* key, const u_quadra*) override { r_debug_info(fl, key, "flags8"); return flags8{ reader(fl).r_u8() }; }
	flags16 r_flags16(u64 fl, const char* key, const u_quadra*) override { r_debug_info(fl, key, "flags16"); return flags16{ reader(fl).r_u16() }; }
	flags32 r_flags32(u64 fl, const char* key, const u_quadra*) override { r_debug_info(fl, key, "flags32"); return flags32{ reader(fl).r_u32() }; }
	Fmatrix r_pose(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "pose, matrix");
		Fmatrix m = Fidentity;
		reader(fl).r(&m.i, 12);
		reader(fl).r(&m.j, 12);
		reader(fl).r(&m.k, 12);
		reader(fl).r(&m.c, 12);
		return m;
	}
	Fmatrix43 r_pose_43T(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "pose, matrix_43T");
		Fmatrix43 m{};
		reader(fl).r_matrix_43T(m);
		return m;
	}
	str_shared r_texture(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "texture");
		str_shared s = r_str(fl, key, default_string);
		this->trace_item(fl, archive_def::ait_texture, s);
		return s;
	}
	str_shared r_material(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "material");
		str_shared s = r_str(fl, key, default_string);
		this->trace_item(fl, archive_def::ait_material_game, s);
		return s;
	}
	str_shared r_shader(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "shader");
		str_shared s = r_str(fl, key, default_string);
		this->trace_item(fl, archive_def::ait_shader, s);
		return s;
	}
	str_shared r_file(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "file");
		str_shared s = r_str(fl, key, default_string);
		this->trace_item(fl, archive_def::ait_file, s);
		return s;
	}
	u16 r_tex_frame(u64 fl, const char* key) override
	{
		r_debug_info(fl, key, "tex_frame, u16");
		return r_u16(fl, key);
	}
	void r_tex_frame(u64 fl, const char* key, u_vector32<u16>* arr) override
	{
		r_debug_info(fl, key, "tex_frame, u_vector<u16>");
		r_u16_array(fl, key, arr);
	}
	void r_tex_pixel(u64 fl, const char* key, u_vector32<u32>* arr) override
	{
		r_debug_info(fl, key, "tex_pixel, u_vector<u32>");
		r_u32_array(fl, key, arr);
	}
	void r_button(u64, const char*) override {}
	void r_guid(u64 fl, const char* key, guid* value) override
	{
		r_debug_info(fl, key, "guid");
		if (value)
			reader(fl).r(value, 16);
	}
	ARCHIVE_PTR r_section_s(u64 fl, const char* key) override
	{
		return do_r_section_s(this, fl, key);
	}
	intrusive_ptr<archive_array_base<archive>> r_array_s(u64 fl, const char* key, const char* value_key_format, bool sort_needed) override;
	intrusive_ptr<archive_array_base<archive>> r_array_i_s(u64 fl, const char* value_key_format, bool sort_needed) override;

	void r_u8_array(u64 fl, const char* key, u8* arr, u32* arr_size) override;
	void r_u8_array(u64 fl, const char* key, u_vector32<u8>* arr) override;
	void r_u16_array(u64 fl, const char* key, u_vector32<u16>* arr) override;
	void r_u32_array(u64 fl, const char* key, u32* arr, u32* arr_size) override;
	void r_u32_array(u64 fl, const char* key, u_vector32<u32>* arr) override;
	void r_s32_array(u64 fl, const char* key, u_vector32<int>* arr) override;
	void r_fp32_array(u64 fl, const char* key, u_vector32<float>* arr) override;

	u_identifier* r_identifier(u64 fl, const char* key, str_type) override
	{
		(void)r_u32(fl, key);
		return nullptr;
	}
	str_shared r_choose(u64 fl, const char* key, archive_def::array_item_type type) override
	{
		r_debug_info(fl, key, "choose");
		str_shared res = r_str(fl, key, default_string);
		this->trace_item(fl, type, res);
		return res;
	}
	u32 r_choose_array(u64 fl, const char* key, u_vector32<str_shared>* res, archive_def::array_item_type type) override;
	u32 r_choose_array(u64 fl, const char* key, u_string<32>* res, archive_def::array_item_type type) override;

	void w_version(u16 version) override
	{
		w_debug_info(0x10000u, "version", "version16");
		w_u16(0x10000u, "version", nullptr, version, 0, u16(-1), 0);
	}
	void w_bool(u64 fl, const char* key, const char*, bool value, const char*, const char*) override
	{
		w_debug_info(fl, key, "bool");
		writer(fl).w_u8(value ? 1 : 0);
	}
	void w_bool8(u64 f, const char* key, const char* caption,
		u64, const char* k0, const char* c0, bool v0,
		u64, const char* k1, const char* c1, bool v1,
		u64, const char* k2, const char* c2, bool v2,
		u64, const char* k3, const char* c3, bool v3,
		u64, const char* k4, const char* c4, bool v4,
		u64, const char* k5, const char* c5, bool v5,
		u64, const char* k6, const char* c6, bool v6,
		u64, const char* k7, const char* c7, bool v7) override
	{
		w_bool8(f, key, caption, k0, c0, v0, k1, c1, v1, k2, c2, v2, k3, c3, v3,
			k4, c4, v4, k5, c5, v5, k6, c6, v6, k7, c7, v7);
	}
	void w_bool8(u64 fl, const char* key, const char*,
		const char*, const char*, bool v0,
		const char*, const char*, bool v1,
		const char*, const char*, bool v2,
		const char*, const char*, bool v3,
		const char*, const char*, bool v4,
		const char*, const char*, bool v5,
		const char*, const char*, bool v6,
		const char*, const char*, bool v7) override
	{
		w_debug_info(fl, key, "bool8");
		const u8 packed = static_cast<u8>(
			(v0 ? 1 : 0) | ((v1 ? 1 : 0) << 1) | ((v2 ? 1 : 0) << 2) | ((v3 ? 1 : 0) << 3) |
			((v4 ? 1 : 0) << 4) | ((v5 ? 1 : 0) << 5) | ((v6 ? 1 : 0) << 6) | ((v7 ? 1 : 0) << 7));
		writer(fl).w_u8(packed);
	}
	void w_u8(u64 fl, const char* key, const char*, const u_token*, u8 value) override
	{
		w_debug_info(fl, key, "u8");
		writer(fl).w_u8(value);
	}
	void w_u8(u64 fl, const char* key, const char*, u8 value, u8, u8, u8) override
	{
		w_debug_info(fl, key, "u8");
		writer(fl).w_u8(value);
	}
	void w_u16(u64 fl, const char* key, const char*, const u_token*, u16 value) override
	{
		w_debug_info(fl, key, "u16");
		writer(fl).w_u16(value);
	}
	void w_u16(u64 fl, const char* key, const char*, u16 value, u16, u16, u16) override
	{
		w_debug_info(fl, key, "u16");
		writer(fl).w_u16(value);
	}
	void w_u32(u64 fl, const char* key, const char*, const u_token*, u32 value) override
	{
		w_debug_info(fl, key, "u32");
		writer(fl).w_u32(value);
	}
	void w_u32(u64 fl, const char* key, const char*, u32 value, u32, u32, u32) override
	{
		w_debug_info(fl, key, "u32");
		writer(fl).w_u32(value);
	}
	void w_s32(u64 fl, const char* key, const char*, const u_token*, s32 value) override
	{
		w_debug_info(fl, key, "s32");
		writer(fl).w_s32(value);
	}
	void w_s32(u64 fl, const char* key, const char*, s32 value, s32, s32, s32) override
	{
		w_debug_info(fl, key, "s32");
		writer(fl).w_s32(value);
	}
	void w_vec2f(u64 fl, const char* key, const char*, Fvector2 value, Fvector2, Fvector2, float, int) override
	{
		w_debug_info(fl, key, "vec2f");
		writer(fl).w(&value, sizeof(value));
	}
	void w_vec3f(u64 fl, const char* key, const char*, Fvector3 value, Fvector3, Fvector3, float, int) override
	{
		w_debug_info(fl, key, "vec3f");
		writer(fl).w(&value, 12);
	}
	void w_vec4f(u64 fl, const char* key, const char*, Fvector4 value, Fvector4, Fvector4, float, int) override
	{
		w_debug_info(fl, key, "vec4f");
		writer(fl).w(&value, 16);
	}
	void w_ang2f(u64 fl, const char* key, const char*, Fvector2 value, Fvector2, Fvector2, float, int) override
	{
		w_debug_info(fl, key, "ang2f");
		writer(fl).w(&value, sizeof(value));
	}
	void w_ang3f(u64 fl, const char* key, const char*, Fvector3 value, Fvector3, Fvector3, float, int) override
	{
		w_debug_info(fl, key, "ang3f");
		writer(fl).w(&value, 12);
	}
	void w_color(u64 fl, const char* key, const char*, Fvector4 value) override
	{
		w_debug_info(fl, key, "color, vec4f");
		writer(fl).w(&value, 16);
	}
	void w_color_u32(u64 fl, const char* key, const char*, u32 value) override
	{
		w_debug_info(fl, key, "color, u32");
		writer(fl).w_u32(value);
	}
	void w_vec3i(u64 fl, const char* key, const char*, Ivector3 value, Ivector3, Ivector3, int) override
	{
		w_debug_info(fl, key, "vec3i");
		writer(fl).w(&value, 12);
	}
	void w_vec4i(u64 fl, const char* key, const char*, Ivector4 value, Ivector4, Ivector4, int) override
	{
		w_debug_info(fl, key, "vec4i");
		writer(fl).w(&value, 16);
	}
	void w_vec4s16(u64 fl, const char* key, const char*, const Svector4 value, Svector4, Svector4, s16) override
	{
		w_debug_info(fl, key, "vec4s16");
		writer(fl).w_u16(static_cast<u16>(value.x));
		writer(fl).w_u16(static_cast<u16>(value.y));
		writer(fl).w_u16(static_cast<u16>(value.z));
		writer(fl).w_u16(static_cast<u16>(value.w));
	}
	void w_str(u64 fl, const char* key, const char*, const str_shared value, const u_token*, int) override
	{
		w_debug_info(fl, key, "stringz");
		w_stringz(fl, value);
	}
	void w_str(u64 fl, const char* key, const char*, const u_string<32> value, const u_token*, int) override
	{
		w_debug_info(fl, key, "stringz");
		w_stringz(fl, value);
	}
	void w_str(u64 fl, const char* key, const char*, const char* value, const u_token*, int) override
	{
		w_debug_info(fl, key, "char*");
		w_stringz(fl, value);
	}
	void w_str(u64 fl, const char* key, const char*, const str_shared value, const char*, int) override
	{
		w_debug_info(fl, key, "stringz");
		w_stringz(fl, value);
	}
	void w_str(u64 fl, const char* key, const char*, const u_string<32> value, const char*, int) override
	{
		w_debug_info(fl, key, "stringz");
		w_stringz(fl, value);
	}
	void w_str(u64 fl, const char* key, const char*, const char* value, const char*, int) override
	{
		w_debug_info(fl, key, "char*");
		w_stringz(fl, value);
	}
	void w_fp32(u64 fl, const char* key, const char*, float value, float, float, float, int) override
	{
		w_debug_info(fl, key, "fp32");
		writer(fl).w_fp32(value);
	}
	void w_fp32_q16(u64 fl, const char* key, const char*, float value, float min, float max, float, int) override
	{
		w_debug_info(fl, key, "fp32_q16");
		writer(fl).w_fp32_q16(value, min, max);
	}
	void w_fp32_q8(u64 fl, const char* key, const char*, float value, float min, float max, float, int) override
	{
		w_debug_info(fl, key, "fp32_q8");
		writer(fl).w_fp32_q8(value, min, max);
	}
	void w_angle(u64 fl, const char* key, const char*, float value, float, float, float, int) override
	{
		w_debug_info(fl, key, "angle");
		writer(fl).w_fp32(value);
	}
	void w_angle16(u64 fl, const char* key, const char*, float value, float, int) override
	{
		w_debug_info(fl, key, "angle16");
		writer(fl).w_angle16(value);
	}
	void w_angle8(u64 fl, const char* key, const char*, float value, float, int) override
	{
		w_debug_info(fl, key, "angle8");
		writer(fl).w_angle8(value);
	}
	void w_dir(u64 fl, const char* key, const char*, const Fvector3 value) override
	{
		w_debug_info(fl, key, "dir, vec3f");
		writer(fl).w_dir(value);
	}
	void w_flags8(u64 fl, const char* key, const u_quadra*, const flags8 value) override
	{
		w_debug_info(fl, key, "flags8");
		writer(fl).w_u8(value.flags);
	}
	void w_flags16(u64 fl, const char* key, const u_quadra*, const flags16 value) override
	{
		w_debug_info(fl, key, "flags16");
		writer(fl).w_u16(value.flags);
	}
	void w_flags32(u64 fl, const char* key, const u_quadra*, const flags32 value) override
	{
		w_debug_info(fl, key, "flags32");
		writer(fl).w_u32(value.flags);
	}
	void w_pose(u64 fl, const char* key, const char*, const Fmatrix value, float, float) override
	{
		w_debug_info(fl, key, "pose, matrix");
		writer(fl).w(&value.i, 12);
		writer(fl).w(&value.j, 12);
		writer(fl).w(&value.k, 12);
		writer(fl).w(&value.c, 12);
	}
	void w_pose_43T(u64 fl, const char* key, const char*, const Fmatrix43 value, float, float) override
	{
		w_debug_info(fl, key, "pose, matrix_43T");
		writer(fl).w_matrix_43T(value);
	}
	void w_texture(u64 fl, const char* key, const char* caption, const str_shared value) override
	{
		w_debug_info(fl, key, "texture");
		w_str(fl, key, caption, value, static_cast<const char*>(nullptr), 0);
	}
	void w_material(u64 fl, const char* key, const char* caption, const u8, const str_shared value) override
	{
		w_debug_info(fl, key, "material");
		w_str(fl, key, caption, value, static_cast<const char*>(nullptr), 0);
	}
	void w_shader(u64 fl, const char* key, const char* caption, const str_shared value) override
	{
		w_debug_info(fl, key, "shader");
		w_str(fl, key, caption, value, static_cast<const char*>(nullptr), 0);
	}
	void w_file(u64 fl, const char* key, const char* caption, const str_shared value, const char*, const char*, u32, u32) override
	{
		w_debug_info(fl, key, "file");
		w_str(fl, key, caption, value, static_cast<const char*>(nullptr), 0);
	}
	void w_tex_frame(u64 fl, const char* key, const char* caption, const u16 value, const char*, u16, u16) override
	{
		w_debug_info(fl, key, "tex_frame, u16");
		w_u16(fl, key, caption, value, 0, u16(-1), 0);
	}
	void w_tex_frame(u64 fl, const char* key, const char* caption, const u_vector32<u16> value, const char*, u16, u16, u8) override
	{
		w_debug_info(fl, key, "tex_frame, u_vector<u16>");
		w_u16_array(fl, key, caption, value, 0, u16(-1), 0);
	}
	void w_tex_pixel(u64 fl, const char* key, const char* caption, const u_vector32<u32> value, const char*, u16, u16) override
	{
		w_debug_info(fl, key, "tex_pixel, u_vector<u32>");
		w_u32_array(fl, key, caption, value, 0, u32(-1), 0);
	}
	void w_button(u64, const char*, const char*, const char*, const fastdelegate::FastDelegate2<u32, u32, void>*) override {}
	void w_guid(u64 fl, const char* key, const char*, const guid* value) override
	{
		w_debug_info(fl, key, "guid");
		if (value)
			writer(fl).w(value, 16);
	}
	ARCHIVE_PTR w_section_s(u64 fl, const char* key, const char* caption) override
	{
		return do_w_section_s(this, fl, key, caption);
	}
	ArchiveArrBase w_array_s(u64 fl, const char* key, const char* caption, u32 size, const char* value_key_format, const char* value_caption_format, const fastdelegate::FastDelegate2<u32, u32, void>* add_cb, const fastdelegate::FastDelegate2<u32, u32, void>* rem_cb) override;
	ArchiveArrBase w_array_i_s(u64 fl, u32 size, const char* value_key_format, const char* value_caption_format, const fastdelegate::FastDelegate2<u32, u32, void>* add_cb, const fastdelegate::FastDelegate2<u32, u32, void>* rem_cb) override;

	void w_u8_array(u64 fl, const char* key, const char* caption, const u8* arr, const u32 arr_size, u8 min, u8 max, u8 inc) override;
	void w_u8_array(u64 fl, const char* key, const char* caption, const u_vector32<u8> arr, u8 min, u8 max, u8 inc) override;
	void w_u16_array(u64 fl, const char* key, const char* caption, const u_vector32<u16> arr, u16 min, u16 max, u16 inc) override;
	void w_u32_array(u64 fl, const char* key, const char* caption, const u32* arr, const u32 arr_size, u32 min, u32 max, u32 inc) override;
	void w_u32_array(u64 fl, const char* key, const char* caption, const u_vector32<u32> arr, u32 min, u32 max, u32 inc) override;
	void w_s32_array(u64 fl, const char* key, const char* caption, const u_vector32<s32> arr, s32 min, s32 max, s32 inc) override;
	void w_fp32_array(u64 fl, const char* key, const char* caption, const u_vector32<float>* arr, float min, float max, float inc) override;
	void w_identifier(u64 fl, const char* key, const char* caption, const u_identifier*, const u_token*, int) override
	{
		w_u32(fl, key, caption, 0u, 0u, u32(-1), 0u);
	}
	void w_identifier(u64 fl, const char* key, const char* caption, const u_identifier*) override
	{
		w_u32(fl, key, caption, 0u, 0u, u32(-1), 0u);
	}
	void w_choose(u64 fl, const char* key, const char* caption, const str_shared* val, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override
	{
		w_debug_info(fl, key, "choose");
		w_str(fl, key, caption, val ? *val : str_shared{}, static_cast<const char*>(nullptr), 0);
	}
	void w_choose_array(u64 fl, const char* key, const char* caption, const u_vector32<str_shared> val, u32, u32, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override;
	void w_choose_array(u64 fl, const char* key, const char* caption, const u_string<32> val, u32, u32, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override;
};

// Concrete pooled binary stream archive implementation.
class archive_stream_impl : public archive_stream<archive_stream_impl, archive>
{
public:
	static archive_stream_impl* create(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable);
	static archive_stream_impl* create(vfs::iwriter* w, u8 modes, archive_stable* stable);
	static archive_stream_impl* create(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& parent, u64 fl, const char* key);
	static archive_stream_impl* create(u32 arch_chunk_idx, vfs::iwriter* w, archive& parent, u64 fl, const char* key);

	void destroy_me() override;
	const char* archive_id() const override { return "stream"; }
};

ARCHIVE_PTR create_archive_stream(vfs::ireader* data, const vfs::reader_base& reader, archive_stable* stable);
UCORE_API ARCHIVE_PTR create_archive_stream(const gtl::intrusive_ptr<vfs::ireader>& data, const vfs::reader_base& reader, archive_stable* stable);
ARCHIVE_PTR create_archive_stream(vfs::iwriter* w, u8 modes, archive_stable* stable);
UCORE_API ARCHIVE_PTR create_archive_stream(const gtl::intrusive_ptr<vfs::iwriter>& w, u8 modes, archive_stable* stable);
ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, const vfs::reader_base& reader, archive& parent, u64 fl, const char* key);
ARCHIVE_PTR create_archive_stream(u32 arch_chunk_idx, vfs::iwriter* w, archive& parent, u64 fl, const char* key);

#include "archive_stream_inline.h"

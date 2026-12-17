#pragma once

#include <cctype>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "archive.h"
#include "archive_stream.h"
#include "vfs_streams.h"
#include "u_compressor.h"

UCORE_API guid generate_guid();
UCORE_API void guid2str(const guid& g, u_string<32>& result);
UCORE_API void guid2str(const guid& g, char* str, u32 str_size);
UCORE_API bool str2guid(const char* s, guid& g);
UCORE_API u32 base64_ascii_len(u32 len);
UCORE_API const char* base64_encode(const char* buf, u32 len, char* out, u32 out_len);
UCORE_API int base64_decode(const char* buf, u32 len, char* out, u32& out_len);

namespace archive_text_internal
{
	enum eentry_type : u32
	{
		eentry_type_str = 1,
		eentry_type_num = 2,
		eentry_type_sub = 4,
	};

	struct entry
	{
		const char* key = nullptr;
		union
		{
			const char* strvalue = nullptr;
			double numvalue;
			u32 subvalue;
		};
		u32 keycrc = u32(-1);
		u32 keysize : 10;
		u32 valuesize : 19;
		u32 type : 3;

		entry() : keysize(0), valuesize(0), type(0) {}

		void assign_key(const char* k, u32 ksize)
		{
			key = k;
			keycrc = u32(-1);
			keysize = ksize & 0x3FFu;
			R_ASSERT2(keysize == ksize, "key is too long");
		}

		void assign_str(const char* str, u32 strsize)
		{
			strvalue = str;
			valuesize = strsize & 0x7FFFFu;
			type = eentry_type_str;
			R_ASSERT2(valuesize == strsize, "str is too long");
		}

		void assign_num(double num)
		{
			numvalue = num;
			valuesize = 0;
			type = eentry_type_num;
		}

		bool valuebool() const
		{
			R_ASSERT(eentry_type_str == type);
			return valuesize == 4; // "true" (4) vs "false" (5)
		}

		str_shared keystring() const
		{
			if (!key)
				return str_shared();
			if (keysize == 0)
				return str_shared("");
			char buf[1024]{};
			const u32 len = keysize < sizeof(buf) ? keysize : static_cast<u32>(sizeof(buf) - 1);
			std::memcpy(buf, key, len);
			buf[len] = '\0';
			return str_shared(buf);
		}
	};

	struct text_data
	{
		gtl::intrusive_ptr<vfs::ireader> data;
		u_hvector<entry, 256, allocator_t, u32> entries;

		~text_data() = default;
	};
	static_assert(sizeof(text_data) == 6184, "archive_text_internal::text_data must be 6184 bytes");
}

UCORE_API void parse_file(const char* name, const gtl::intrusive_ptr<vfs::ireader>& file, u_hvector<archive_text_internal::entry, 256, allocator_t, u32>& entries);

template <typename T>
class archive_array_impl_text : public archive_array_impl<T>
{
	typedef archive_array_impl<T> inherited;
	typedef gtl::intrusive_ptr<T, intrusive_base_pool, gtl::intrusive_default_functionality, gtl::thread_unsafe_inc_dec<intrusive_base_pool>> ClassPtr;

protected:
	u_vector16<str_shared, allocator_t, u16> _sections;

public:
	void construct(const ClassPtr& array_archive, u64 attr_flag, u32 size, bool store_count, bool sort_needed)
	{
		if (array_archive->is_text())
		{
			inherited::construct(array_archive, attr_flag, size, false);
			if (!array_archive->writing())
			{
				_sections.clear();
				R_ASSERT(array_archive->enum_sections(_sections, true, false));
				this->_count = _sections.size();
				if (sort_needed && _sections.size() > 1)
				{
					std::sort(_sections.begin(), _sections.end(),
						[](const str_shared& a, const str_shared& b)
						{
							return std::strcmp(a.c_str() ? a.c_str() : "", b.c_str() ? b.c_str() : "") < 0;
						});
				}
			}
		}
		else
		{
			inherited::construct(array_archive, attr_flag, size, store_count);
		}
	}
};
static_assert(sizeof(archive_array_impl_text<archive>) == 104, "archive_array_impl_text<archive> must be 104 bytes");

// Read-only text archive implementation parsing Lua-like key/value and braced subsection files.
template <typename Derived, typename Base>
class archive_text : public archive_impl<Derived, Base>
{
protected:
	archive_text_internal::text_data* _data = nullptr;
	u32 _subsection = u32(-1);
	u32 _index = 0;

	const u_hvector<archive_text_internal::entry, 256, allocator_t, u32>& entries() const
	{
		R_ASSERT(_data && _data->data);
		return _data->entries;
	}

	void get_range(u32& start, u32& finish) const;
	bool find_entry(int type, const char* key, u32& idx) const;
	u32 count_array_elements() const;

	template <typename NumT>
	NumT r_num(const archive_text_internal::entry& e, const char* format) const;

	void r_str_entry(const archive_text_internal::entry& e, const char* key, str_shared& result, str_type t) const;
	void r_str_entry(const archive_text_internal::entry& e, const char* key, u_string<32>& result) const;

	template <typename VecT>
	void r_array_old(u32 idx, VecT& arr) const;

	template <typename VecT>
	void r_array(u32 idx, const char* key, VecT& arr) const;

	Fvector3 r_vec3f_idx(u32 idx, const char* key) const;
	bool r_position_rotation(u64 fl, const char* key, Fmatrix& result) const;

public:
	archive_text() = default;
	virtual ~archive_text();

	void construct(const char* file_name);
	void construct(u32 subsection_idx, archive_text_internal::text_data* data);

	ARCHIVE_PTR do_r_section_s(archive* arch, u64 fl, const char* key);
	ARCHIVE_PTR do_w_section_s(archive*, u64, const char*, const char*) { return nullptr; }

	bool is_empty() override { return !_data || !_data->data || _data->entries.empty(); }
	int is_text() const override { return 1; }
	template <typename VecT, typename Conv>
	int do_enum_sections(VecT& result, bool sections_only, bool lowercase, Conv conv) const
	{
		if (!_data || !_data->data || _data->entries.empty())
			return 1;
		u32 start = 0, finish = 0;
		get_range(start, finish);
		const auto& ents = entries();
		for (u32 i = start; i <= finish && i < ents.size(); ++i)
		{
			const auto& e = ents[i];
			const bool is_sub = (e.type == archive_text_internal::eentry_type_sub);
			if (!sections_only || is_sub)
			{
				char buf[1024]{};
				const u32 len = e.keysize < sizeof(buf) ? e.keysize : static_cast<u32>(sizeof(buf) - 1);
				if (e.key && len)
				{
					std::memcpy(buf, e.key, len);
					if (lowercase)
					{
						for (u32 k = 0; k < len; ++k)
							buf[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(buf[k])));
					}
				}
				buf[len] = '\0';
				result.push_back(conv(buf, len));
			}
			if (is_sub)
				i += e.subvalue;
		}
		return 1;
	}

	int enum_sections(u_vector16<u_string<32>, allocator_t, u16>& sections, bool sections_only, bool lowercase) override
	{
		return do_enum_sections(sections, sections_only, lowercase,
			[](const char* s, u32 len) { return u_string<32>(s, len); });
	}
	int enum_sections(u_vector16<str_shared, allocator_t, u16>& sections, bool sections_only, bool lowercase) override
	{
		return do_enum_sections(sections, sections_only, lowercase,
			[](const char* s, u32 len) { return str_shared(len, s); });
	}
	void delete_section(const char*) override {}
	void skip_section(u64, const char*) override {}
	bool save_as(const char*) override { return false; }
	void reset_for_reading(archive_stable*) override { this->force_read_mode(); }
	void reset_for_writing(archive_stable*) override { R_ASSERT2(false, "archive_text is read-only"); }

	u16 r_version(u16 version) override { (void)version; return r_u16(0x10000u, "version"); }
	bool r_bool(u64 fl, const char* key) override;
	void r_bool8(u64 fl, const char* key,
		const char* k0, bool* v0,
		const char* k1, bool* v1,
		const char* k2, bool* v2,
		const char* k3, bool* v3,
		const char* k4, bool* v4,
		const char* k5, bool* v5,
		const char* k6, bool* v6,
		const char* k7, bool* v7) override;

	u8 r_u8(u64 fl, const char* key) override { return static_cast<u8>(r_u32(fl, key)); }
	u16 r_u16(u64 fl, const char* key) override { return static_cast<u16>(r_u32(fl, key)); }
	u32 r_u32(u64 fl, const char* key) override;
	s32 r_s32(u64 fl, const char* key) override;

	Fvector2 r_vec2f(u64 fl, const char* key) override;
	Fvector3 r_vec3f(u64 fl, const char* key) override;
	Fvector4 r_vec4f(u64 fl, const char* key) override;
	Fvector2 r_ang2f(u64 fl, const char* key) override { Fvector2 v = r_vec2f(fl, key); v.x = deg2rad(v.x); v.y = deg2rad(v.y); return v; }
	Fvector3 r_ang3f(u64 fl, const char* key) override { Fvector3 v = r_vec3f(fl, key); v.x = deg2rad(v.x); v.y = deg2rad(v.y); v.z = deg2rad(v.z); return v; }
	Fvector4 r_color(u64 fl, const char* key) override { return r_vec4f(fl, key); }
	u32 r_color_u32(u64 fl, const char* key) override;
	Ivector3 r_vec3i(u64 fl, const char* key) override;
	Ivector4 r_vec4i(u64 fl, const char* key) override;
	Svector4 r_vec4s16(u64 fl, const char* key) override;

	str_shared r_str(u64 fl, const char* key, str_type type) override;
	void r_str(u64 fl, const char* key, u_string<32>* result) override;
	float r_fp32(u64 fl, const char* key) override;
	float r_fp32_q16(u64 fl, const char* key, float, float) override { return r_fp32(fl, key); }
	float r_fp32_q8(u64 fl, const char* key, float, float) override { return r_fp32(fl, key); }
	float r_angle(u64 fl, const char* key) override { return deg2rad(r_fp32(fl, key)); }
	float r_angle16(u64 fl, const char* key) override { return r_angle(fl, key); }
	float r_angle8(u64 fl, const char* key) override { return r_angle(fl, key); }
	Fvector3 r_dir(u64 fl, const char* key) override { return r_vec3f(fl, key); }
	flags8 r_flags(u64 fl, const char* key, const u_quadra*) override { return flags8{ r_u8(fl, key) }; }
	flags16 r_flags16(u64 fl, const char* key, const u_quadra*) override { return flags16{ r_u16(fl, key) }; }
	flags32 r_flags32(u64 fl, const char* key, const u_quadra*) override { return flags32{ r_u32(fl, key) }; }
	Fmatrix r_pose(u64 fl, const char* key) override;
	Fmatrix43 r_pose_43T(u64 fl, const char* key) override;

	str_shared r_texture(u64 fl, const char* key) override { return r_str(fl, key, default_string); }
	str_shared r_material(u64 fl, const char* key) override { return r_str(fl, key, default_string); }
	str_shared r_shader(u64 fl, const char* key) override { return r_str(fl, key, default_string); }
	str_shared r_file(u64 fl, const char* key) override { return r_str(fl, key, default_string); }
	u16 r_tex_frame(u64 fl, const char* key) override { return r_u16(fl, key); }
	void r_tex_frame(u64 fl, const char* key, u_vector32<u16>* arr) override { r_u16_array(fl, key, arr); }
	void r_tex_pixel(u64 fl, const char* key, u_vector32<u32>* arr) override { r_u32_array(fl, key, arr); }
	void r_button(u64, const char*) override {}
	void r_guid(u64 fl, const char* key, guid* value) override;
	ARCHIVE_PTR r_section_s(u64 fl, const char* key) override { return do_r_section_s(this, fl, key); }
	intrusive_ptr<archive_array_base<archive>> r_array_s(u64 fl, const char* key, const char* value_key_format, bool sort_needed) override;
	intrusive_ptr<archive_array_base<archive>> r_array_i_s(u64 fl, const char* value_key_format, bool sort_needed) override;

	void r_u8_array(u64 fl, const char* key, u8* arr, u32* arr_size) override;
	void r_u8_array(u64 fl, const char* key, u_vector32<u8>* arr) override;
	void r_u16_array(u64 fl, const char* key, u_vector32<u16>* arr) override;
	void r_u32_array(u64 fl, const char* key, u32* arr, u32* arr_size) override;
	void r_u32_array(u64 fl, const char* key, u_vector32<u32>* arr) override;
	void r_s32_array(u64 fl, const char* key, u_vector32<int>* arr) override;
	void r_fp32_array(u64 fl, const char* key, u_vector32<float>* arr) override;

	u_identifier* r_identifier(u64 fl, const char* key, str_type) override { (void)r_u32(fl, key); return nullptr; }
	str_shared r_choose(u64 fl, const char* key, archive_def::array_item_type) override { return r_str(fl, key, default_string); }
	u32 r_choose_array(u64 fl, const char* key, u_vector32<str_shared>* res, archive_def::array_item_type) override;
	u32 r_choose_array(u64 fl, const char* key, u_string<32>* res, archive_def::array_item_type) override;

	// Write interface (read-only archive: no-op / returns nullptr)
	void w_version(u16) override {}
	void w_bool(u64, const char*, const char*, bool, const char*, const char*) override {}
	void w_bool8(u64, const char*, const char*, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool, u64, const char*, const char*, bool) override {}
	void w_bool8(u64, const char*, const char*, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool, const char*, const char*, bool) override {}
	void w_u8(u64, const char*, const char*, const u_token*, u8) override {}
	void w_u8(u64, const char*, const char*, u8, u8, u8, u8) override {}
	void w_u16(u64, const char*, const char*, const u_token*, u16) override {}
	void w_u16(u64, const char*, const char*, u16, u16, u16, u16) override {}
	void w_u32(u64, const char*, const char*, const u_token*, u32) override {}
	void w_u32(u64, const char*, const char*, u32, u32, u32, u32) override {}
	void w_s32(u64, const char*, const char*, const u_token*, s32) override {}
	void w_s32(u64, const char*, const char*, s32, s32, s32, s32) override {}
	void w_vec2f(u64, const char*, const char*, Fvector2, Fvector2, Fvector2, float, int) override {}
	void w_vec3f(u64, const char*, const char*, Fvector3, Fvector3, Fvector3, float, int) override {}
	void w_vec4f(u64, const char*, const char*, Fvector4, Fvector4, Fvector4, float, int) override {}
	void w_ang2f(u64, const char*, const char*, Fvector2, Fvector2, Fvector2, float, int) override {}
	void w_ang3f(u64, const char*, const char*, Fvector3, Fvector3, Fvector3, float, int) override {}
	void w_color(u64, const char*, const char*, Fvector4) override {}
	void w_color_u32(u64, const char*, const char*, u32) override {}
	void w_vec3i(u64, const char*, const char*, Ivector3, Ivector3, Ivector3, int) override {}
	void w_vec4i(u64, const char*, const char*, Ivector4, Ivector4, Ivector4, int) override {}
	void w_vec4s16(u64, const char*, const char*, const Svector4, Svector4, Svector4, s16) override {}
	void w_str(u64, const char*, const char*, const str_shared, const u_token*, int) override {}
	void w_str(u64, const char*, const char*, const u_string<32>, const u_token*, int) override {}
	void w_str(u64, const char*, const char*, const char*, const u_token*, int) override {}
	void w_str(u64, const char*, const char*, const str_shared, const char*, int) override {}
	void w_str(u64, const char*, const char*, const u_string<32>, const char*, int) override {}
	void w_str(u64, const char*, const char*, const char*, const char*, int) override {}
	void w_fp32(u64, const char*, const char*, float, float, float, float, int) override {}
	void w_fp32_q16(u64, const char*, const char*, float, float, float, float, int) override {}
	void w_fp32_q8(u64, const char*, const char*, float, float, float, float, int) override {}
	void w_angle(u64, const char*, const char*, float, float, float, float, int) override {}
	void w_angle16(u64, const char*, const char*, float, float, int) override {}
	void w_angle8(u64, const char*, const char*, float, float, int) override {}
	void w_dir(u64, const char*, const char*, const Fvector3) override {}
	void w_flags8(u64, const char*, const u_quadra*, const flags8) override {}
	void w_flags16(u64, const char*, const u_quadra*, const flags16) override {}
	void w_flags32(u64, const char*, const u_quadra*, const flags32) override {}
	void w_pose(u64, const char*, const char*, const Fmatrix, float, float) override {}
	void w_pose_43T(u64, const char*, const char*, const Fmatrix43, float, float) override {}
	void w_texture(u64, const char*, const char*, const str_shared) override {}
	void w_material(u64, const char*, const char*, const u8, const str_shared) override {}
	void w_shader(u64, const char*, const char*, const str_shared) override {}
	void w_file(u64, const char*, const char*, const str_shared, const char*, const char*, u32, u32) override {}
	void w_tex_frame(u64, const char*, const char*, const u16, const char*, u16, u16) override {}
	void w_tex_frame(u64, const char*, const char*, const u_vector32<u16>, const char*, u16, u16, u8) override {}
	void w_tex_pixel(u64, const char*, const char*, const u_vector32<u32>, const char*, u16, u16) override {}
	void w_button(u64, const char*, const char*, const char*, const fastdelegate::FastDelegate2<u32, u32, void>*) override {}
	void w_guid(u64, const char*, const char*, const guid*) override {}
	ARCHIVE_PTR w_section_s(u64, const char*, const char*) override { return nullptr; }
	ArchiveArrBase w_array_s(u64, const char*, const char*, u32, const char*, const char*, const fastdelegate::FastDelegate2<u32, u32, void>*, const fastdelegate::FastDelegate2<u32, u32, void>*) override { return ArchiveArrBase{}; }
	ArchiveArrBase w_array_i_s(u64, u32, const char*, const char*, const fastdelegate::FastDelegate2<u32, u32, void>*, const fastdelegate::FastDelegate2<u32, u32, void>*) override { return ArchiveArrBase{}; }
	void w_u8_array(u64, const char*, const char*, const u8*, const u32, u8, u8, u8) override {}
	void w_u8_array(u64, const char*, const char*, const u_vector32<u8>, u8, u8, u8) override {}
	void w_u16_array(u64, const char*, const char*, const u_vector32<u16>, u16, u16, u16) override {}
	void w_u32_array(u64, const char*, const char*, const u32*, const u32, u32, u32, u32) override {}
	void w_u32_array(u64, const char*, const char*, const u_vector32<u32>, u32, u32, u32) override {}
	void w_s32_array(u64, const char*, const char*, const u_vector32<s32>, s32, s32, s32) override {}
	void w_fp32_array(u64, const char*, const char*, const u_vector32<float>*, float, float, float) override {}
	void w_identifier(u64, const char*, const char*, const u_identifier*, const u_token*, int) override {}
	void w_identifier(u64, const char*, const char*, const u_identifier*) override {}
	void w_choose(u64, const char*, const char*, const str_shared*, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override {}
	void w_choose_array(u64, const char*, const char*, const u_vector32<str_shared>, u32, u32, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override {}
	void w_choose_array(u64, const char*, const char*, const u_string<32>, u32, u32, archive_def::array_item_type, const fastdelegate::FastDelegate2<choose::pattern*, u_vector<choose::item>&, void>*, const intrusive_ptr<choose::fill_data>*) override {}
};

// Concrete pooled text archive implementation.
class archive_text_impl : public archive_text<archive_text_impl, archive>
{
public:
	void destroy_me() override;
	const char* archive_id() const override { return "text"; }
};

UCORE_API ARCHIVE_PTR create_archive_text(const char* file_name);
ARCHIVE_PTR create_archive_text(u32 subsection_idx, archive_text_internal::text_data* data);

#include "archive_text_inline.h"

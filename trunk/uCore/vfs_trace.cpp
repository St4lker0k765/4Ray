#include "stdafx.h"
#include "vfs.h"

vfs::internal_data vfs::Stream{};
UCORE_API vfs::tracer vfs::trace;

namespace
{
	void trace_resource(
		bool enabled,
		const str_shared& type_name,
		vfs::resourse_type type,
		const char* name,
		bool force_trace_allowed = false,
		const char* info = nullptr)
	{
		if (!enabled)
			return;

		vfs::log_resource(&type_name, name, force_trace_allowed, info);
		vfs::copy_resource(type, name);
	}
}

vfs::tracer::tracer()
{
	_types[rt_file] = "file";
	_types[rt_track] = "track";
	_types[rt_model] = "model";
	_types[rt_mesh] = "mesh";
	_types[rt_cform] = "cform";
	_types[rt_physx] = "physx_model";
	_types[rt_physx_cloth] = "physx_model_cloth";
	_types[rt_tex] = "tex";
	_types[rt_sound] = "sound";
	_types[rt_sound_pf] = "sound_pf";
	_types[rt_shader] = "shader";
	_types[rt_video] = "video";
	_types[rt_config_bin] = "config_bin";
	_types[rt_fxa] = "facefx";
	_types[rt_stable] = "stable";
	_types[rt_font] = "font";
	_types[rt_cc] = "color_cube";
	_types[rt_motion] = "motion";
	_types[rt_system] = "system";
	_types[rt_modifier] = "modifier";
	_types[rt_effect] = "effect";
	_types[rt_music] = "music";
	_types[rt_loc_str] = "loc_str";
	_types[rt_identifier] = "identifier";
	_types[rt_env] = "env";
	_types[rt_group] = "group";

	for (int k = 0; k < rt_count; k++)
		R_ASSERT(_types[k].size());
}

void vfs::tracer::begin()
{
	Stream.F = nullptr;
	Stream.tr = nullptr;
	Stream.making_branch = false;
	_enabled = false;

	const char* params = core.params();
	if (!strstr(params, "-trace") || strstr(params, "-editor"))
	{
		if (strstr(params, "-trcdbg"))
			Stream.tr = u_new<u_map<str_shared, u_map<u_string<32>, bool>>>();
	}
	else
	{
		_enabled = true;
		const char* map_arg = strstr(params, "-map");
		R_ASSERT2(map_arg, "cannot trace without a valid MAP (failed to find -map)");

		map_arg += 4;
		while (*map_arg == ' ' || *map_arg == '\t')
			++map_arg;

		string_path Source{};
		size_t map_len = 0;
		while (map_arg[map_len] && map_arg[map_len] != ' ' && map_arg[map_len] != '\t' &&
			   map_arg[map_len] != '\r' && map_arg[map_len] != '\n' && map_len < sizeof(Source) - 1)
		{
			Source[map_len] = map_arg[map_len];
			++map_len;
		}
		Source[map_len] = '\0';

		u_string<32> file_path;
		file_path.assign(Source);
		file_path.trim();
		file_path.lwr();
		_map_name = file_path.c_str();

		const char* out = _output_dir.size() ? _output_dir.c_str() : "\\";
		u_string<32> trace_path;
		trace_path.set("%slogs\\trace\\%s.trace", out, _map_name.c_str());

		vfs::path_build_os(trace_path.c_str());
		Stream.F = fopen(trace_path.c_str(), "wt");
		Stream.marker = "startup";
		Stream.id = "";
	}

	if (strstr(params, "-branch_trace"))
	{
		Stream.making_branch = true;
		if (!Stream.tr)
			Stream.tr = u_new<u_map<str_shared, u_map<u_string<32>, bool>>>();
	}

	Stream.trace_allowed = true;
}

void vfs::tracer::end()
{
	if (Stream.F)
	{
		fclose(Stream.F);
		Stream.F = nullptr;

		u_string<32> dst;
		dst.set("%strace\\%s.trace", "logs\\", _map_name.c_str());

		u_string<32> src;
		const char* o_dir = _output_dir.size() ? _output_dir.c_str() : "\\";
		src.set("%slogs\\trace\\%s.trace", o_dir, _map_name.c_str());

		vfs::file_copy_os(src.c_str(), dst.c_str(), true);
	}

	if (Stream.tr)
	{
		delete Stream.tr;
		Stream.tr = nullptr;
	}

	_enabled = false;
}

void vfs::tracer::camera_track(const char* name)
{
	trace_resource(_enabled, _types[rt_track], rt_track, name);
}

void vfs::tracer::cc(const char* name)
{
	trace_resource(_enabled, _types[rt_cc], rt_cc, name, true);
}

void vfs::tracer::cform(const char* name)
{
	trace_resource(_enabled, _types[rt_cform], rt_cform, name);
}

void vfs::tracer::config_bin(const char* name)
{
	trace_resource(_enabled, _types[rt_config_bin], rt_config_bin, name);
}

void vfs::tracer::effect(const char* name)
{
	trace_resource(_enabled, _types[rt_effect], rt_effect, name);
}

void vfs::tracer::env(const char* name)
{
	trace_resource(_enabled, _types[rt_env], rt_env, name);
}

void vfs::tracer::file(const char* name)
{
	if (_enabled)
	{
		vfs::log_file(_types[rt_file].c_str(), name);
		vfs::copy_resource(rt_file, name);
	}
}

u_string<32> vfs::tracer::file_name(const char* map)
{
	u_string<32> res;
	return file_name(res, map);
}

u_string<32> vfs::tracer::file_name(u_string<32>& result, const char* map)
{
	const char* out = _output_dir.size() ? _output_dir.c_str() : "\\";
	result.set("%slogs\\trace\\%s.trace", out, map ? map : "");
	return result;
}

u_string<32> vfs::tracer::file_name2(const char* map)
{
	u_string<32> res;
	return file_name2(res, map);
}

u_string<32> vfs::tracer::file_name2(u_string<32>& result, const char* map)
{
	result.set("%strace\\%s.trace", "logs\\", map ? map : "");
	return result;
}

void vfs::tracer::font(const char* name)
{
	trace_resource(_enabled, _types[rt_font], rt_font, name);
}

void vfs::tracer::fxa(const char* name)
{
	trace_resource(_enabled, _types[rt_fxa], rt_fxa, name);
}

void vfs::tracer::get_branch_files(u_vector<u_vector32<str_shared, allocator_t, u32>, allocator_t, u16>& /*list*/)
{
}

void vfs::tracer::get_branch_files(u_vector<str_shared>* list)
{
	vfs::commit_copying(list);
}

void vfs::tracer::group(const char* name)
{
	if (_enabled)
		vfs::copy_resource(rt_group, name);
}

void vfs::tracer::identifier(const char* name, str_type stype)
{
	if (_enabled && name && *name)
	{
		R_ASSERT(stype);
		if (Stream.F)
			fprintf(Stream.F, "%s\t%s\t%s\t%d,%s\n", Stream.marker.c_str(), Stream.id.c_str(), _types[rt_identifier].c_str(), stype, name);
	}
}

void vfs::tracer::loc_str(const char* name)
{
	trace_resource(_enabled, _types[rt_loc_str], rt_loc_str, name);
}

void vfs::tracer::mark_editor()
{
	Stream.marker.assign("editor");
	Stream.trace_allowed = true;
}

void vfs::tracer::mark_map(const char* name)
{
	Stream.marker.assign("mapload");
	Stream.id.assign(name ? name : "");
	Stream.trace_allowed = true;
}

void vfs::tracer::mark_running()
{
	Stream.marker.assign("run");
	Stream.trace_allowed = false;
}

void vfs::tracer::mesh(const char* name)
{
	if (!_enabled || !name || !*name)
		return;

	const int cnt = sz_item_count(name, ',');
	for (int i = 0; i < cnt; i++)
	{
		string_path buf{};
		const char* item = sz_item(name, i, buf, sizeof(buf), ',', "", false);
		trace_resource(true, _types[rt_mesh], rt_mesh, item);
	}
}

void vfs::tracer::model(const char* name)
{
	trace_resource(_enabled, _types[rt_model], rt_model, name);
}

void vfs::tracer::modifier(const char* name)
{
	trace_resource(_enabled, _types[rt_modifier], rt_modifier, name);
}

void vfs::tracer::motion(const char* name)
{
	trace_resource(_enabled, _types[rt_motion], rt_motion, name);
}

void vfs::tracer::motion_src(const char* name)
{
	if (_enabled)
		vfs::copy_resource(rt_motion, name);
}

void vfs::tracer::music(const char* name)
{
	trace_resource(_enabled, _types[rt_music], rt_music, name);
}

void vfs::tracer::output_dir(const str_shared& dir)
{
	_output_dir = dir;
}

str_shared vfs::tracer::output_dir()
{
	return _output_dir;
}

void vfs::tracer::physx_cloth(const char* name)
{
	trace_resource(_enabled, _types[rt_physx_cloth], rt_physx_cloth, name);
}

void vfs::tracer::physx_model(const char* name)
{
	if (!_enabled || !name || !*name)
		return;

	string_path nm{};
	sz_cpy(nm, sizeof(nm), name);
	if (char* dot = strrchr(nm, '.'))
		*dot = '\0';

	vfs::log_resource(&_types[rt_physx], nm, false, nullptr);
	vfs::copy_resource(rt_physx, name);
}

void vfs::tracer::shader(const char* name, const char* info)
{
	trace_resource(_enabled, _types[rt_shader], rt_shader, name, false, info);
}

void vfs::tracer::sound(const char* name, bool pf)
{
	if (!_enabled)
		return;

	const resourse_type type = pf ? rt_sound_pf : rt_sound;
	trace_resource(true, _types[type], type, name);
}

void vfs::tracer::stable(const char* name)
{
	trace_resource(_enabled, _types[rt_stable], rt_stable, name);
}

void vfs::tracer::system(const char* name)
{
	trace_resource(_enabled, _types[rt_system], rt_system, name);
}

void vfs::tracer::texture(const char* name)
{
	if (!_enabled || !Stream.trace_allowed || !name || !*name)
		return;

	string_path dest{};
	sz_concat(dest, sizeof(dest), "content\\textures\\", name, ".ani");

	vfs::ireader reader_storage;
	vfs::ireader* result = vfs::ropen(&reader_storage, dest);
	if (result && result->data())
	{
		string256 temp{};
		result->r_string(temp, sizeof(temp));
		while (!result->eof())
		{
			result->r_string(temp, sizeof(temp));
			sz_trim(temp);
			if (temp[0])
				trace_resource(true, _types[rt_tex], rt_tex, temp, true);
		}
	}

	if (*name != '$')
		trace_resource(true, _types[rt_tex], rt_tex, name, true);
}

u32 vfs::tracer::type_id(str_shared name)
{
	for (u32 i = 0; i < rt_count; i++)
	{
		if (_types[i] == name)
			return i;
	}
	return u32(-1);
}

str_shared vfs::tracer::type_name(u32 id)
{
	R_ASSERT(id < rt_count);
	return _types[id];
}

void vfs::tracer::video(const char* name)
{
	trace_resource(_enabled, _types[rt_video], rt_video, name);
}

namespace
{
	threading::mutex s_log_res_mutex("vfs_log_res");
	threading::mutex s_files_to_copy_mutex("vfs_files_to_copy");
	u_vector<str_shared> s_files_to_copy;
}

void vfs::log_file(const char* type, const char* name)
{
	if (Stream.F)
	{
		fprintf(Stream.F, "%s\t%s\t%s\t%s\t%s\n", Stream.marker.c_str(), Stream.id.c_str(), type, name, "");
	}
}

void vfs::log_resource(const str_shared* type, const char* name, bool force_trace_allowed, const char* info)
{
	if (!name || !*name)
		return;

	char info_buf[4096]{};
	if (info)
		sz_cpy(info_buf, sizeof(info_buf), info);

	if (Stream.F)
	{
		const char* type_str = (type && type->c_str()) ? type->c_str() : "";
		fprintf(Stream.F, "%s\t%s\t%s\t%s\t%s\n", Stream.marker.c_str(), Stream.id.c_str(), type_str, name, info_buf);
	}

	if (Stream.tr && type)
	{
		s_log_res_mutex.lock();
		auto type_it = Stream.tr->find(*type);
		const u_string<32> key(name);
		if (type_it != Stream.tr->end() && type_it->second.find(key) != type_it->second.end())
		{
			s_log_res_mutex.unlock();
			return;
		}

		if (force_trace_allowed || Stream.trace_allowed)
		{
			(*Stream.tr)[*type][key] = true;
		}
		else
		{
			const char* type_str = type->c_str() ? type->c_str() : "";
			rlog("log_resource is not allowed right now for type [%s] name [%s]", type_str, name);
			debug::fail("false", "invalid call of log_resource, see rlog for details", name, __FILE__, __FUNCTION__, __LINE__);
		}
		s_log_res_mutex.unlock();
	}
}

void vfs::copy_resource(resourse_type /*type*/, const char* res_name)
{
	if (!Stream.making_branch || !res_name)
		return;

	s_files_to_copy_mutex.lock();
	const str_shared name(res_name);
	if (std::find(s_files_to_copy.begin(), s_files_to_copy.end(), name) == s_files_to_copy.end())
		s_files_to_copy.push_back(name);
	s_files_to_copy_mutex.unlock();
}

void vfs::commit_copying(u_vector<str_shared>* list)
{
	if (!list)
		return;

	s_files_to_copy_mutex.lock();
	list->swap(s_files_to_copy);
	s_files_to_copy_mutex.unlock();
}

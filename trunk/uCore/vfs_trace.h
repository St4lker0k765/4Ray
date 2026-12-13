#pragma once

namespace vfs
{
	// Shared global state for active resource/branch trace capture.
	struct internal_data
	{
		FILE* F;
		u_string<32> marker;
		u_string<32> id;
		u_string<32> branch_dir;
		bool making_branch;
		bool trace_allowed;
		u_map<str_shared, u_map<u_string<32>, bool>>* tr;
	};
	extern internal_data Stream;

	// Records accessed engine assets during -trace / -branch_trace runs.
	class UCORE_API tracer
	{
	protected:
		str_shared _types[rt_count];
		str_shared _output_dir = "";
		str_shared _map_name = "";

		bool _enabled = false;
	public:
		tracer();

		void begin();
		void end();

		void camera_track(const char* name);
		void cc(const char* name);
		void cform(const char* name);
		void config_bin(const char* name);
		void effect(const char* name);
		void env(const char* name);
		void file(const char* name);
		// Builds full trace output path (<output_dir>logs\trace\<map>.trace) into result.
		u_string<32> file_name(const char* map);
		u_string<32> file_name(u_string<32>& result, const char* map);
		u_string<32> file_name2(const char* map);
		u_string<32> file_name2(u_string<32>& result, const char* map);
		void font(const char* name);
		void fxa(const char* name);
		// Commits queued branch-trace resource copies and populates list.
		void get_branch_files(u_vector<u_vector32<str_shared, allocator_t, u32>, allocator_t, u16>& list);
		void get_branch_files(u_vector<str_shared>* list);
		void group(const char* name);
		// Logs a shared/identifier string of kind stype to the active trace stream.
		void identifier(const char* name, str_type stype);
		void loc_str(const char* name);
		void mark_editor();
		void mark_map(const char* name);
		void mark_running();
		void mesh(const char* name);
		void model(const char* name);
		void modifier(const char* name);
		void motion(const char* name);
		void motion_src(const char* name);
		void music(const char* name);
		void output_dir(const str_shared& dir);
		str_shared output_dir();
		void physx_cloth(const char* name);
		void physx_model(const char* name);
		// Traces a shader resource and optional extra shader metadata string.
		void shader(const char* name, const char* info);
		// Traces a sound asset (rt_sound_pf when pf is true, otherwise rt_sound).
		void sound(const char* name, bool pf);
		void stable(const char* name);
		void system(const char* name);
		void texture(const char* name);
		// Looks up the resourse_type index for a type name, or u32(-1) if unknown.
		u32 type_id(str_shared name);
		// Returns the string name corresponding to a resourse_type index.
		str_shared type_name(u32 id);
		void video(const char* name);
	};
	extern UCORE_API tracer trace;
}

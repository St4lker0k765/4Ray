#pragma once

class cinput_manager_core;

namespace uinput
{
	struct configuration
	{
		HWND* handle;
		bool init_mouse;
		bool init_keyboard;
		bool init_xbox;
		bool exclusive;
	};
	struct manager
	{
		virtual void _initialize(uinput::configuration* config) = 0;
		virtual void _destroy() = 0;
		virtual u32 active_user() = 0;
		virtual u64 active_gamepad() = 0;
		virtual void reset_active_user() = 0;
		virtual uinput::configuration* config() = 0;
		virtual void any_user_input(bool v) = 0;
		virtual bool any_user_input() = 0;
		virtual void capture(uinput::receiver* p, const u32 priority) = 0;
		virtual void release(uinput::receiver* p) = 0;
		virtual bool captured(uinput::receiver* p) = 0;
		virtual bool get_async_key_state(u32 key) = 0;
		virtual u32 get_shift_state() = 0;
		virtual bool update(bool* any_input) = 0;
		virtual void on_app_activate() = 0;
		virtual void on_app_deactivate() = 0;
		virtual void set_action_names(const u_token* actions) = 0;
		virtual const u_token* get_action_names() = 0;
		virtual const u_token* get_key_names() = 0;
		virtual void restore_active_state(const u32 size, int state, const int* bindings) = 0;
		virtual u32 action_to_id(const char* action) = 0;
		virtual u32 key_to_id(const char*) = 0;
		virtual const char* id_to_action(const int) = 0;
		virtual const char* id_to_key(const int) = 0;
		virtual const char* get_input_locale() = 0;
		virtual void get_key_name(const int, bool, wchar_t*) = 0;
		virtual const int* get_bindings(u32*) = 0;
		virtual u32 get_binding(int, const int) = 0;
		virtual void bind_action(int, int) = 0;
		virtual void unbind_action(int, bool) = 0;
		virtual void unbind_all() = 0;
		virtual u32 find_action_bind(int, bool) = 0;
		virtual void release_all() = 0;
		virtual void set_exclusive_mode(bool) = 0;
		virtual void set_vibration_camera(float, float) = 0;
		virtual void set_vibration_game(float, float) = 0;
		virtual void set_option_vibration(bool) = 0;
		virtual void set_vibration_koef(float) = 0;
		virtual float get_vibration_koef() = 0;
		virtual void get_vibration_final(float*, float*) = 0;
		virtual void activate_vibration() = 0;
		virtual void deactivate_vibration() = 0;
		virtual void mute(u32 frames) = 0;
		virtual void pause(bool on) = 0;
		virtual bool swap_left_right_thumbs() = 0;
		virtual void swap_left_right_thumbs(bool val) = 0;
		virtual bool swap_trigger_shoulder() = 0;
		virtual void swap_trigger_shoulder(bool val) = 0;
		virtual bool swap_circle_cross() = 0;
		virtual u8* gamepad_buttons(u32* size) = 0;
		virtual void allow_option_vibration(bool val) = 0;
		virtual bool allow_option_vibration() = 0;
		virtual void resend_key_press() = 0;
		virtual bool from_gamepad(const int key) = 0;
		virtual int e_vk_remap(int key) = 0;
		virtual bool gamepad_connected() = 0;
		virtual bool gamepad_mode() = 0;
	};
	struct receiver
	{
		virtual void r_on_key_press(int action, int key, int state, bool resending) {}
		virtual void r_on_key_release(int action, int key, int state, bool resending) {}
		virtual void r_on_key_hold(int action, int key, int state) {}
		virtual void r_on_mouse_move(float x, float y, int z) {}
		virtual void r_on_pad(float lx, float ly, float rx) {}
		virtual int r_filter_keys(int action, int key) { return 0; }
		virtual void r_on_capture() {}
		virtual void r_on_release() {}
	};
	cinput_manager_core* create(configuration* config);
	void destroy();
}

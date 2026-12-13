#pragma once

class archive_def
{
public:
	enum access_mode : u32
	{
		read = 0,
		write = 1,
		invalid = 255,
	};

	enum emode : u8
	{
		emode_debug = 1,
		emode_editor = 2,
		emode_stable = 4,
		emode_plain = 8,
		emode_no_sections = 16,
		emode_multi_chunk = 32,
		emode_maxbyte = 255,
	};

	enum array_item_type : u32
	{
		ait_custom = 0,
		ait_file,
		ait_groups,
		ait_entity,
		ait_cover,
		ait_vs,
		ait_sound,
		ait_sound_effect_reverb,
		ait_sound_effect_echo,
		ait_music_scheme,
		ait_music_theme,
		ait_texture,
		ait_shader,
		ait_color_anim,
		ait_particles_system,
		ait_particles_effect,
		ait_particles_modifier,
		ait_camera_track,
		ait_model,
		ait_skeleton,
		ait_bone,
		ait_anim,
		ait_bone_part,
		ait_attp,
		ait_tpreset,
		ait_material_game,
		ait_material_melee,
		ait_material_step,
		ait_material_pair,
		ait_fx_group,
		ait_fx_anim,
		ait_sound_scheme,
		ait_sound_scheme_item,
		ait_environment,
		ait_use_icon,
		ait_flares,
		ait_string,
		ait_loc_string,
		ait_cc,
		ait_mp_classes,
		ait_ammo_types,
		ait_font,
		ait_total,
		ait_invalid = u32(-1),
	};

    inline u32 save_chunk_no(u32 save_chunk_mask)
    {
        u32 mask = save_chunk_mask;
        if (!mask)
            return 0;

        u32 res = 0;
        if (!(s16)mask)
        {
            res = 16;
            mask >>= 16;
        }
        if (!(s8)mask)
        {
            res += 8;
            mask >>= 8;
        }
        if ((mask & 0xF) == 0)
        {
            res += 4;
            mask >>= 4;
        }
        if ((mask & 3) == 0)
        {
            res += 2;
            mask >>= 2;
        }
        if ((mask & 1) == 0)
            ++res;

        // wtf is ARCHIVE_CHUNKS?
        //R_ASSERT(res <= ARCHIVE_CHUNKS);
        return res;
    }

    inline u32 save_chunk_no_from_flag(u64 fl)
    {
        return save_chunk_no(fl >> 32 & 0xFFFFFFFF);
    }
};
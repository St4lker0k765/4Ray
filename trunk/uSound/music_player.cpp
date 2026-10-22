#include "stdafx.h"
#include "music_player.h"

void music_track::attach_source()
{
    sound_manager* v2; // rbx
    sound_reader* object; // rbx
    sound_reader* v5; // rbx
    sound_reader* v6; // rcx
    int force_unstreameda; // [rsp+20h] [rbp-18h]
    const char* v11; // [rsp+28h] [rbp-10h]
    int v12; // [rsp+30h] [rbp-8h]
    music_track* thisa; // [rsp+40h] [rbp+8h] BYREF

    R_ASSERT(!wave);
    v2 = sound_manager_impl();
    str_shared v3 = source->file_name();
    wave = sound_cache_L2::access(
        &v2->cache_L2,
        (gtl::intrusive_ptr<sound_reader, intrusive_base_sound_reader, gtl::intrusive_default_functionality, gtl::thread_safe_inc_dec<intrusive_base_sound_reader> > *) & thisa,
        v3,
        nullptr,
        1)->_object;
    if (object)
    {
        if (object->_ref_count < 0)
            debug::fail(
                (debug*)"0 <= *(s32 *)&(o->base_type::_ref_count)",
                "d:\\trunk\\src\\ucore\\gtl/intrusive_ptr.h",
                "gtl::thread_safe_inc_dec<class intrusive_base_sound_reader>::inc_unsafe",
                (const char*)0x10D,
                force_unstreameda);
        _InterlockedIncrement(&object->_ref_count);
    }
    wave._object = object;
    R_ASSERT3(wave && wave->length(), "Can't open wave file", source->file_name().c_str());
}
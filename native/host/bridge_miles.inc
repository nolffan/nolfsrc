// bridge_miles.inc -- the 64-bit builds: Miles' calls for the game's code
// (bridge.h). The end of nolfplat_miles.cpp, which has their types.
#include "bridge.h"

static const Import s_BridgeMiles[] = {
    IMPORT(AIL_3D_orientation), IMPORT(AIL_3D_position), IMPORT(AIL_3D_provider_attribute), IMPORT(AIL_3D_room_type),
    IMPORT(AIL_3D_sample_obstruction), IMPORT(AIL_3D_sample_status), IMPORT(AIL_3D_user_data),
    IMPORT(AIL_3D_velocity), IMPORT(AIL_allocate_3D_sample_handle), IMPORT(AIL_allocate_sample_handle),
    IMPORT(AIL_close_3D_listener), IMPORT(AIL_close_3D_provider), IMPORT(AIL_close_stream),
    IMPORT(AIL_decompress_ADPCM), IMPORT(AIL_decompress_ASI), IMPORT(AIL_digital_handle_reacquire),
    IMPORT(AIL_digital_handle_release), IMPORT(AIL_digital_master_volume), IMPORT(AIL_end_3D_sample),
    IMPORT(AIL_enumerate_3D_providers), IMPORT(AIL_enumerate_filter_sample_attributes), IMPORT(AIL_enumerate_filters),
    IMPORT(AIL_filter_sample_attribute), IMPORT(AIL_get_preference), IMPORT(AIL_init_sample), IMPORT(AIL_lock),
    IMPORT(AIL_mem_alloc_lock), IMPORT(AIL_mem_free_lock), IMPORT(AIL_ms_count), IMPORT(AIL_open_3D_listener),
    IMPORT(AIL_open_3D_provider), IMPORT(AIL_open_stream), IMPORT(AIL_pause_stream),
    IMPORT(AIL_release_3D_sample_handle), IMPORT(AIL_release_sample_handle), IMPORT(AIL_resume_3D_sample),
    IMPORT(AIL_resume_sample), IMPORT(AIL_sample_pan), IMPORT(AIL_sample_user_data), IMPORT(AIL_sample_volume),
    IMPORT(AIL_set_3D_orientation), IMPORT(AIL_set_3D_position), IMPORT(AIL_set_3D_room_type),
    IMPORT(AIL_set_3D_sample_distances), IMPORT(AIL_set_3D_sample_effects_level), IMPORT(AIL_set_3D_sample_info),
    IMPORT(AIL_set_3D_sample_loop_block), IMPORT(AIL_set_3D_sample_loop_count), IMPORT(AIL_set_3D_sample_obstruction),
    IMPORT(AIL_set_3D_sample_occlusion), IMPORT(AIL_set_3D_sample_offset), IMPORT(AIL_set_3D_sample_playback_rate),
    IMPORT(AIL_set_3D_sample_preference), IMPORT(AIL_set_3D_sample_volume), IMPORT(AIL_set_3D_user_data),
    IMPORT(AIL_set_3D_velocity_vector), IMPORT(AIL_set_digital_master_volume),
    IMPORT(AIL_set_filter_sample_preference), IMPORT(AIL_set_preference), IMPORT(AIL_set_sample_address),
    IMPORT(AIL_set_sample_file), IMPORT(AIL_set_sample_loop_block), IMPORT(AIL_set_sample_loop_count),
    IMPORT(AIL_set_sample_ms_position), IMPORT(AIL_set_sample_pan), IMPORT(AIL_set_sample_playback_rate),
    IMPORT(AIL_set_sample_processor), IMPORT(AIL_set_sample_reverb), IMPORT(AIL_set_sample_type),
    IMPORT(AIL_set_sample_user_data), IMPORT(AIL_set_sample_volume), IMPORT(AIL_set_stream_loop_count),
    IMPORT(AIL_set_stream_ms_position), IMPORT(AIL_set_stream_pan), IMPORT(AIL_set_stream_playback_rate),
    IMPORT(AIL_set_stream_user_data), IMPORT(AIL_set_stream_volume), IMPORT(AIL_shutdown),
    IMPORT(AIL_start_3D_sample), IMPORT(AIL_start_stream), IMPORT(AIL_startup), IMPORT(AIL_stop_3D_sample),
    IMPORT(AIL_stop_sample), IMPORT(AIL_stream_pan), IMPORT(AIL_stream_volume), IMPORT(AIL_unlock),
    IMPORT(AIL_waveOutClose), IMPORT(AIL_waveOutOpen),
    { NULL, NULL }
};
void bridge_Miles() { image_AddImports(s_BridgeMiles); }

// nolfplat_miles.cpp -- the Miles Sound System calls the engine makes
// (mss32.dll), silent: each does nothing and returns zero, which the
// engine takes as "no sound device" (AIL_startup and the driver opens
// fail), so the game runs without sound until OpenMiles is built natively
// in place of these (docs/ANDROID.md, M1).
//
// Generated from the engine's own declarations of them (each source file
// declares the ones it calls, extern "C"): the return types are those, a
// float one included, and the arguments are ignored (one calling
// convention natively, so the caller cleans up).

#include <stdlib.h>

extern "C" void AIL_3D_orientation(...) { }
extern "C" void AIL_3D_position(...) { }
extern "C" void AIL_3D_provider_attribute(...) { }
extern "C" int AIL_3D_room_type(...) { return 0; }
extern "C" float AIL_3D_sample_obstruction(...) { return 0.0f; }
extern "C" unsigned int AIL_3D_sample_status(...) { return 0; }
extern "C" unsigned int AIL_3D_user_data(...) { return 0; }
extern "C" void AIL_3D_velocity(...) { }
extern "C" void* AIL_allocate_3D_sample_handle(...) { return 0; }
extern "C" void* AIL_allocate_sample_handle(...) { return 0; }
extern "C" void AIL_close_3D_listener(...) { }
extern "C" void AIL_close_3D_provider(...) { }
extern "C" void AIL_close_stream(...) { }
extern "C" int AIL_decompress_ADPCM(...) { return 0; }
extern "C" int AIL_decompress_ASI(...) { return 0; }
extern "C" int AIL_digital_handle_reacquire(...) { return 0; }
extern "C" int AIL_digital_handle_release(...) { return 0; }
extern "C" int AIL_digital_master_volume(...) { return 0; }
extern "C" void AIL_end_3D_sample(...) { }
extern "C" int AIL_enumerate_3D_providers(...) { return 0; }
extern "C" int AIL_enumerate_filter_sample_attributes(...) { return 0; }
extern "C" int AIL_enumerate_filters(...) { return 0; }
extern "C" int AIL_filter_sample_attribute(...) { return 0; }
extern "C" int AIL_get_preference(...) { return 0; }
extern "C" void AIL_init_sample(...) { }
extern "C" void AIL_lock(...) { }
// Miles's heap is a real one: the engine reads its sound files into it
// whether or not there is a device to play them.
extern "C" void* AIL_mem_alloc_lock(unsigned int nSize) { return malloc(nSize ? nSize : 1); }
extern "C" void AIL_mem_free_lock(void* p) { free(p); }
extern "C" unsigned int AIL_ms_count(...) { return 0; }
extern "C" void* AIL_open_3D_listener(...) { return 0; }
extern "C" int AIL_open_3D_provider(...) { return 0; }
extern "C" void* AIL_open_stream(...) { return 0; }
extern "C" void AIL_pause_stream(...) { }
extern "C" void AIL_release_3D_sample_handle(...) { }
extern "C" void AIL_release_sample_handle(...) { }
extern "C" void AIL_resume_3D_sample(...) { }
extern "C" void AIL_resume_sample(...) { }
extern "C" int AIL_sample_pan(...) { return 0; }
extern "C" unsigned int AIL_sample_user_data(...) { return 0; }
extern "C" int AIL_sample_volume(...) { return 0; }
extern "C" void AIL_set_3D_orientation(...) { }
extern "C" void AIL_set_3D_position(...) { }
extern "C" void AIL_set_3D_room_type(...) { }
extern "C" void AIL_set_3D_sample_distances(...) { }
extern "C" void AIL_set_3D_sample_effects_level(...) { }
extern "C" int AIL_set_3D_sample_info(...) { return 0; }
extern "C" void AIL_set_3D_sample_loop_block(...) { }
extern "C" void AIL_set_3D_sample_loop_count(...) { }
extern "C" void AIL_set_3D_sample_obstruction(...) { }
extern "C" void AIL_set_3D_sample_occlusion(...) { }
extern "C" void AIL_set_3D_sample_offset(...) { }
extern "C" void AIL_set_3D_sample_playback_rate(...) { }
extern "C" void AIL_set_3D_sample_preference(...) { }
extern "C" void AIL_set_3D_sample_volume(...) { }
extern "C" void AIL_set_3D_user_data(...) { }
extern "C" void AIL_set_3D_velocity_vector(...) { }
extern "C" void AIL_set_digital_master_volume(...) { }
extern "C" void AIL_set_filter_sample_preference(...) { }
extern "C" unsigned int AIL_set_preference(...) { return 0; }
extern "C" void AIL_set_sample_address(...) { }
extern "C" int AIL_set_sample_file(...) { return 0; }
extern "C" void AIL_set_sample_loop_block(...) { }
extern "C" void AIL_set_sample_loop_count(...) { }
extern "C" void AIL_set_sample_ms_position(...) { }
extern "C" void AIL_set_sample_pan(...) { }
extern "C" void AIL_set_sample_playback_rate(...) { }
extern "C" void* AIL_set_sample_processor(...) { return 0; }
extern "C" void AIL_set_sample_reverb(...) { }
extern "C" void AIL_set_sample_type(...) { }
extern "C" void AIL_set_sample_user_data(...) { }
extern "C" void AIL_set_sample_volume(...) { }
extern "C" void AIL_set_stream_loop_count(...) { }
extern "C" void AIL_set_stream_ms_position(...) { }
extern "C" void AIL_set_stream_pan(...) { }
extern "C" void AIL_set_stream_playback_rate(...) { }
extern "C" void AIL_set_stream_user_data(...) { }
extern "C" void AIL_set_stream_volume(...) { }
extern "C" void AIL_shutdown(...) { }
extern "C" void AIL_start_3D_sample(...) { }
extern "C" void AIL_start_stream(...) { }
extern "C" int AIL_startup(...) { return 0; }
extern "C" void AIL_stop_3D_sample(...) { }
extern "C" void AIL_stop_sample(...) { }
extern "C" int AIL_stream_pan(...) { return 0; }
extern "C" int AIL_stream_volume(...) { return 0; }
extern "C" void AIL_unlock(...) { }
extern "C" void AIL_waveOutClose(...) { }
extern "C" int AIL_waveOutOpen(...) { return 0; }

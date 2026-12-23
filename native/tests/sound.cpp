// sound.cpp -- the mixer on its own (native/plat/nolfplat_miles.cpp):
//   SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=out.raw sound [file.wav:offset...]
// plays a tone through each path, half a second apart, for tests/sound.py.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vector>
extern "C" {
int AIL_waveOutOpen(void**, void*, int, void*); void AIL_shutdown(); void* AIL_mem_alloc_lock(unsigned); void AIL_mem_free_lock(void*);
void* AIL_allocate_sample_handle(void*); void AIL_init_sample(void*); void AIL_set_sample_type(void*, int, unsigned);
void AIL_set_sample_address(void*, const void*, uint32_t); void AIL_set_sample_volume(void*, int); void AIL_set_sample_pan(void*, int);
void AIL_set_sample_playback_rate(void*, int); void AIL_set_sample_loop_count(void*, int); void AIL_set_sample_loop_block(void*, int, int);
void AIL_resume_sample(void*); void AIL_stop_sample(void*); int AIL_enumerate_filters(uint32_t*, void**, const char**);
void* AIL_set_sample_processor(void*, int, void*); void AIL_set_filter_sample_preference(void*, const char*, const float*);
void* AIL_open_stream(void*, const char*, int); void AIL_start_stream(void*); void AIL_close_stream(void*); void AIL_set_stream_volume(void*, int);
struct INFO { int f; const void* p; uint32_t n, rate; int bits, ch; uint32_t samples, block; const void* q; };
void* AIL_allocate_3D_sample_handle(void*); int AIL_set_3D_sample_info(void*, const INFO*); void AIL_set_3D_position(void*, float, float, float);
void AIL_set_3D_orientation(void*, float, float, float, float, float, float); void* AIL_open_3D_listener(void*);
void AIL_start_3D_sample(void*); unsigned AIL_3D_sample_status(void*); void AIL_set_3D_sample_distances(void*, float, float);
void* CreateFileA(const char*, unsigned, unsigned, void*, unsigned, unsigned, void*); unsigned SetFilePointer(void*, int, int*, unsigned);
int CloseHandle(void*);
}
static const int RATE = 22050;
static std::vector<int16_t> Tone(float hz, float s) { std::vector<int16_t> v((size_t)(RATE * s)); for (size_t i = 0; i < v.size(); i++) v[i] = (int16_t)(16000 * sinf(6.2831853f * hz * i / RATE)); return v; }
static void* h;
static std::vector<int16_t> t;
static void Begin(int vol = 127) { AIL_init_sample(h); AIL_set_sample_type(h, 1, 0); AIL_set_sample_address(h, &t[0], t.size() * 2); AIL_set_sample_playback_rate(h, RATE); AIL_set_sample_volume(h, vol); }
static void Filter(const char* n) { uint32_t i = 0; void* f; const char* s; while (AIL_enumerate_filters(&i, &f, &s)) if (!strcmp(s, n)) AIL_set_sample_processor(h, 1, f); }
static void Wait(int ms) { usleep(ms * 1000); }
#define STEP(s) fprintf(stderr, "%s\n", s)
int main(int argc, char** argv)
{
    void* d;
    if (AIL_waveOutOpen(&d, 0, -1, 0)) return 1;
    h = AIL_allocate_sample_handle(d);
    t = Tone(441, 0.5f);
    Begin(); AIL_resume_sample(h); Wait(1000);
    Begin(64); AIL_set_sample_pan(h, 0); AIL_resume_sample(h); Wait(1000);
    Begin(); AIL_set_sample_pan(h, 127); AIL_resume_sample(h); Wait(1000);
    Begin(); AIL_set_sample_loop_block(h, 0, 4410); AIL_set_sample_loop_count(h, 0); AIL_resume_sample(h); Wait(1000); AIL_stop_sample(h); Wait(500);
    Begin(); Filter("LowPass Filter"); { float f = 100; AIL_set_filter_sample_preference(h, "LowPass Cutoff", &f); } AIL_resume_sample(h); Wait(1000);
    // the engine's way of ending a filtered sound: loop its last sample, then silence it and let go
    Begin(); Filter("Stereo Delay Filter"); { float f = 100; AIL_set_filter_sample_preference(h, "Stereo Delay TimeL", &f); }
    AIL_set_sample_loop_block(h, t.size() * 2 - 2, t.size() * 2 - 1); AIL_set_sample_loop_count(h, t.size() * 2);
    AIL_resume_sample(h); Wait(500); AIL_set_sample_volume(h, 0); Wait(1000);
    // memory freed under a sound
    { void* p = AIL_mem_alloc_lock(t.size() * 2); memcpy(p, &t[0], t.size() * 2); Begin(); AIL_set_sample_address(h, p, t.size() * 2); AIL_resume_sample(h); Wait(200); AIL_mem_free_lock(p); Wait(800); }
    // 3D: right, then behind on the left and far
    void* s = AIL_allocate_3D_sample_handle(0); INFO i = { 1, &t[0], (uint32_t)t.size() * 2, (uint32_t)RATE, 16, 1, (uint32_t)t.size(), 2, 0 };
    AIL_set_3D_orientation(AIL_open_3D_listener(0), 0, 0, 1, 0, 1, 0); AIL_set_3D_sample_info(s, &i); AIL_set_3D_sample_distances(s, 1000, 100);
    AIL_set_3D_position(s, 50, 0, 0); AIL_start_3D_sample(s); Wait(1000); fprintf(stderr, "3D status %u (2 = done)\n", AIL_3D_sample_status(s));
    AIL_set_3D_position(s, -200, 0, -200); AIL_start_3D_sample(s); Wait(1000);
    for (int a = 1; a < argc; a++)
    {
        void* f = CreateFileA(argv[a], 0x80000000u, 1, 0, 3, 0x80, 0); SetFilePointer(f, 100, 0, 0);
        char n[32]; sprintf(n, "\\\\%d", (int)(intptr_t)f); void* st = AIL_open_stream(d, n, 0);
        fprintf(stderr, "stream %s: %s\n", argv[a], st ? "open" : "FAILED");
        AIL_set_stream_volume(st, 127); AIL_start_stream(st); Wait(2000); AIL_close_stream(st); CloseHandle(f);
    }
    AIL_shutdown();
    return 0;
}

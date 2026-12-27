// The part every Miles 6.0i filter has in common: the provider's life cycle and
// its registration. Each filter is one source file: it defines FILTER_NAME,
// includes this, has its own SAMPLESTATE and FLTSMP_ functions, defines
// FILTER_ATTRIBUTES, and includes fltmain.h last. A filter of the whole mix
// defines FILTER_OWN_DRIVER before the include, and has its own DRIVERSTATE
// and driver functions instead (capture.cpp). A filter that fetches the source
// audio itself defines FILTER_OWN_FETCH (laginter.cpp).

#include <windows.h>
#include <math.h>
#include <string.h>

typedef int            S32;
typedef unsigned int   U32;
typedef unsigned char  U8;
typedef short          S16;
typedef unsigned short U16;
typedef float          F32;
typedef double         F64;

typedef struct DIGDRIVER_* HDIGDRIVER;
typedef struct SAMPLE_*    HSAMPLE;
typedef U32                HPROVIDER;

extern "C"
{
S32       __stdcall AIL_MMX_available(void);
S32       __stdcall AIL_sample_playback_rate(HSAMPLE S);
void*     __stdcall AIL_mem_alloc_lock(U32 size);
void      __stdcall AIL_mem_free_lock(void* ptr);
void      __stdcall AIL_digital_configuration(HDIGDRIVER dig, S32* rate, S32* format, char* string);
HPROVIDER __stdcall RIB_provider_library_handle(void);
}

enum { RIB_FUNCTION = 0, RIB_ATTRIBUTE = 1, RIB_PREFERENCE = 2 };
enum { RIB_NONE = 0, RIB_HEX = 3, RIB_PERCENT = 4, RIB_STRING = 7 };

struct RIB_INTERFACE_ENTRY
{
	S32         type;
	const char* entry_name;
	U32         token;
	S32         subtype;
};

extern "C" S32 __stdcall RIB_register_interface(HPROVIDER provider, const char* name, S32 count, const RIB_INTERFACE_ENTRY* entries);
extern "C" S32 __stdcall RIB_unregister_interface(HPROVIDER provider, const char* name, S32 count, const RIB_INTERFACE_ENTRY* entries);

// An attribute the caller can read, and the preference that sets it
#define ATTRIBUTE(name, token, subtype) \
	{ RIB_ATTRIBUTE,  name, token, subtype }, \
	{ RIB_PREFERENCE, name, token, subtype },

#define FN(f) { RIB_FUNCTION, #f, (U32)&f, RIB_NONE }

const S32 PROVIDER_NAME    = -100;
const S32 PROVIDER_VERSION = -101;

typedef void (__stdcall* MERGE)(void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, U32 operation, S32 mmx);

// What the mixer gives a filter to fetch the source audio with
struct MIXER
{
	S32   reserved;
	MERGE merge;
};

#ifndef FILTER_OWN_DRIVER
struct DRIVERSTATE
{
	HDIGDRIVER dig;
	S32*       build_buffer;
	S32        build_size;
#ifndef FILTER_OWN_FETCH
	F32        sample_rate;
#endif
};
#endif

#define OP_STEREO 1

// What the filters with one delay line for the two channels put into it, at
// frame i of a stereo mix. The retail ones read only the left channel, thus a
// sound that is fully on the right is silent. The modern build puts in the
// two channels, and keeps the dry sound of each one on its own side.
#ifdef NOLFSRC_MODERN
#define STEREO_INPUT(i) (((F32)temp[i] + (F32)temp[(i) + 1]) * 0.5F)
#else
#define STEREO_INPUT(i) ((F32)temp[i])
#endif

static char      error_text[256];
static HPROVIDER self;
#if !defined(FILTER_OWN_DRIVER) && !defined(FILTER_OWN_FETCH)
static S32*      temp;
#endif
static S32       active;

#ifndef FILTER_OWN_DRIVER
U32 __stdcall F32_bits(F32 value)
{
	static F32 v;
	v = value;
	return *(U32*)&v;
}
#endif

U32 __stdcall PROVIDER_query_attribute(S32 attribute)
{
	switch (attribute)
	{
	case PROVIDER_NAME:
		return (U32)FILTER_NAME;
	case PROVIDER_VERSION:
		return 0x100;
	}
	return 0;
}

#ifndef FILTER_OWN_DRIVER
U32 __stdcall FLT_set_provider_preference(S32 preference, void const* value)
{
	return (U32)-1;
}
#endif

char* __stdcall FLT_error(void)
{
	return strlen(error_text) ? error_text : NULL;
}

S32 __stdcall FLT_startup(void)
{
	if (active++)
	{
		strcpy(error_text, "Already started");
		return 2;
	}
	error_text[0] = 0;
	return 0;
}

S32 __stdcall FLT_shutdown(void)
{
	if (!active)
	{
		strcpy(error_text, "Not initialized");
		return 8;
	}
	--active;
	return 0;
}

#ifndef FILTER_OWN_DRIVER
DRIVERSTATE* __stdcall FLT_open_driver(HDIGDRIVER dig, S32* build_buffer, S32 build_size)
{
#ifndef FILTER_OWN_FETCH
	if (!temp)
	{
		temp = (S32*)AIL_mem_alloc_lock(512000);
		if (!temp)
			return NULL;
	}
#endif

	DRIVERSTATE* DRV = (DRIVERSTATE*)AIL_mem_alloc_lock(sizeof(DRIVERSTATE));
	if (!DRV)
	{
		strcpy(error_text, "Out of memory");
		return NULL;
	}
	memset(DRV, 0, sizeof(*DRV));

	DRV->dig = dig;
	DRV->build_buffer = build_buffer;
	DRV->build_size = build_size;
#ifndef FILTER_OWN_FETCH
	S32 rate;
	AIL_digital_configuration(dig, &rate, NULL, NULL);
	DRV->sample_rate = (F32)rate;
#endif
	return DRV;
}

S32 __stdcall FLT_close_driver(DRIVERSTATE* DRV)
{
	AIL_mem_free_lock(DRV);
	return 0;
}

void __stdcall FLT_premix_process(DRIVERSTATE* DRV)
{
}

void __stdcall FLT_postmix_process(DRIVERSTATE* DRV)
{
}
#endif

// Ringmod.flt: multiplies the sound by a sine wave

#define FILTER_NAME "Ring Modulator Filter"
#include "flt.h"

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          frequency;
	F32          mode;       // 0: both channels in phase, else a quarter turn apart
	F32          mix;
	F32          sample_rate;
	F32          phase;      // in samples
};

enum { RINGMOD_FREQUENCY, RINGMOD_MODE, RINGMOD_MIX };

#define TWO_PI 6.28318530717958647692F

void __fastcall calculate(SAMPLESTATE* SS, HSAMPLE S)
{
}

SAMPLESTATE* __stdcall FLTSMP_open_sample(DRIVERSTATE* DRV, HSAMPLE S)
{
	SAMPLESTATE* SS = (SAMPLESTATE*)AIL_mem_alloc_lock(sizeof(SAMPLESTATE));
	if (!SS)
	{
		strcpy(error_text, "Out of memory");
		return NULL;
	}
	memset(SS, 0, sizeof(*SS));

	SS->DRV = DRV;
	SS->S = S;
	SS->sample_rate = DRV->sample_rate;
	SS->frequency = 2.0F;
	SS->mode = 1.0F;
	SS->mix = 0.5F;
	SS->phase = 0.0F;
	calculate(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;
	F32 step = SS->frequency * TWO_PI / SS->sample_rate;
	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 dry = 1.0F - SS->mix;
	F32 wet = SS->mix;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			F32 x = (F32)temp[i];
			F32 wave = (F32)sin(step * SS->phase) * x;
			out[i] += (S32)(wave * wet + x * dry);

			x = (F32)temp[i + 1];
			if (SS->mode == 0.0)
				wave = (F32)sin(step * SS->phase++) * x;
			else
				wave = (F32)cos(step * SS->phase++) * x;
			out[i + 1] += (S32)(wave * wet + x * dry);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			F32 x = (F32)temp[i];
			F32 wave = (F32)sin(step * SS->phase) * x;
			out[i] += (S32)(wave * wet + x * dry);
#ifdef NOLFSRC_MODERN
			SS->phase += 1.0F;
#endif
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case RINGMOD_FREQUENCY:
		return F32_bits(SS->frequency);
	case RINGMOD_MODE:
		return F32_bits(SS->mode);
	case RINGMOD_MIX:
		return F32_bits(SS->mix);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case RINGMOD_FREQUENCY:
		{
			previous = F32_bits(SS->frequency);
			SS->frequency = *(F32*)value;
			F32 limit = SS->DRV->sample_rate * 0.5F;
			if (SS->frequency > limit)
				SS->frequency = limit;
			else if (SS->frequency < 1.0F)
				SS->frequency = 1.0F;
		}
		break;
	case RINGMOD_MODE:
		previous = F32_bits(SS->mode);
		SS->mode = *(F32*)value;
		if (SS->mode > 1.0F)
			SS->mode = 1.0F;
		else if (SS->mode < 0.0F)
			SS->mode = 0.0F;
		break;
	case RINGMOD_MIX:
		previous = F32_bits(SS->mix);
		SS->mix = *(F32*)value;
		if (SS->mix > 1.0F)
			SS->mix = 1.0F;
		else if (SS->mix < 0.0F)
			SS->mix = 0.0F;
		break;
	}

	calculate(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Ring Mod Freq", RINGMOD_FREQUENCY, RIB_PERCENT) \
	ATTRIBUTE("Ring Mod Mode", RINGMOD_MODE, RIB_PERCENT) \
	ATTRIBUTE("Ring Mod Mix", RINGMOD_MIX, RIB_PERCENT)

#include "fltmain.h"

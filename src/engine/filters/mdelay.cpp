// Mdelay.flt: an echo, the same in both channels

#define FILTER_NAME "Mono Delay Filter"
#include "flt.h"

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          time;         // milliseconds
	F32          feedback;
	F32          mix;
	F32          sample_rate;
	F32*         line;
	S32          line_size;    // bytes
	U32          position;
	U32          unused;
};

enum { MDELAY_TIME, MDELAY_FEEDBACK, MDELAY_MIX };

#define MAX_DELAY 2000.0F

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
	SS->time = 200.0F;
	SS->feedback = 0.5F;
	SS->mix = 0.5F;
	SS->sample_rate = DRV->sample_rate;
	SS->line_size = (S32)(0.001F * (SS->sample_rate * MAX_DELAY)) * sizeof(F32);
	SS->line = (F32*)AIL_mem_alloc_lock(SS->line_size);
	memset(SS->line, 0, SS->line_size);
	SS->position = 0;
	calculate(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS->line);
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;
	F32 y;
	U32 delay = (S32)(SS->sample_rate * SS->time * 0.001F);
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
			F32 x = STEREO_INPUT(i);
			F32* line = &SS->line[SS->position];
			y = *line * wet + x * dry;
			F32 echo = *line;
			*line = echo * SS->feedback + x;
			SS->position++;
			if (SS->position >= delay)
				SS->position = 0;
#ifdef NOLFSRC_MODERN
			out[i] += (S32)(echo * wet + (F32)temp[i] * dry);
			out[i + 1] += (S32)(echo * wet + (F32)temp[i + 1] * dry);
#else
			S32 sample = (S32)y;
			out[i] += sample;
			out[i + 1] += sample;
#endif
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			F32 x = (F32)temp[i];
			F32* line = &SS->line[SS->position];
			y = *line * wet + x * dry;
			F32 echo = *line;
			*line = echo * SS->feedback + x;
			SS->position++;
			if (SS->position >= delay)
				SS->position = 0;
			out[i] += (S32)y;
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case MDELAY_TIME:
		return F32_bits(SS->time);
	case MDELAY_FEEDBACK:
		return F32_bits(SS->feedback);
	case MDELAY_MIX:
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
	case MDELAY_TIME:
		previous = F32_bits(SS->time);
		SS->time = *(F32*)value;
		if (SS->time > MAX_DELAY)
			SS->time = MAX_DELAY;
		else if (SS->time < 0.01F)
			SS->time = 0.01F;
		break;
	case MDELAY_FEEDBACK:
		previous = F32_bits(SS->feedback);
		SS->feedback = *(F32*)value;
		if (SS->feedback > 1.0F)
			SS->feedback = 1.0F;
		else if (SS->feedback < 0.0F)
			SS->feedback = 0.0F;
		break;
	case MDELAY_MIX:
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
	ATTRIBUTE("Mono Delay Time", MDELAY_TIME, RIB_PERCENT) \
	ATTRIBUTE("Mono Delay Feedback", MDELAY_FEEDBACK, RIB_PERCENT) \
	ATTRIBUTE("Mono Delay Mix", MDELAY_MIX, RIB_PERCENT)

#include "fltmain.h"

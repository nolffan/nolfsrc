// Chorus.flt: a delay swept by a triangle wave, with a fixed minimum delay

#define FILTER_NAME "Chorus Filter"
#include "flt.h"

#define BUFFER_SIZE 4096

#ifdef NOLFSRC_MODERN
#define SWEEP_FRACT(position) ((position) & 0xffff)
#else
// The whole part, not the fraction: the retail filter hardly interpolates
#define SWEEP_FRACT(position) ((position) >> 16)
#endif

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          mix;
	F32          depth;        // milliseconds
	F32          rate;
	F32          feedback;
	F32          delay;        // milliseconds
	F32*         buffer;
	S32          write;
	S32          read;
	S32          read_next;
	S32          step;         // of position, 16.16
	S32          low;          // the sweep turns round at these
	S32          high;
	S32          depth_samples;
	S32          delay_samples;
	U32          position;     // 16.16
	F32          one;          // 1.0 in 16.16
};

enum { CHORUS_FEEDBACK, CHORUS_RATE, CHORUS_DEPTH, CHORUS_MIX, CHORUS_DELAY };

void __fastcall set_sweep(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;

	SS->step = (S32)(SS->rate * 65.536);
	SS->depth_samples = (S32)(SS->depth * (rate * 0.001));
	SS->delay_samples = (S32)(SS->delay * (rate * 0.001));
	SS->high = BUFFER_SIZE - 4 - SS->delay_samples;
	SS->low = SS->high - SS->depth_samples;
	if (SS->low < 0)
		SS->low = 0;
	SS->position = ((SS->low + SS->high) / 2) << 16;
	SS->write = 0;
	SS->read = 0;
	SS->read_next = 0;
	SS->one = 65536.0F;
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
	SS->feedback = 0.0F;
	SS->rate = 11.0F;
	SS->depth = 20.0F;
	SS->mix = 0.5F;
	SS->delay = 20.0F;
	SS->buffer = (F32*)AIL_mem_alloc_lock(BUFFER_SIZE * sizeof(F32));
	memset(SS->buffer, 0, BUFFER_SIZE * sizeof(F32));
	set_sweep(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS->buffer);
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;
	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 mix = SS->mix;
	F32 dry = 1.0F - SS->mix;
	U32 i;

	if (operation & OP_STEREO)
	{
		// One input goes through the filter, to both outputs
		for (i = 0; i < samples; i += 2)
		{
			F32 in = STEREO_INPUT(i);
			F32 fract = (F32)SWEEP_FRACT(SS->position);
			F32 delayed = ((SS->one - fract) * SS->buffer[SS->read_next] + fract * SS->buffer[SS->read]) / SS->one;
			SS->buffer[SS->write] = delayed * SS->feedback + in;
			F32 v = delayed * mix + in * dry;

			SS->write = (SS->write + 1) & (BUFFER_SIZE - 1);
			SS->position += SS->step;
			SS->read = ((SS->position >> 16) + SS->write) & (BUFFER_SIZE - 1);
			SS->read_next = (SS->read - 1) & (BUFFER_SIZE - 1);
			if ((S32)SS->position >> 16 >= SS->high || (S32)SS->position >> 16 <= SS->low)
				SS->step = -SS->step;

#ifdef NOLFSRC_MODERN
			out[i] += (S32)(delayed * mix + (F32)temp[i] * dry);
			out[i + 1] += (S32)(delayed * mix + (F32)temp[i + 1] * dry);
#else
			S32 result = (S32)v;
			out[i] += result;
			out[i + 1] += result;
#endif
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			F32 in = (F32)temp[i];
			F32 fract = (F32)SWEEP_FRACT(SS->position);
			F32 delayed = ((SS->one - fract) * SS->buffer[SS->read_next] + fract * SS->buffer[SS->read]) / SS->one;
			SS->buffer[SS->write] = delayed * SS->feedback + in;
			F32 v = delayed * mix + in * dry;

			SS->write = (SS->write + 1) & (BUFFER_SIZE - 1);
			SS->position += SS->step;
			SS->read = ((SS->position >> 16) + SS->write) & (BUFFER_SIZE - 1);
			SS->read_next = (SS->read - 1) & (BUFFER_SIZE - 1);
			if ((S32)SS->position >> 16 >= SS->high || (S32)SS->position >> 16 <= SS->low)
				SS->step = -SS->step;

			out[i] += (S32)v;
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case CHORUS_MIX:
		return F32_bits(SS->mix);
	case CHORUS_DEPTH:
		return F32_bits(SS->depth);
	case CHORUS_RATE:
		return F32_bits(SS->rate);
	case CHORUS_FEEDBACK:
		return F32_bits(SS->feedback);
	case CHORUS_DELAY:
		return F32_bits(SS->delay);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case CHORUS_MIX:
		previous = F32_bits(SS->mix);
		SS->mix = *(F32*)value;
		if (SS->mix > 1.0F)
			SS->mix = 1.0F;
		else if (SS->mix < 0.0F)
			SS->mix = 0.0F;
		break;
	case CHORUS_DEPTH:
		previous = F32_bits(SS->depth);
		SS->depth = *(F32*)value;
		if (SS->depth > 1000.0F)
			SS->depth = 1000.0F;
		else if (SS->depth < 1.0F)
			SS->depth = 1.0F;
		set_sweep(SS, S);
		break;
	case CHORUS_RATE:
		previous = F32_bits(SS->rate);
		SS->rate = *(F32*)value;
		if (SS->rate > 50.0F)
			SS->rate = 50.0F;
		else if (SS->rate < 0.01F)
			SS->rate = 0.01F;
		set_sweep(SS, S);
		break;
	case CHORUS_FEEDBACK:
		previous = F32_bits(SS->feedback);
		SS->feedback = *(F32*)value;
		if (SS->feedback > 0.9F)
			SS->feedback = 0.9F;
		else if (SS->feedback < -0.9F)
			SS->feedback = -0.9F;
		break;
	case CHORUS_DELAY:
		previous = F32_bits(SS->delay);
		SS->delay = *(F32*)value;
		if (SS->delay > 200.0F)
			SS->delay = 200.0F;
		else if (SS->delay < 0.0F)
			SS->delay = 0.0F;
		set_sweep(SS, S);
		break;
	}
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Chorus Mix", CHORUS_MIX, RIB_PERCENT) \
	ATTRIBUTE("Chorus Depth", CHORUS_DEPTH, RIB_PERCENT) \
	ATTRIBUTE("Chorus Rate", CHORUS_RATE, RIB_PERCENT) \
	ATTRIBUTE("Chorus Feedback", CHORUS_FEEDBACK, RIB_PERCENT) \
	ATTRIBUTE("Chorus Delay", CHORUS_DELAY, RIB_PERCENT)

#include "fltmain.h"

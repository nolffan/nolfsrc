// Reverb1.flt: a small reverb, two all-pass delays into a pair of combs

#define FILTER_NAME "Reverb1 Filter"
#include "flt.h"

#define DELAYS 4

struct DELAY
{
	F32* buffer;
	S32  head;        // where the next sample goes in
	S32  tail;        // where the next sample comes out
	S32  length;
	F32  output;
	F32  reserved;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	S32          reserved;
	F32          reverb_time;     // milliseconds
	S32          buffer_size;     // bytes
	DELAY        delay[DELAYS];
	F32          sample_rate;
	F32          mix;
};

enum { REVERB_TIME, REVERB_MIX };

#define MAX_REVERB_TIME 1000.0F
#define MIN_REVERB_TIME 0.01F

// The length of each delay, as a part of the reverb time
static F32 delay_ratio[DELAYS] = { 0.164631F, 0.513434F, 1.0F, 0.830484F };

#define ALLPASS_GAIN    0.7F
#define LEFT_COMB_GAIN  0.62F
#define RIGHT_COMB_GAIN -0.71F

static S32 flush_buffers = 1;

void __fastcall set_delays(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 samples = SS->DRV->sample_rate * SS->reverb_time * 0.001F;

	for (U32 i = 0; i < DELAYS; i++)
	{
		if (flush_buffers)
			memset(SS->delay[i].buffer, 0, SS->buffer_size);

		F32 length = samples * delay_ratio[i];
		SS->delay[i].length = (S32)length - 2;
#ifdef NOLFSRC_MODERN
		// Retail: a short reverb time gives a length of zero or less, which
		// the indexes never meet, and they run off the end of the buffer.
		if (SS->delay[i].length < 1)
			SS->delay[i].length = 1;
#endif
		SS->delay[i].head = 0;
		SS->delay[i].tail = (S32)(length * 0.5F);
#ifdef NOLFSRC_MODERN
		if (SS->delay[i].tail >= SS->delay[i].length)
			SS->delay[i].tail = 0;
#endif
		SS->delay[i].output = 0.0F;
	}
	flush_buffers = 0;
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
	SS->reverb_time = 200.0F;
	SS->mix = 0.2F;
	SS->sample_rate = DRV->sample_rate;
	F32 samples = SS->sample_rate * MAX_REVERB_TIME;
	SS->buffer_size = (S32)(samples * 0.001F) * sizeof(F32);

	for (S32 i = 0; i < DELAYS; i++)
	{
		SS->delay[i].buffer = (F32*)AIL_mem_alloc_lock(SS->buffer_size);
		memset(SS->delay[i].buffer, 0, SS->buffer_size);
	}
	set_delays(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	for (S32 i = 0; i < DELAYS; i++)
		AIL_mem_free_lock(SS->delay[i].buffer);
	AIL_mem_free_lock(SS);
	return 0;
}

// Puts a value in a delay, and fetches the delay's next output
#define ADVANCE(D, value)                  \
	(D).buffer[(D).head] = (value);        \
	(D).head++;                            \
	if ((D).head == (D).length)            \
		(D).head = 0;                      \
	(D).output = (D).buffer[(D).tail];     \
	(D).tail++;                            \
	if ((D).tail == (D).length)            \
		(D).tail = 0;

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;
	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 dry = 1.0F - SS->mix;
	F32 wet = SS->mix;
	F32 x, y, d, v, r, left, right;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			x = STEREO_INPUT(i);

			d = SS->delay[0].output;
			v = d * ALLPASS_GAIN + x;
			ADVANCE(SS->delay[0], v);
			y = v * -ALLPASS_GAIN;
			y += d;

			d = SS->delay[1].output;
			v = d * ALLPASS_GAIN + y;
			ADVANCE(SS->delay[1], v);
			y = v * -ALLPASS_GAIN;
			y += d;

			// One comb for each side, fed from the same signal
			r = SS->delay[3].output * RIGHT_COMB_GAIN;
			r += y;
			ADVANCE(SS->delay[2], SS->delay[2].output * LEFT_COMB_GAIN + y);
			left = SS->delay[2].output;
			left *= wet;
			ADVANCE(SS->delay[3], r);
			x *= dry;
			right = SS->delay[3].output;
			right *= wet;
#ifdef NOLFSRC_MODERN
			x = (F32)temp[i] * dry;
			right += (F32)temp[i + 1] * dry;
#else
			right += x;
#endif

			out[i] += (S32)(left + x);
			out[i + 1] += (S32)right;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			x = (F32)temp[i];

			d = SS->delay[0].output;
			v = d * ALLPASS_GAIN + x;
			ADVANCE(SS->delay[0], v);
			y = v * -ALLPASS_GAIN;
			y += d;

			d = SS->delay[1].output;
			v = d * ALLPASS_GAIN + y;
			ADVANCE(SS->delay[1], v);
			y = v * -ALLPASS_GAIN;
			y += d;

			ADVANCE(SS->delay[2], SS->delay[2].output * LEFT_COMB_GAIN + y);
			left = SS->delay[2].output;
			left *= wet;
			x *= dry;
			out[i] += (S32)(left + x);
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case REVERB_TIME:
		return F32_bits(SS->reverb_time);
	case REVERB_MIX:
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
	case REVERB_TIME:
		previous = F32_bits(SS->reverb_time);
		SS->reverb_time = *(F32*)value;
		if (SS->reverb_time > MAX_REVERB_TIME)
			SS->reverb_time = MAX_REVERB_TIME;
		else if (SS->reverb_time < MIN_REVERB_TIME)
			SS->reverb_time = MIN_REVERB_TIME;
		set_delays(SS, S);
		break;
	case REVERB_MIX:
		previous = F32_bits(SS->mix);
		SS->mix = *(F32*)value;
		if (SS->mix > 1.0F)
			SS->mix = 1.0F;
		else if (SS->mix < 0.0F)
			SS->mix = 0.0F;
		break;
	}
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Reverb Time", REVERB_TIME, RIB_PERCENT) \
	ATTRIBUTE("Reverb Mix",  REVERB_MIX,  RIB_PERCENT)

#include "fltmain.h"

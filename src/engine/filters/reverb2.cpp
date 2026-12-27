// Reverb2.flt: a reverb of four parallel combs and two all-pass filters
// (Schroeder's design), with a pre-delay

#define FILTER_NAME "Reverb2 Filter"
#include "flt.h"

#define COMBS     4
#define ALLPASSES 2
#define DELAYS    (COMBS + ALLPASSES)

struct DELAY
{
	F32* buffer;
	U32  index;
	S32  reserved;
	U32  length;
	S32  reserved2;
	F32  gain;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          reverb_time;     // milliseconds
	F32          predelay_time;   // milliseconds
	S32          max_size;
	DELAY        delay[DELAYS];
	S32          predelay_size;   // bytes
	DELAY        predelay;
	F32          sample_rate;
	F32          mix;
};

enum { REVERB_TIME, REVERB_PREDELAY, REVERB_MIX };

#define MAX_REVERB_TIME   8000.0F
#define MIN_REVERB_TIME   0.01F
#define MAX_PREDELAY_TIME 250.0F

// Seconds: the length of the combs and the all-pass filters, then the time in
// which each all-pass filter dies away
static F32 delay_time[DELAYS] = { 0.0297F, 0.0371F, 0.0411F, 0.0437F, 0.005F, 0.0017F };
static F32 allpass_time[ALLPASSES] = { 0.0968535F, 0.032924F };

static S32 flush_buffers = 1;

void __fastcall set_delays(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;
	F32 seconds = SS->reverb_time * 0.001F;

	for (U32 i = 0; i < DELAYS; i++)
	{
		F32 length = rate * delay_time[i];
		SS->delay[i].length = (S32)length;
		if (flush_buffers)
		{
			memset(SS->delay[i].buffer, 0, (S32)length * sizeof(F32));
			SS->delay[i].index = 0;
		}

		// The gain that takes the signal down by 60 dB in the wanted time
		if (i < COMBS)
			SS->delay[i].gain = (F32)pow(0.001F, delay_time[i] / seconds);
		else
			SS->delay[i].gain = (F32)pow(0.001F, delay_time[i] / allpass_time[i - COMBS]);
	}

	seconds = SS->predelay_time * 0.001F;
	SS->predelay.length = (S32)(seconds * rate);
	if (flush_buffers)
	{
		memset(SS->predelay.buffer, 0, SS->predelay_size);
		SS->predelay.index = 0;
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
	SS->reverb_time = 3000.0F;
	SS->predelay_time = 0.0F;
	SS->mix = 0.3F;

	F32 rate = DRV->sample_rate;
	SS->sample_rate = rate;
	F32 samples = rate * MAX_REVERB_TIME;
	SS->max_size = (S32)(samples * 0.001F) * sizeof(F32);

	for (U32 i = 0; i < DELAYS; i++)
	{
		S32 size = (S32)(rate * delay_time[i]) * sizeof(F32);
		SS->delay[i].buffer = (F32*)AIL_mem_alloc_lock(size);
#ifdef NOLFSRC_MODERN
		// Retail: only the first sample of a run gets empty buffers, because
		// set_delays clears flush_buffers for all. The others start with
		// whatever the memory held.
		memset(SS->delay[i].buffer, 0, size);
#endif
	}

	samples = rate * 0.25F;
	SS->predelay_size = (S32)(samples * 4.0F);
	SS->predelay.buffer = (F32*)AIL_mem_alloc_lock(SS->predelay_size);
#ifdef NOLFSRC_MODERN
	memset(SS->predelay.buffer, 0, SS->predelay_size);
#endif
	set_delays(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	for (S32 i = 0; i < DELAYS; i++)
		AIL_mem_free_lock(SS->delay[i].buffer);
	AIL_mem_free_lock(SS->predelay.buffer);
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;

	F32  gain0 = SS->delay[0].gain;
	F32  gain1 = SS->delay[1].gain;
	F32  gain2 = SS->delay[2].gain;
	F32  gain3 = SS->delay[3].gain;
	F32  gain4 = SS->delay[4].gain;
	F32  gain5 = SS->delay[5].gain;
	F32* buffer0 = SS->delay[0].buffer;
	F32* buffer1 = SS->delay[1].buffer;
	F32* buffer2 = SS->delay[2].buffer;
	F32* buffer3 = SS->delay[3].buffer;
	F32* buffer4 = SS->delay[4].buffer;
	F32* buffer5 = SS->delay[5].buffer;

	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 dry = 1.0F - SS->mix;
	F32 wet = SS->mix;
	F32 x, in, sum, d, v, y, left, right;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			x = STEREO_INPUT(i);

			in = SS->predelay.buffer[SS->predelay.index];
			SS->predelay.buffer[SS->predelay.index] = x;
			if (++SS->predelay.index >= SS->predelay.length)
				SS->predelay.index = 0;

			sum = buffer3[SS->delay[3].index];
			sum += buffer1[SS->delay[1].index] + buffer2[SS->delay[2].index];
			sum += buffer0[SS->delay[0].index];

			buffer0[SS->delay[0].index] = buffer0[SS->delay[0].index] * gain0 + in;
			buffer1[SS->delay[1].index] = buffer1[SS->delay[1].index] * gain1 + in;
			buffer2[SS->delay[2].index] = buffer2[SS->delay[2].index] * gain2 + in;
			buffer3[SS->delay[3].index] = buffer3[SS->delay[3].index] * gain3 + in;

			SS->delay[0].index++;
			SS->delay[1].index++;
			SS->delay[2].index++;
			SS->delay[3].index++;
			if (SS->delay[0].index >= SS->delay[0].length)
				SS->delay[0].index = 0;
			if (SS->delay[1].index >= SS->delay[1].length)
				SS->delay[1].index = 0;
			if (SS->delay[2].index >= SS->delay[2].length)
				SS->delay[2].index = 0;
			if (SS->delay[3].index >= SS->delay[3].length)
				SS->delay[3].index = 0;

			d = buffer4[SS->delay[4].index];
			v = d * gain4 + sum;
			buffer4[SS->delay[4].index] = v;
			SS->delay[4].index++;
			y = d - v * gain4;

			// The two sides differ in the level into the last filter
			d = buffer5[SS->delay[5].index];
			v = y * 0.25F + d * gain5;
			buffer5[SS->delay[5].index] = v;
			SS->delay[5].index++;
			left = (d - v * gain5) * wet;
#ifdef NOLFSRC_MODERN
			left += (F32)temp[i] * dry;
			in = (F32)temp[i + 1] * dry;
#else
			in = x * dry;
			left += in;
#endif
			v = y * 0.15F + d * gain5;
			right = (d - v * gain5) * wet;
			right += in;

			if (SS->delay[4].index >= SS->delay[4].length)
				SS->delay[4].index = 0;
			if (SS->delay[5].index >= SS->delay[5].length)
				SS->delay[5].index = 0;

			out[i] += (S32)left;
			out[i + 1] += (S32)right;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			x = (F32)temp[i];

			in = SS->predelay.buffer[SS->predelay.index];
			SS->predelay.buffer[SS->predelay.index] = x;
			if (++SS->predelay.index >= SS->predelay.length)
				SS->predelay.index = 0;

			sum = buffer3[SS->delay[3].index];
			sum += buffer1[SS->delay[1].index] + buffer2[SS->delay[2].index];
			sum += buffer0[SS->delay[0].index];

			buffer0[SS->delay[0].index] = buffer0[SS->delay[0].index] * gain0 + in;
			buffer1[SS->delay[1].index] = buffer1[SS->delay[1].index] * gain1 + in;
			buffer2[SS->delay[2].index] = buffer2[SS->delay[2].index] * gain2 + in;
			buffer3[SS->delay[3].index] = buffer3[SS->delay[3].index] * gain3 + in;

			SS->delay[0].index++;
			SS->delay[1].index++;
			SS->delay[2].index++;
			SS->delay[3].index++;
			if (SS->delay[0].index >= SS->delay[0].length)
				SS->delay[0].index = 0;
			if (SS->delay[1].index >= SS->delay[1].length)
				SS->delay[1].index = 0;
			if (SS->delay[2].index >= SS->delay[2].length)
				SS->delay[2].index = 0;
			if (SS->delay[3].index >= SS->delay[3].length)
				SS->delay[3].index = 0;

			d = buffer4[SS->delay[4].index];
			v = d * gain4 + sum;
			buffer4[SS->delay[4].index] = v;
			SS->delay[4].index++;
			y = d - v * gain4;

			d = buffer5[SS->delay[5].index];
			y *= 0.25F;
			v = y + d * gain5;
			buffer5[SS->delay[5].index] = v;
			SS->delay[5].index++;
			left = (d - v * gain5) * wet + x * dry;

			if (SS->delay[4].index >= SS->delay[4].length)
				SS->delay[4].index = 0;
			if (SS->delay[5].index >= SS->delay[5].length)
				SS->delay[5].index = 0;

			out[i] += (S32)left;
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
	case REVERB_PREDELAY:
		return F32_bits(SS->predelay_time);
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
	case REVERB_PREDELAY:
		previous = F32_bits(SS->predelay_time);
		SS->predelay_time = *(F32*)value;
		if (SS->predelay_time > MAX_PREDELAY_TIME)
			SS->predelay_time = MAX_PREDELAY_TIME;
		else if (SS->predelay_time < 0.0F)
			SS->predelay_time = 0.0F;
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
	ATTRIBUTE("Reverb Time",     REVERB_TIME,     RIB_PERCENT) \
	ATTRIBUTE("Reverb PreDelay", REVERB_PREDELAY, RIB_PERCENT) \
	ATTRIBUTE("Reverb Mix",      REVERB_MIX,      RIB_PERCENT)

#include "fltmain.h"

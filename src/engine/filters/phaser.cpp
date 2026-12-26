// Phaser.flt: four all-pass stages swept over a range of octaves, with feedback

#define FILTER_NAME "Phaser Filter"
#include "flt.h"

#define PI 3.14159265358979323846F

struct ALLPASS
{
	F32 x, y;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          feedback;
	F32          rate;         // octaves a second
	F32          range;        // octaves
	F32          base_freq;
	F32          mix;
	ALLPASS      stage1, stage2, stage3, stage4;
	F32          w;            // the sweep: radians a frame
	F32          w_min;
	F32          range_ratio;
	F32          w_max;
	F32          sweep_ratio;  // of w, a frame
	F32          sweep;        // sweep_ratio, or 1 / sweep_ratio on the way down
};

enum { PHASER_FEEDBACK, PHASER_RATE, PHASER_RANGE, PHASER_BASEFREQ, PHASER_MIX };

void __fastcall set_sweep(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;

	SS->w_min = SS->w = SS->base_freq * PI / rate;
	SS->range_ratio = (F32)pow(2.0, SS->range);
	SS->w_max = SS->range_ratio * SS->base_freq * PI / rate;
	SS->sweep = SS->sweep_ratio = (F32)pow(SS->range_ratio, SS->rate / (rate * 0.5F));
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
	SS->feedback = 0.8F;
	SS->rate = 2.0F;
	SS->range = 4.0F;
	SS->base_freq = 200.0F;
	SS->mix = 0.8F;
	set_sweep(SS, S);
	SS->stage1.x = 0.0F;
	SS->stage1.y = 0.0F;
	SS->stage2.x = 0.0F;
	SS->stage2.y = 0.0F;
	SS->stage3.x = 0.0F;
	SS->stage3.y = 0.0F;
	SS->stage4.x = 0.0F;
	SS->stage4.y = 0.0F;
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
		// The two channels go through the same stages, one after the other
		for (i = 0; i < samples; i += 2)
		{
			F32 in = (F32)temp[i];
			F32 k = (1.0F - SS->w) / (1.0F + SS->w);
			F64 x = in + SS->feedback * SS->stage4.y;
			SS->stage1.y = k * (SS->stage1.y + x) - SS->stage1.x;
			SS->stage1.x = x;
			SS->stage2.y = k * (SS->stage2.y + SS->stage1.y) - SS->stage2.x;
			SS->stage2.x = SS->stage1.y;
			SS->stage3.y = k * (SS->stage3.y + SS->stage2.y) - SS->stage3.x;
			SS->stage3.x = SS->stage2.y;
			SS->stage4.y = k * (SS->stage4.y + SS->stage3.y) - SS->stage4.x;
			SS->stage4.x = SS->stage3.y;
			out[i] += (S32)(in * dry + SS->stage4.y * mix);

			in = (F32)temp[i + 1];
			x = in + SS->feedback * SS->stage4.y;
			SS->stage1.y = k * (SS->stage1.y + x) - SS->stage1.x;
			SS->stage1.x = x;
			SS->stage2.y = k * (SS->stage2.y + SS->stage1.y) - SS->stage2.x;
			SS->stage2.x = SS->stage1.y;
			SS->stage3.y = k * (SS->stage3.y + SS->stage2.y) - SS->stage3.x;
			SS->stage3.x = SS->stage2.y;
			SS->stage4.y = k * (SS->stage4.y + SS->stage3.y) - SS->stage4.x;
			SS->stage4.x = SS->stage3.y;
			out[i + 1] += (S32)(in * dry + SS->stage4.y * mix);

			SS->w *= SS->sweep;
			if (SS->w > SS->w_max)
				SS->sweep = 1.0F / SS->sweep_ratio;
			else if (SS->w < SS->w_min)
				SS->sweep = SS->sweep_ratio;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			F32 in = (F32)temp[i];
			F32 k = (1.0F - SS->w) / (1.0F + SS->w);
			F64 x = in + SS->feedback * SS->stage4.y;
			SS->stage1.y = k * (SS->stage1.y + x) - SS->stage1.x;
			SS->stage1.x = x;
			SS->stage2.y = k * (SS->stage2.y + SS->stage1.y) - SS->stage2.x;
			SS->stage2.x = SS->stage1.y;
			SS->stage3.y = k * (SS->stage3.y + SS->stage2.y) - SS->stage3.x;
			SS->stage3.x = SS->stage2.y;
			SS->stage4.y = k * (SS->stage4.y + SS->stage3.y) - SS->stage4.x;
			SS->stage4.x = SS->stage3.y;
			out[i] += (S32)(in * dry + SS->stage4.y * mix);

			SS->w *= SS->sweep;
			if (SS->w > SS->w_max)
				SS->sweep = 1.0F / SS->sweep_ratio;
			else if (SS->w < SS->w_min)
				SS->sweep = SS->sweep_ratio;
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case PHASER_FEEDBACK:
		return F32_bits(SS->feedback);
	case PHASER_RATE:
		return F32_bits(SS->rate);
	case PHASER_RANGE:
		return F32_bits(SS->range);
	case PHASER_BASEFREQ:
		return F32_bits(SS->base_freq);
	case PHASER_MIX:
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
	case PHASER_FEEDBACK:
		previous = F32_bits(SS->feedback);
		SS->feedback = *(F32*)value;
		if (SS->feedback > 1.0F)
			SS->feedback = 1.0F;
		else if (SS->feedback < 0.0F)
			SS->feedback = 0.0F;
		break;
	case PHASER_RATE:
		previous = F32_bits(SS->rate);
		SS->rate = *(F32*)value;
		if (SS->rate > 4.0F)
			SS->rate = 4.0F;
		else if (SS->rate < 0.01F)
			SS->rate = 0.01F;
		break;
	case PHASER_RANGE:
		previous = F32_bits(SS->range);
		SS->range = *(F32*)value;
		if (SS->range > 4.0F)
			SS->range = 4.0F;
		else if (SS->range < 0.01F)
			SS->range = 0.01F;
		break;
	case PHASER_BASEFREQ:
		previous = F32_bits(SS->base_freq);
		SS->base_freq = *(F32*)value;
		if (SS->base_freq > 20000.0F)
			SS->base_freq = 20000.0F;
		else if (SS->base_freq < 20.0F)
			SS->base_freq = 20.0F;
		break;
	case PHASER_MIX:
		previous = F32_bits(SS->mix);
		SS->mix = *(F32*)value;
		if (SS->mix > 1.0F)
			SS->mix = 1.0F;
		else if (SS->mix < 0.0F)
			SS->mix = 0.0F;
		break;
	}
	set_sweep(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Phaser Feedback", PHASER_FEEDBACK, RIB_PERCENT) \
	ATTRIBUTE("Phaser Rate", PHASER_RATE, RIB_PERCENT) \
	ATTRIBUTE("Phaser Range", PHASER_RANGE, RIB_PERCENT) \
	ATTRIBUTE("Phaser BaseFreq", PHASER_BASEFREQ, RIB_PERCENT) \
	ATTRIBUTE("Phaser Mix", PHASER_MIX, RIB_PERCENT)

#include "fltmain.h"

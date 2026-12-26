// Autopan.flt: moves a stereo sound from side to side

#define FILTER_NAME "Autopan Filter"
#include "flt.h"

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          rate;      // milliseconds for one pass from left to right
	F32          mode;      // 0: jump back to the left at the end, else pan back
	F32          position;  // 0 = left, 1 = center, 2 = right
	F32          step;
};

enum { AUTOPAN_RATE, AUTOPAN_MODE };

void __fastcall calculate(SAMPLESTATE* SS, HSAMPLE S)
{
	SS->step = 2.0F / SS->rate / (SS->DRV->sample_rate * 0.001F);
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
	SS->rate = 2000.0F;
	SS->mode = 1.0F;
	SS->position = 0.0F;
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
	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			F32 left, right;
			if (SS->position <= 1.0F)
			{
				left = 1.0F;
				right = SS->position;
			}
			else
			{
				left = 1.0F - (SS->position - 1.0F);
				right = 1.0F;
			}

			SS->position += SS->step;
			if (SS->position <= 0.0F)
			{
				SS->position = 0.0F;
				SS->step = -SS->step;
			}
			if (SS->position >= 2.0F)
			{
				SS->position = 2.0F;
				if (SS->mode == 0.0F)
					SS->position = 0.0F;
				else
					SS->step = -SS->step;
			}

			out[i] += (S32)((F32)temp[i] * left);
			out[i + 1] += (S32)((F32)temp[i + 1] * right);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
			out[i] += (S32)(F32)temp[i];
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case AUTOPAN_RATE:
		return F32_bits(SS->rate);
	case AUTOPAN_MODE:
		return F32_bits(SS->mode);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case AUTOPAN_RATE:
		previous = F32_bits(SS->rate);
		SS->rate = *(F32*)value;
		if (SS->rate > 10000.0F)
			SS->rate = 10000.0F;
		else if (SS->rate < 20.0F)
			SS->rate = 20.0F;
		break;
	case AUTOPAN_MODE:
		previous = F32_bits(SS->mode);
		SS->mode = *(F32*)value;
		if (SS->mode > 1.0F)
			SS->mode = 1.0F;
		else if (SS->mode < 0.0F)
			SS->mode = 0.0F;
		break;
	}

	calculate(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Autopan Rate", AUTOPAN_RATE, RIB_PERCENT) \
	ATTRIBUTE("Autopan Mode", AUTOPAN_MODE, RIB_PERCENT)

#include "fltmain.h"

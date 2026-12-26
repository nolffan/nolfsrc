// Reson.flt: a two-pole resonator

#define FILTER_NAME "Resonator EQ Filter"
#include "flt.h"

struct CHANNEL
{
	F32 y1, y2;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          center;
	F32          width;
	F32          a0, b1, b2;
	CHANNEL      left, right;
};

enum { RESONATOR_CENTER, RESONATOR_WIDTH };

#define PI 3.14159265358979323846F

void __fastcall set_coefficients(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;
	F32 b2 = (F32)exp(-2.0F * PI * (SS->width / rate));

	SS->b2 = b2;
	SS->b1 = (-4.0F * b2 / (1.0F + b2)) * (F32)cos(2.0F * PI * (SS->center / rate));
	SS->a0 = (1.0F - b2) * (F32)sqrt(1.0F - SS->b1 * SS->b1 / (4.0F * b2));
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

	SS->S = S;
	SS->DRV = DRV;
	SS->center = 1000.0F;
	SS->width = 200.0F;
	set_coefficients(SS, S);
	SS->left.y1 = 0.0F;
	SS->left.y2 = 0.0F;
	SS->right.y1 = 0.0F;
	SS->right.y2 = 0.0F;
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

static __inline S32 filter(SAMPLESTATE* SS, F32* y1, F32* y2, F32 x)
{
	F32 y = SS->a0 * x - SS->b1 * *y1 - SS->b2 * *y2;
	*y2 = *y1;
	*y1 = y;
	return (S32)y;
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
			out[i] += filter(SS, &SS->left.y1, &SS->left.y2, (F32)temp[i]);
			out[i + 1] += filter(SS, &SS->right.y1, &SS->right.y2, (F32)temp[i + 1]);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
			out[i] += filter(SS, &SS->left.y1, &SS->left.y2, (F32)temp[i]);
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case RESONATOR_CENTER:
		return F32_bits(SS->center);
	case RESONATOR_WIDTH:
		return F32_bits(SS->width);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	F32 rate = SS->DRV->sample_rate;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case RESONATOR_CENTER:
		{
			previous = F32_bits(SS->center);
			SS->center = *(F32*)value;
			F32 limit = rate * 0.5F;
			if (SS->center > limit)
				SS->center = limit;
			else if (SS->center < 20.0F)
				SS->center = 20.0F;
		}
		break;
	case RESONATOR_WIDTH:
		{
			previous = F32_bits(SS->width);
			SS->width = *(F32*)value;
			F32 limit = rate * 0.5F;
			if (SS->width > limit)
				SS->width = limit;
			else if (SS->width < 20.0F)
				SS->width = 20.0F;
		}
		break;
	}

	set_coefficients(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Resonator Center", RESONATOR_CENTER, RIB_PERCENT) \
	ATTRIBUTE("Resonator Width", RESONATOR_WIDTH, RIB_PERCENT)

#include "fltmain.h"

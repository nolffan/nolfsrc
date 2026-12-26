// Highpass.flt: a second-order Butterworth high-pass filter

#define FILTER_NAME "HighPass Filter"
#include "flt.h"

struct CHANNEL
{
	F32 x1, x2, y1, y2;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          cutoff;
	CHANNEL      left, right;
	F32          a0, a1, a2, b1, b2;
};

enum { HIGHPASS_CUTOFF };

#define PI 3.14159265358979323846F

static __inline void set_coefficients(SAMPLESTATE* SS, F32 rate)
{
	F32 c = (F32)tan(PI * SS->cutoff / rate);
	F32 root2 = (F32)sqrt(2.0);

	SS->a0 = 1.0F / (1.0F + root2 * c + c * c);
	SS->a1 = -2.0F * SS->a0;
	SS->a2 = SS->a0;
	SS->b1 = 2.0F * SS->a0 * (c * c - 1.0F);
	SS->b2 = SS->a0 * (1.0F - root2 * c + c * c);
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
	SS->cutoff = 2000.0F;
	SS->left.x1 = 0.0F;
	SS->left.x2 = 0.0F;
	SS->left.y1 = 0.0F;
	SS->left.y2 = 0.0F;
	SS->right.x1 = 0.0F;
	SS->right.x2 = 0.0F;
	SS->right.y1 = 0.0F;
	SS->right.y2 = 0.0F;
	set_coefficients(SS, SS->DRV->sample_rate);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

static __inline S32 filter(CHANNEL* C, S32 in, F32 a0, F32 a1, F32 a2, F32 b1, F32 b2)
{
	F32 x = (F32)in;
	F32 y = a0 * x + a1 * C->x1 + a2 * C->x2 - b1 * C->y1 - b2 * C->y2;
	C->x2 = C->x1;
	C->x1 = x;
	C->y2 = C->y1;
	C->y1 = y + 1.0E-10F;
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
	F32 a0 = SS->a0;
	F32 a1 = SS->a1;
	F32 a2 = SS->a2;
	F32 b1 = SS->b1;
	F32 b2 = SS->b2;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			out[i] += filter(&SS->left, temp[i], a0, a1, a2, b1, b2);

			out[i + 1] += filter(&SS->right, temp[i + 1], a0, a1, a2, b1, b2);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			out[i] += filter(&SS->left, temp[i], a0, a1, a2, b1, b2);
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case HIGHPASS_CUTOFF:
		return F32_bits(SS->cutoff);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	U32 previous = (U32)-1;

	switch (preference)
	{
	case HIGHPASS_CUTOFF:
		{
			previous = F32_bits(SS->cutoff);
			SS->cutoff = *(F32*)value;
			F32 rate = SS->DRV->sample_rate;
			F32 limit = rate * 0.5F - 1.0F;
			if (SS->cutoff > limit)
				SS->cutoff = limit;
			else if (SS->cutoff < 20.0F)
				SS->cutoff = 20.0F;
			set_coefficients(SS, rate);
		}
		break;
	}
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Highpass Cutoff", HIGHPASS_CUTOFF, RIB_PERCENT)

#include "fltmain.h"

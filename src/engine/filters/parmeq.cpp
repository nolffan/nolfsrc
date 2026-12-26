// Parmeq.flt: one band of a parametric equalizer

#define FILTER_NAME "Parametric EQ Filter"
#include "flt.h"

struct CHANNEL
{
	F32 w0, w1, w2;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          center;
	F32          Q;
	F32          gain;                  // dB
	F32          a0, a1, a2, b1, b2;
	CHANNEL      left, right;
};

enum { PARMEQ_CENTER, PARMEQ_Q, PARMEQ_GAIN };

#define PI 3.14159265358979323846F

void __fastcall set_coefficients(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 g = SS->gain * (1.0F / 6.6F);
	// w is the reciprocal of the center frequency, but the pre-warp below needs
	// the frequency itself: k is always about 2 * rate, so a center near the
	// Nyquist frequency comes out too low (a retail fault)
	F32 w = 1.0F / (2.0F * PI * SS->center);
	F32 rate = SS->DRV->sample_rate;
	F32 k = w / (F32)tan(w / (2.0F * rate));

	SS->left.w0 = 0.0F;
	SS->left.w1 = 0.0F;
	SS->left.w2 = 0.0F;
	SS->right.w0 = 0.0F;
	SS->right.w1 = 0.0F;
	SS->right.w2 = 0.0F;

	F32 kk = k * k * w * w;
	F32 n = ((3.0F + g) * SS->Q) * k * w;
	F32 d = ((3.0F - g) * SS->Q) * k * w;
	F32 t = 1.0F + d + kk;

	SS->b2 = (1.0F - d + kk) / t;
	SS->a2 = (1.0F - n + kk) / t;
	SS->a1 = SS->b1 = 2.0F * (1.0F - kk) / t;
	SS->a0 = (1.0F + n + kk) / t;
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
	SS->Q = 1.0F;
	SS->gain = -8.0F;
	set_coefficients(SS, S);
	SS->left.w0 = 0.0F;
	SS->left.w1 = 0.0F;
	SS->left.w2 = 0.0F;
	SS->right.w0 = 0.0F;
	SS->right.w1 = 0.0F;
	SS->right.w2 = 0.0F;
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

// One sample through one channel, added to the output (direct form II)
#define FILTER(C, in, out)                                              \
{                                                                       \
	C.w0 = (F32)in - SS->b1 * C.w1 - SS->b2 * C.w2;                     \
	F64 y = SS->a0 * C.w0 + SS->a1 * C.w1 + SS->a2 * C.w2;              \
	C.w2 = C.w1;                                                        \
	C.w1 = C.w0;                                                        \
	out += (S32)y;                                                      \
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
			FILTER(SS->left, temp[i], out[i]);
			FILTER(SS->right, temp[i + 1], out[i + 1]);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
			FILTER(SS->left, temp[i], out[i]);
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case PARMEQ_CENTER:
		return F32_bits(SS->center);
	case PARMEQ_Q:
		return F32_bits(SS->Q);
	case PARMEQ_GAIN:
		return F32_bits(SS->gain);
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
	case PARMEQ_CENTER:
		{
			previous = F32_bits(SS->center);
			SS->center = *(F32*)value;
			F32 limit = rate * 0.5F - 1.0F;
			if (SS->center > limit)
				SS->center = limit;
			else if (SS->center < 20.0F)
				SS->center = 20.0F;
		}
		break;
	case PARMEQ_Q:
		previous = F32_bits(SS->Q);
		SS->Q = *(F32*)value;
		if (SS->Q > 1.0F)
			SS->Q = 1.0F;
		else if (SS->Q < 0.01F)
			SS->Q = 0.01F;
		break;
	case PARMEQ_GAIN:
		previous = F32_bits(SS->gain);
		SS->gain = *(F32*)value;
		if (SS->gain > 18.0F)
			SS->gain = 18.0F;
		else if (SS->gain < -18.0F)
			SS->gain = -18.0F;
		break;
	}

	set_coefficients(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("ParmEQ Center", PARMEQ_CENTER, RIB_PERCENT) \
	ATTRIBUTE("ParmEQ Q", PARMEQ_Q, RIB_PERCENT) \
	ATTRIBUTE("ParmEQ Gain", PARMEQ_GAIN, RIB_PERCENT)

#include "fltmain.h"

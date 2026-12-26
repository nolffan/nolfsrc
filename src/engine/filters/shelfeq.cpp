// Shelfeq.flt: a low shelf and a high shelf, one after the other

#define FILTER_NAME "ShelvingEQ Filter"
#include "flt.h"

struct CHANNEL
{
	F32 x[3];
	F32 y[3];
};

struct SHELF
{
	CHANNEL left, right;
	F32     a0, a1, a2, b0, b1, b2;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          low_freq;
	F32          low_gain;              // dB
	F32          high_freq;
	F32          high_gain;             // dB
	SHELF        low;
	SHELF        high;
};

enum { SHELFEQ_LOW_FREQ, SHELFEQ_LOW_GAIN, SHELFEQ_HIGH_FREQ, SHELFEQ_HIGH_GAIN };

#define PI 3.14159265358979323846F

void __fastcall set_coefficients(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;
	F32 g, A, w, sn, cs, beta;

	g = SS->low_gain * 0.05F;
	A = (F32)sqrt(pow(10.0, g));
	w = 2.0F * PI * (SS->low_freq / rate);
	sn = (F32)sin(w);
	cs = (F32)cos(w);
	beta = (F32)sqrt((A * A + 1.0F) - (A - 1.0F) * (A - 1.0F));

	SS->low.b0 = A * ((A + 1.0F) - (A - 1.0F) * cs + beta * sn);
	SS->low.b1 = 2.0F * A * ((A - 1.0F) - (A + 1.0F) * cs);
	SS->low.b2 = A * ((A + 1.0F) - (A - 1.0F) * cs - beta * sn);
	SS->low.a0 = (A + 1.0F) + (A - 1.0F) * cs + beta * sn;
	SS->low.a1 = -2.0F * ((A - 1.0F) + (A + 1.0F) * cs);
	SS->low.a2 = (A + 1.0F) + (A - 1.0F) * cs - beta * sn;

	g = SS->high_gain * 0.05F;
	A = (F32)sqrt(pow(10.0, g));
	w = 2.0F * PI * (SS->high_freq / rate);
	sn = (F32)sin(w);
	cs = (F32)cos(w);
	beta = (F32)sqrt((A * A + 1.0F) - (A - 1.0F) * (A - 1.0F));

	SS->high.b0 = A * ((A + 1.0F) + (A - 1.0F) * cs + beta * sn);
	SS->high.b1 = -2.0F * A * ((A - 1.0F) + (A + 1.0F) * cs);
	SS->high.b2 = A * ((A + 1.0F) + (A - 1.0F) * cs - beta * sn);
	SS->high.a0 = (A + 1.0F) - (A - 1.0F) * cs + beta * sn;
	SS->high.a1 = 2.0F * ((A - 1.0F) - (A + 1.0F) * cs);
	SS->high.a2 = (A + 1.0F) - (A - 1.0F) * cs - beta * sn;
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
	SS->low_freq = 500.0F;
	SS->low_gain = -10.0F;
	SS->high_freq = 4000.0F;
	SS->high_gain = 2.0F;
	SS->low.left.x[0] = 0.0F;
	SS->low.left.x[1] = 0.0F;
	SS->low.left.x[2] = 0.0F;
	SS->low.left.y[0] = 0.0F;
	SS->low.left.y[1] = 0.0F;
	SS->low.left.y[2] = 0.0F;
	SS->low.right.x[0] = 0.0F;
	SS->low.right.x[1] = 0.0F;
	SS->low.right.x[2] = 0.0F;
	SS->low.right.y[0] = 0.0F;
	SS->low.right.y[1] = 0.0F;
	SS->low.right.y[2] = 0.0F;
	SS->high.left.x[0] = 0.0F;
	SS->high.left.x[1] = 0.0F;
	SS->high.left.x[2] = 0.0F;
	SS->high.left.y[0] = 0.0F;
	SS->high.left.y[1] = 0.0F;
	SS->high.left.y[2] = 0.0F;
	SS->high.right.x[0] = 0.0F;
	SS->high.right.x[1] = 0.0F;
	SS->high.right.x[2] = 0.0F;
	SS->high.right.y[0] = 0.0F;
	SS->high.right.y[1] = 0.0F;
	SS->high.right.y[2] = 0.0F;
	set_coefficients(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

// One sample through one channel of a shelf
#define SHELF_FILTER(BAND, C, in, result)                               \
	F32 result = (BAND.b0 / BAND.a0) * in +                             \
	        (BAND.b1 / BAND.a0) * C.x[0] +                              \
	        (BAND.b2 / BAND.a0) * C.x[1] -                              \
	        (BAND.a1 / BAND.a0) * C.y[0] -                              \
	        (BAND.a2 / BAND.a0) * C.y[1];                               \
	C.x[1] = C.x[0];                                                    \
	C.x[0] = (F32)in;                                                   \
	C.y[1] = C.y[0];                                                    \
	C.y[0] = result + 1.0E-10F;

// ... and through both shelves, added to the output
#define FILTER(channel, in, out)                                        \
{                                                                       \
	F64 x = (F32)in;                                                    \
	SHELF_FILTER(SS->low, SS->low.channel, x, y1)                       \
	SHELF_FILTER(SS->high, SS->high.channel, y1, y2)                    \
	out += (S32)y2;                                                     \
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
			FILTER(left, temp[i], out[i]);
			FILTER(right, temp[i + 1], out[i + 1]);
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
			FILTER(left, temp[i], out[i]);
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case SHELFEQ_LOW_FREQ:
		return F32_bits(SS->low_freq);
	case SHELFEQ_LOW_GAIN:
		return F32_bits(SS->low_gain);
	case SHELFEQ_HIGH_FREQ:
		return F32_bits(SS->high_freq);
	case SHELFEQ_HIGH_GAIN:
		return F32_bits(SS->high_gain);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case SHELFEQ_LOW_FREQ:
		{
			previous = F32_bits(SS->low_freq);
			SS->low_freq = *(F32*)value;
			F32 limit = SS->DRV->sample_rate * 0.5F;
			if (SS->low_freq > limit)
				SS->low_freq = limit;
			else if (SS->low_freq < 20.0F)
				SS->low_freq = 20.0F;
		}
		break;
	case SHELFEQ_LOW_GAIN:
		previous = F32_bits(SS->low_gain);
		SS->low_gain = *(F32*)value;
		if (SS->low_gain > 20.0F)
			SS->low_gain = 20.0F;
		else if (SS->low_gain < -20.0F)
			SS->low_gain = -20.0F;
		break;
	case SHELFEQ_HIGH_FREQ:
		{
			previous = F32_bits(SS->high_freq);
			SS->high_freq = *(F32*)value;
			F32 limit = SS->DRV->sample_rate * 0.5F;
			if (SS->high_freq > limit)
				SS->high_freq = limit;
			else if (SS->high_freq < 20.0F)
				SS->high_freq = 20.0F;
		}
		break;
	case SHELFEQ_HIGH_GAIN:
		previous = F32_bits(SS->high_gain);
		SS->high_gain = *(F32*)value;
		if (SS->high_gain > 20.0F)
			SS->high_gain = 20.0F;
		else if (SS->high_gain < -20.0F)
			SS->high_gain = -20.0F;
		break;
	}

	set_coefficients(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("ShelvingEQ LowFreq", SHELFEQ_LOW_FREQ, RIB_PERCENT) \
	ATTRIBUTE("ShelvingEQ LowGain", SHELFEQ_LOW_GAIN, RIB_PERCENT) \
	ATTRIBUTE("ShelvingEQ HighFreq", SHELFEQ_HIGH_FREQ, RIB_PERCENT) \
	ATTRIBUTE("ShelvingEQ HighGain", SHELFEQ_HIGH_GAIN, RIB_PERCENT)

#include "fltmain.h"

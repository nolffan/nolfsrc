// Compress.flt: raises the quiet parts of the sound on a logarithmic curve

#define FILTER_NAME "Compressor Filter"

// This filter does not keep the driver's sample rate: it has its own
// FLT_open_driver, in place of the common one.
#define DRIVERSTATE     COMMON_DRIVERSTATE
#define FLT_open_driver COMMON_open_driver
#include "flt.h"
#undef DRIVERSTATE
#undef FLT_open_driver

struct DRIVERSTATE
{
	HDIGDRIVER dig;
	S32*       build_buffer;
	S32        build_size;
};

DRIVERSTATE* __stdcall FLT_open_driver(HDIGDRIVER dig, S32* build_buffer, S32 build_size)
{
	if (!temp)
	{
		temp = (S32*)AIL_mem_alloc_lock(512000);
		if (!temp)
			return NULL;
	}

	DRIVERSTATE* DRV = (DRIVERSTATE*)AIL_mem_alloc_lock(sizeof(DRIVERSTATE));
	if (!DRV)
	{
		strcpy(error_text, "Out of memory");
		return NULL;
	}
	memset(DRV, 0, sizeof(*DRV));

	DRV->dig = dig;
	DRV->build_buffer = build_buffer;
	DRV->build_size = build_size;
	return DRV;
}

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          ratio;
	F32          mix;
};

enum { COMPRESS_RATIO, COMPRESS_MIX };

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
	SS->ratio = 4.0F;
	SS->mix = 1.0F;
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
	F32 dry = 1.0F - SS->mix;
	F32 scale = 1.0F / (F32)log(SS->ratio + 1.0F);
	F32 gain = (10.0F - SS->ratio) * 0.1F;
	F32 x, y;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			x = (F32)(temp[i] >> 11) * (1.0F / 32768.0F);
			if (x < 0.0F)
				y = x * dry - ((F32)log(1.0F - x * gain) * scale) * SS->mix;
			else
				y = ((F32)log(x * gain + 1.0F) * scale) * SS->mix + x * dry;
			out[i] += (S32)(y * 32768.0F) << 11;

			x = (F32)(temp[i + 1] >> 11) * (1.0F / 32768.0F);
			if (x < 0.0F)
				y = x * dry - ((F32)log(1.0F - x * gain) * scale) * SS->mix;
			else
				y = ((F32)log(x * gain + 1.0F) * scale) * SS->mix + x * dry;
			out[i + 1] += (S32)(y * 32768.0F) << 11;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			x = (F32)(temp[i] >> 11) * (1.0F / 32768.0F);
			if (x < 0.0F)
				y = x * dry - ((F32)log(1.0F - x * gain) * scale) * SS->mix;
			else
				y = ((F32)log(x * gain + 1.0F) * scale) * SS->mix + x * dry;
			out[i] += (S32)(y * 32768.0F) << 11;
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case COMPRESS_RATIO:
		return F32_bits(SS->ratio);
	case COMPRESS_MIX:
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
	case COMPRESS_RATIO:
		previous = F32_bits(SS->ratio);
		SS->ratio = *(F32*)value;
		if (SS->ratio > 10.0F)
			SS->ratio = 10.0F;
		else if (SS->ratio < 1.0F)
			SS->ratio = 1.0F;
		break;
	case COMPRESS_MIX:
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
	ATTRIBUTE("Compressor Ratio", COMPRESS_RATIO, RIB_PERCENT) \
	ATTRIBUTE("Compressor Mix", COMPRESS_MIX, RIB_PERCENT)

#include "fltmain.h"

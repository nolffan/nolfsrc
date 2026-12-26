// Sdelay.flt: an echo with a delay of its own for each channel

#define FILTER_NAME "Stereo Delay Filter"
#include "flt.h"

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          left_time;    // milliseconds
	F32          right_time;
	F32          feedback;
	F32          mix;
	F32          sample_rate;
	F32*         left_line;
	F32*         right_line;
	S32          line_size;    // bytes, of each
	U32          left_position;
	U32          right_position;
	U32          unused;
};

enum { SDELAY_TIME_LEFT, SDELAY_TIME_RIGHT, SDELAY_FEEDBACK, SDELAY_MIX };

#define MAX_DELAY 2000.0F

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
	SS->left_time = 200.0F;
	SS->right_time = 250.0F;
	SS->feedback = 0.5F;
	SS->mix = 0.5F;
	SS->sample_rate = DRV->sample_rate;
	SS->line_size = (S32)(0.001F * (SS->sample_rate * MAX_DELAY)) * sizeof(F32);
	SS->left_line = (F32*)AIL_mem_alloc_lock(SS->line_size);
	SS->right_line = (F32*)AIL_mem_alloc_lock(SS->line_size);
	memset(SS->left_line, 0, SS->line_size);
	memset(SS->right_line, 0, SS->line_size);
	SS->left_position = 0;
	SS->right_position = 0;
	calculate(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS->left_line);
	AIL_mem_free_lock(SS->right_line);
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;
	U32 left_delay = (S32)(SS->left_time * SS->sample_rate * 0.001F);
	U32 right_delay = (S32)(SS->right_time * SS->sample_rate * 0.001F);
	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 dry = 1.0F - SS->mix;
	F32 wet = SS->mix;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			F32 x = (F32)temp[i];
			F32* line = &SS->left_line[SS->left_position];
			F32 y = *line * wet + x * dry;
			F32 echo = *line;
			*line = echo * SS->feedback + x;
			SS->left_position++;
			if (SS->left_position >= left_delay)
				SS->left_position = 0;
			out[i] += (S32)y;

			x = (F32)temp[i + 1];
			line = &SS->right_line[SS->right_position];
			y = *line * wet + x * dry;
			echo = *line;
			*line = echo * SS->feedback + x;
			SS->right_position++;
			if (SS->right_position >= right_delay)
				SS->right_position = 0;
			out[i + 1] += (S32)y;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			F32 x = (F32)temp[i];
			F32* line = &SS->left_line[SS->left_position];
			F32 y = *line * wet + x * dry;
			F32 echo = *line;
			*line = echo * SS->feedback + x;
			SS->left_position++;
			if (SS->left_position >= left_delay)
				SS->left_position = 0;
			out[i] += (S32)y;
		}
	}

	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case SDELAY_TIME_LEFT:
		return F32_bits(SS->left_time);
	case SDELAY_TIME_RIGHT:
		return F32_bits(SS->right_time);
	case SDELAY_FEEDBACK:
		return F32_bits(SS->feedback);
	case SDELAY_MIX:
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
	case SDELAY_TIME_LEFT:
		previous = F32_bits(SS->left_time);
		SS->left_time = *(F32*)value;
		if (SS->left_time > MAX_DELAY)
			SS->left_time = MAX_DELAY;
		else if (SS->left_time < 0.01F)
			SS->left_time = 0.01F;
		calculate(SS, S);
		break;
	case SDELAY_TIME_RIGHT:
		previous = F32_bits(SS->right_time);
		SS->right_time = *(F32*)value;
		if (SS->right_time > MAX_DELAY)
			SS->right_time = MAX_DELAY;
		else if (SS->right_time < 0.01F)
			SS->right_time = 0.01F;
		calculate(SS, S);
		break;
	case SDELAY_FEEDBACK:
		previous = F32_bits(SS->feedback);
		SS->feedback = *(F32*)value;
		if (SS->feedback > 1.0F)
			SS->feedback = 1.0F;
		else if (SS->feedback < 0.0F)
			SS->feedback = 0.0F;
		break;
	case SDELAY_MIX:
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
	ATTRIBUTE("Stereo Delay TimeL", SDELAY_TIME_LEFT, RIB_PERCENT) \
	ATTRIBUTE("Stereo Delay TimeR", SDELAY_TIME_RIGHT, RIB_PERCENT) \
	ATTRIBUTE("Stereo Delay Feedback", SDELAY_FEEDBACK, RIB_PERCENT) \
	ATTRIBUTE("Stereo Delay Mix", SDELAY_MIX, RIB_PERCENT)

#include "fltmain.h"

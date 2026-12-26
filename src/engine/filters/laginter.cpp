// Laginter.flt: resamples with a Lagrange interpolator instead of the mixer's
// linear one, at the full volume of the sample

#define FILTER_NAME "Lagrangian Interpolator"
#define FILTER_OWN_FETCH
#include "flt.h"

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	F32          output_rate;
	S32          reserved[3];
	F32          left[3];      // the last source frames used, the latest first
	F32          right[3];
	F32          ratio;        // source frames for each output frame
	F32          order;
};

enum { LAGINTER_ORDER };

#define OP_STEREO_SOURCE 8

void __fastcall update(SAMPLESTATE* SS, HSAMPLE S)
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

	S32 rate;
	SS->DRV = DRV;
	SS->S = S;
	SS->left[0] = 0.0F;
	SS->left[1] = 0.0F;
	SS->right[0] = 0.0F;
	SS->right[1] = 0.0F;
	SS->order = 3.0F;
	AIL_digital_configuration(DRV->dig, &rate, NULL, NULL);
	SS->output_rate = (F32)rate;
	update(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	AIL_mem_free_lock(SS);
	return 0;
}

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	S16* in = (S16*)*src;
	S32* out = *dest;
	U32 samples = ((S32)dest_end - (S32)out) / 4;
	U32 i;
	S32 n;
	F64 whole;
	F32 position;
	F32 f, x, y;
	F32 c0, c1, c2, c3;

	SS->ratio = (F32)AIL_sample_playback_rate(SS->S) / SS->output_rate;

	if (operation & OP_STEREO)
	{
		i = 0;
		position = 0.0F;
		do
		{
			f = (F32)modf(position, &whole);
			position += SS->ratio;

			S32 order = (S32)SS->order;
			switch (order)
			{
			case 0:
				c0 = f;
				c1 = 1.0F - f;
				break;
			case 1:
				c0 = (f + 1.0F) * f * 0.5F;
				c1 = -((f - 1.0F) * (f + 1.0F));
				c2 = (f - 1.0F) * f * 0.5F;
				break;
			case 2:
				c0 = (f - 1.0F) * (f - 2.0F) * 0.5F;
				c1 = -(f * (f - 2.0F));
				c2 = (f - 1.0F) * f * 0.5F;
				break;
			case 3:
				c0 = (f - 1.0F) * (f - 2.0F) * (f - 3.0F) * -0.166F;
				c1 = (f - 2.0F) * (f - 3.0F) * f * 0.5F;
				c2 = (f - 1.0F) * (f - 3.0F) * f * -0.5F;
				c3 = (f - 1.0F) * (f - 2.0F) * f * 0.166F;
				break;
			}

			if (operation & OP_STEREO_SOURCE)
			{
				n = (S32)whole * 2;
				switch (order)
				{
				case 0:
					*out++ += in[n] << 11;
					i++;

					x = (F32)in[n + 1];
					SS->right[2] = SS->right[1];
					SS->right[1] = SS->right[0];
					SS->right[0] = x;
					*out++ += (S32)x << 11;
					i++;
					break;
				case 1:
					x = (F32)in[n];
					y = c0 * SS->left[0] + c1 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;

					x = (F32)in[n + 1];
					y = c0 * SS->right[0] + c1 * x;
					SS->right[2] = SS->right[1];
					SS->right[1] = SS->right[0];
					SS->right[0] = x;
					*out++ += (S32)y << 11;
					i++;
					break;
				case 2:
					x = (F32)in[n];
					y = c0 * SS->left[1] + c1 * SS->left[0] + c2 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;

					x = (F32)in[n + 1];
					y = c0 * SS->right[1] + c1 * SS->right[0] + c2 * x;
					SS->right[2] = SS->right[1];
					SS->right[1] = SS->right[0];
					SS->right[0] = x;
					*out++ += (S32)y << 11;
					i++;
					break;
				case 3:
					x = (F32)in[n];
					y = c0 * SS->left[2] + c1 * SS->left[1] + c2 * SS->left[0] + c3 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;

					x = (F32)in[n + 1];
					y = c0 * SS->right[2] + c1 * SS->right[1] + c2 * SS->right[0] + c3 * x;
					SS->right[2] = SS->right[1];
					SS->right[1] = SS->right[0];
					SS->right[0] = x;
					*out++ += (S32)y << 11;
					i++;
					break;
				}
			}
			else
			{
				n = (S32)whole;
				switch (order)
				{
				case 0:
					x = (F32)in[n];
					*out++ += (S32)x << 11;
					i++;
					*out++ += (S32)x << 11;
					i++;
					break;
				case 1:
					x = (F32)in[n];
					y = c0 * SS->left[0] + c1 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;
					*out++ += (S32)y << 11;
					i++;
					break;
				case 2:
					x = (F32)in[n];
					y = c0 * SS->left[1] + c1 * SS->left[0] + c2 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;
					*out++ += (S32)y << 11;
					i++;
					break;
				case 3:
					x = (F32)in[n];
					y = c0 * SS->left[2] + c1 * SS->left[1] + c2 * SS->left[0] + c3 * x;
					SS->left[2] = SS->left[1];
					SS->left[1] = SS->left[0];
					SS->left[0] = x;
					*out++ += (S32)y << 11;
					i++;
					*out++ += (S32)y << 11;
					i++;
					break;
				}
			}
		}
		while (i < samples && (void*)&in[n] < src_end);
	}
	else
	{
		i = 0;
		position = 0.0F;
		do
		{
			// Always of the second order
			f = (F32)modf(position, &whole);
			position += SS->ratio;

			c0 = (f - 1.0F) * (f - 2.0F) * 0.5F;
			c1 = -(f * (f - 2.0F));
			c2 = (f - 1.0F) * f * 0.5F;

			if (operation & OP_STEREO_SOURCE)
				n = (S32)whole * 2;
			else
				n = (S32)whole;

			x = (F32)in[n];
			y = c0 * SS->left[1] + c1 * SS->left[0] + c2 * x;
			SS->left[1] = SS->left[0];
			SS->left[0] = x;
			*out++ += (S32)y << 11;
			i++;
		}
		while (i < samples && (void*)&in[n] < src_end);
	}

	*src = &in[n];
	*dest += samples;
	return 0;
}

U32 __stdcall FLTSMP_sample_attribute(SAMPLESTATE* SS, S32 attribute)
{
	switch (attribute)
	{
	case LAGINTER_ORDER:
		return F32_bits(SS->order);
	}
	return (U32)-1;
}

U32 __stdcall FLTSMP_set_sample_preference(SAMPLESTATE* SS, S32 preference, void const* value)
{
	HSAMPLE S = SS->S;
	U32 previous = (U32)-1;

	switch (preference)
	{
	case LAGINTER_ORDER:
		previous = F32_bits(SS->order);
		SS->order = *(F32*)value;
		if (SS->order > 3.0F)
			SS->order = 3.0F;
		else if (SS->order < 0.0F)
			SS->order = 0.0F;
		break;
	}
	update(SS, S);
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("LaGrange Filter Order", LAGINTER_ORDER, RIB_PERCENT)

#include "fltmain.h"

// Reverb3.flt: two banks of the reverb of Reverb2.flt (four combs and two
// all-pass filters), with damping, a low-pass filter on the output, and
// presets for the 26 environments of EAX

#define FILTER_NAME "Reverb3 Filter"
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

struct HISTORY
{
	F32 x1, x2, y1, y2;
};

struct COEFFICIENTS
{
	F32 a0, a1, a2, b1, b2;
};

struct SAMPLESTATE
{
	HSAMPLE      S;
	DRIVERSTATE* DRV;
	S32          reverb_on;
	S32          quality;                // 0: one bank for both sides, 1: one for each
	F32          reverb_time;            // milliseconds
	F32          predelay_time;          // milliseconds
	S32          max_size;
	DELAY        left[DELAYS];
	DELAY        right[DELAYS];
	S32          predelay_size;          // bytes
	DELAY        left_predelay;
	DELAY        right_predelay;
	F32          damping;                // Hz: the cutoff in front of the combs
	HISTORY      left_damp, right_damp;
	COEFFICIENTS damp;
	F32          sample_rate;
	F32          mix;
	F32          environment;
	S32          lowpass_on;
	F32          cutoff;                 // Hz
	HISTORY      left_low, right_low;
	COEFFICIENTS low;
};

enum
{
	REVERB_TIME, REVERB_PREDELAY, REVERB_DAMPING, REVERB_MIX,
	REVERB_ENVIRONMENT, LOWPASS_CUTOFF, REVERB_QUALITY
};

#define PI 3.14159265358979323846F

#define MAX_REVERB_TIME   10000.0F
#define MIN_REVERB_TIME   0.01F
#define MAX_PREDELAY_TIME 250.0F
#define MIN_CUTOFF        20.0F
#define SMALL             0.0001F

struct ENVIRONMENT
{
	F32 mix;
	F32 time;        // seconds
	F32 damping;     // a part of an eighth of the sample rate
	F32 predelay;    // milliseconds
};

static ENVIRONMENT environments[] =
{
	{ 0.0F,   1.493F, 0.5F,   0.0F },      // generic
	{ 0.25F,  0.1F,   0.4F,   0.0F },      // padded cell
	{ 0.417F, 0.4F,   0.666F, 0.0F },      // room
	{ 0.5F,   1.499F, 0.166F, 0.0F },      // bathroom
	{ 0.208F, 0.478F, 0.1F,   0.0F },      // living room
	{ 0.3F,   2.309F, 0.6F,   0.0F },      // stone room
	{ 0.203F, 4.279F, 0.5F,   0.0F },      // auditorium
	{ 0.5F,   3.961F, 0.5F,   0.0F },      // concert hall
	{ 0.5F,   2.886F, 1.3F,   0.0F },      // cave
	{ 0.361F, 7.284F, 0.332F, 0.0F },      // arena
	{ 0.5F,   10.0F,  0.3F,   0.0F },      // hangar
	{ 0.153F, 0.259F, 0.55F,  0.0F },      // carpeted hallway
	{ 0.361F, 1.493F, 0.5F,   0.0F },      // hallway
	{ 0.444F, 2.697F, 0.638F, 0.0F },      // stone corridor
	{ 0.25F,  1.49F,  0.5F,   100.0F },    // alley
	{ 0.111F, 1.49F,  0.5F,   100.0F },    // forest
	{ 0.08F,  1.2F,   0.5F,   100.0F },    // city
	{ 0.05F,  0.8F,   0.7F,   200.0F },    // mountains
	{ 0.55F,  3.0F,   0.45F,  150.0F },    // quarry
	{ 0.12F,  0.8F,   0.18F,  150.0F },    // plain
	{ 0.208F, 1.652F, 1.5F,   0.0F },      // parking lot
	{ 0.652F, 2.886F, 0.25F,  0.0F },      // sewer pipe
	{ 1.0F,   1.499F, 0.1F,   0.0F },      // underwater
	{ 0.875F, 8.392F, 1.39F,  0.0F },      // drugged
	{ 0.139F, 10.0F,  1.5F,   0.0F },      // dizzy
	{ 0.486F, 7.563F, 4.0F,   0.0F },      // psychotic
};

#ifdef NOLFSRC_MODERN
#define MAX_ENVIRONMENT 25.0F
#else
#define MAX_ENVIRONMENT 26.0F    // Retail: one too many, reads past the table
#endif

// Seconds: the length of the combs and the all-pass filters, then the time in
// which each all-pass filter dies away
static F32 delay_time[DELAYS] = { 0.0297F, 0.0371F, 0.0411F, 0.0437F, 0.005F, 0.0017F };
static F32 allpass_time[ALLPASSES] = { 0.0968535F, 0.032924F };

static S32 flush_buffers = 1;

#define CLEAR_HISTORY(H) \
	(H).x1 = 0.0F;       \
	(H).x2 = 0.0F;       \
	(H).y1 = 0.0F;       \
	(H).y2 = 0.0F;

// A second-order Butterworth low-pass filter, as in Lowpass.flt
static __inline void set_coefficients(COEFFICIENTS* C, F32 cutoff, F32 rate)
{
	F32 c = 1.0F / (F32)tan(PI * cutoff / rate);
	F32 root2 = (F32)sqrt(2.0);

	C->a0 = 1.0F / (1.0F + root2 * c + c * c);
	C->a1 = 2.0F * C->a0;
	C->a2 = C->a0;
	C->b1 = 2.0F * C->a0 * (1.0F - c * c);
	C->b2 = C->a0 * (1.0F - root2 * c + c * c);
}

void __fastcall set_delays(SAMPLESTATE* SS, HSAMPLE S)
{
	F32 rate = SS->DRV->sample_rate;

	if (SS->mix < SMALL)
	{
		if (SS->reverb_on == 1)
		{
			CLEAR_HISTORY(SS->left_damp);
			CLEAR_HISTORY(SS->right_damp);
		}
		SS->reverb_on = 0;
	}
	else
	{
		F32 seconds = SS->reverb_time * 0.001F;
		SS->reverb_on = 1;

		for (U32 i = 0; i < DELAYS; i++)
		{
			F32 length = rate * delay_time[i];
			SS->left[i].length = (S32)length;
			SS->right[i].length = (S32)length;
			if (flush_buffers)
			{
				S32 size = (S32)length * sizeof(F32);
				memset(SS->left[i].buffer, 0, size);
				memset(SS->right[i].buffer, 0, size);
				SS->left[i].index = 0;
				SS->right[i].index = 0;
			}

			// The gain that takes the signal down by 60 dB in the wanted time
			if (i < COMBS)
			{
				SS->left[i].gain = (F32)pow(0.001, delay_time[i] / seconds);
				SS->right[i].gain = (F32)pow(0.001, delay_time[i] / seconds);
			}
			else
			{
				SS->left[i].gain = (F32)pow(0.001, delay_time[i] / allpass_time[i - COMBS]);
				SS->right[i].gain = (F32)pow(0.001, delay_time[i] / allpass_time[i - COMBS]);
			}
		}

		seconds = SS->predelay_time * 0.001F;
		S32 length = (S32)(seconds * rate);
		SS->left_predelay.length = length;
		SS->right_predelay.length = length;
		if (flush_buffers)
		{
			memset(SS->left_predelay.buffer, 0, SS->predelay_size);
			memset(SS->right_predelay.buffer, 0, SS->predelay_size);
			SS->left_predelay.index = 0;
			SS->right_predelay.index = 0;
		}

		set_coefficients(&SS->damp, SS->damping, rate);
		flush_buffers = 0;
	}

	if (SS->cutoff >= rate * 0.5F - SMALL)
	{
		if (SS->lowpass_on == 1)
		{
			CLEAR_HISTORY(SS->left_low);
			CLEAR_HISTORY(SS->right_low);
		}
		SS->lowpass_on = 0;
	}
	else
	{
		SS->lowpass_on = 1;
		set_coefficients(&SS->low, SS->cutoff, rate);
	}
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
	SS->damping = 5000.0F;
	SS->mix = 0.0F;
	SS->environment = 0.0F;

	F32 rate = DRV->sample_rate;
	SS->sample_rate = rate;
	F32 samples = rate * MAX_REVERB_TIME;
	SS->max_size = (S32)(samples * 0.001F) * sizeof(F32);

	S32 size;
	for (U32 i = 0; i < DELAYS; i++)
	{
		size = (S32)(rate * delay_time[i]) * sizeof(F32);
		SS->left[i].buffer = (F32*)AIL_mem_alloc_lock(size);
		SS->right[i].buffer = (F32*)AIL_mem_alloc_lock(size);
#ifdef NOLFSRC_MODERN
		// Retail: only the first sample of a run gets empty buffers, because
		// set_delays clears flush_buffers for all. The others start with
		// whatever the memory held.
		memset(SS->left[i].buffer, 0, size);
		memset(SS->right[i].buffer, 0, size);
#endif
	}

	samples = rate * 0.25F;
	size = (S32)(samples * 4.0F);
	SS->predelay_size = size;
	SS->left_predelay.buffer = (F32*)AIL_mem_alloc_lock(size);
	SS->right_predelay.buffer = (F32*)AIL_mem_alloc_lock(size);
#ifdef NOLFSRC_MODERN
	memset(SS->left_predelay.buffer, 0, size);
	memset(SS->right_predelay.buffer, 0, size);
#endif

	CLEAR_HISTORY(SS->left_damp);
	CLEAR_HISTORY(SS->right_damp);
	CLEAR_HISTORY(SS->left_low);
	CLEAR_HISTORY(SS->right_low);
	SS->cutoff = SS->DRV->sample_rate * 0.5F;
	set_delays(SS, S);
	return SS;
}

S32 __stdcall FLTSMP_close_sample(SAMPLESTATE* SS)
{
	for (S32 i = 0; i < DELAYS; i++)
	{
		AIL_mem_free_lock(SS->left[i].buffer);
		AIL_mem_free_lock(SS->right[i].buffer);
	}
	AIL_mem_free_lock(SS->left_predelay.buffer);
	AIL_mem_free_lock(SS->right_predelay.buffer);
	AIL_mem_free_lock(SS);
	return 0;
}

// Takes the oldest value from a pre-delay, and puts a new one in its place
#define PREDELAY(D, out, in)               \
	out = (D).buffer[(D).index];           \
	(D).buffer[(D).index] = (in);          \
	(D).index++;                           \
	if ((D).index >= (D).length)           \
		(D).index = 0;

#define LOWPASS(H, y, x, a0, a1, a2, b1, b2)                                          \
	y = (a0) * x;                                                                     \
	y += (a2) * (H).x2 + (a1) * (H).x1 - (b1) * (H).y1 - (b2) * (H).y2;               \
	(H).x2 = (H).x1;                                                                  \
	(H).x1 = x;                                                                       \
	(H).y2 = (H).y1;                                                                  \
	(H).y1 = y + 1.0E-10F;

#define WRAP(D)                            \
	if ((D).index >= (D).length)           \
		(D).index = 0;

// The four combs of a bank, side by side
#define COMB_FILTERS(D, B, sum, in)                                \
	sum = B##0[(D)[0].index] + B##1[(D)[1].index]                  \
	    + B##2[(D)[2].index] + B##3[(D)[3].index];                 \
	B##0[(D)[0].index] = B##0[(D)[0].index] * gain0 + in;          \
	B##1[(D)[1].index] = B##1[(D)[1].index] * gain1 + in;          \
	B##2[(D)[2].index] = B##2[(D)[2].index] * gain2 + in;          \
	B##3[(D)[3].index] = B##3[(D)[3].index] * gain3 + in;          \
	(D)[0].index++;                                                \
	(D)[1].index++;                                                \
	(D)[2].index++;                                                \
	(D)[3].index++;                                                \
	WRAP((D)[0]);                                                  \
	WRAP((D)[1]);                                                  \
	WRAP((D)[2]);                                                  \
	WRAP((D)[3]);

S32 __stdcall FLTSMP_sample_process(SAMPLESTATE* SS, void** src, S32* src_fract, void* src_end, S32** dest, S32* dest_end, S32* left_val, S32* right_val, S32 src_step, S32 scale_left, S32 scale_right, S32 scale_mono, MIXER* mixer, U32 operation)
{
	// Nothing to do: the mixer can add the sample itself
	if (!SS->reverb_on && !SS->lowpass_on)
		return 1;

	S32* out = *dest;
	S32 bytes = (S32)dest_end - (S32)out;

	F32  gain0 = SS->left[0].gain;
	F32  gain1 = SS->left[1].gain;
	F32  gain2 = SS->left[2].gain;
	F32  gain3 = SS->left[3].gain;
	F32  gain4 = SS->left[4].gain;
	F32  gain5 = SS->left[5].gain;
	F32* l0 = SS->left[0].buffer;
	F32* l1 = SS->left[1].buffer;
	F32* l2 = SS->left[2].buffer;
	F32* l3 = SS->left[3].buffer;
	F32* l4 = SS->left[4].buffer;
	F32* l5 = SS->left[5].buffer;
	F32* r0 = SS->right[0].buffer;
	F32* r1 = SS->right[1].buffer;
	F32* r2 = SS->right[2].buffer;
	F32* r3 = SS->right[3].buffer;
	F32* r4 = SS->right[4].buffer;
	F32* r5 = SS->right[5].buffer;
	F32  a0 = SS->low.a0;
	F32  a1 = SS->low.a1;
	F32  a2 = SS->low.a2;
	F32  b1 = SS->low.b1;
	F32  b2 = SS->low.b2;

	memset(temp, 0, bytes);

	S32* end = temp;
	S32* temp_end = (S32*)((char*)temp + bytes);
	mixer->merge(src, src_fract, src_end, &end, temp_end, left_val, right_val, src_step, scale_left, scale_right, operation, AIL_MMX_available());

	U32 samples = ((S32)end - (S32)temp) / 4;
	F32 dry = 1.0F - SS->mix;
	F32 wet = SS->mix;
	F32 x, y, in, sum, d, e, v, left, right;
	U32 i;

	if (operation & OP_STEREO)
	{
		for (i = 0; i < samples; i += 2)
		{
			x = (F32)temp[i];
			if (SS->reverb_on)
			{
				y = (F32)temp[i + 1];
				PREDELAY(SS->left_predelay, in, SS->quality ? x : y + x);
				LOWPASS(SS->left_damp, v, in, SS->damp.a0, SS->damp.a1, SS->damp.a2, SS->damp.b1, SS->damp.b2);
				COMB_FILTERS(SS->left, l, sum, v);

				d = l4[SS->left[4].index];
				v = d * gain4 + sum;
				l4[SS->left[4].index] = v;
				SS->left[4].index++;
				v = d - v * gain4;

				d = l5[SS->left[5].index];
				sum = d * gain5;
				e = v * 0.25F + sum;
				l5[SS->left[5].index] = e;
				SS->left[5].index++;
				left = (d - e * gain5) * wet + x * dry;
				WRAP(SS->left[4]);
				WRAP(SS->left[5]);

				if (!SS->quality)
				{
					// The other side differs in the level into the last filter
					right = (d - (v * 0.15F + sum) * gain5) * wet + y * dry;
				}
				else
				{
					PREDELAY(SS->right_predelay, in, y);
					LOWPASS(SS->right_damp, v, in, SS->damp.a0, SS->damp.a1, SS->damp.a2, SS->damp.b1, SS->damp.b2);
					COMB_FILTERS(SS->right, r, sum, v);

					d = r4[SS->right[4].index];
					v = d * gain4 + sum;
					r4[SS->right[4].index] = v;
					SS->right[4].index++;
					v = d - v * gain4;

					d = r5[SS->right[5].index];
					sum = d * gain5;
					r5[SS->right[5].index] = v * 0.25F + sum;
					SS->right[5].index++;
					right = (d - (v * 0.15F + sum) * gain5) * wet + y * dry;
					WRAP(SS->right[4]);
					WRAP(SS->right[5]);
				}
			}
			else
			{
				left = x;
				right = (F32)temp[i + 1];
			}

			if (SS->lowpass_on)
			{
				LOWPASS(SS->left_low, v, left, a0, a1, a2, b1, b2);
				out[i] += (S32)v;
				LOWPASS(SS->right_low, v, right, a0, a1, a2, b1, b2);
				right = v;
			}
			else
				out[i] += (S32)left;
			out[i + 1] += (S32)right;
		}
	}
	else
	{
		for (i = 0; i < samples; i++)
		{
			x = (F32)temp[i];
			if (SS->reverb_on)
			{
				PREDELAY(SS->left_predelay, in, x);
				LOWPASS(SS->left_damp, v, in, SS->damp.a0, SS->damp.a1, SS->damp.a2, SS->damp.b1, SS->damp.b2);
				COMB_FILTERS(SS->left, l, sum, v);

				d = l4[SS->left[4].index];
				v = d * gain4 + sum;
				l4[SS->left[4].index] = v;
				SS->left[4].index++;
				v = d - v * gain4;

				d = l5[SS->left[5].index];
				v *= 0.25F;
				e = v + d * gain5;
				l5[SS->left[5].index] = e;
				SS->left[5].index++;
				x = (d - e * gain5) * wet + x * dry;
				WRAP(SS->left[4]);
				WRAP(SS->left[5]);
			}

			if (SS->lowpass_on)
			{
				LOWPASS(SS->left_low, v, x, a0, a1, a2, b1, b2);
				out[i] += (S32)v;
			}
			else
			{
				out[i] += (S32)x;
			}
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
	case REVERB_DAMPING:
		return F32_bits(SS->damping);
	case REVERB_MIX:
		return F32_bits(SS->mix);
	case REVERB_ENVIRONMENT:
		return F32_bits(SS->environment);
	case LOWPASS_CUTOFF:
		return F32_bits(SS->cutoff);
	case REVERB_QUALITY:
		return F32_bits((F32)SS->quality);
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

	case REVERB_DAMPING:
		{
			previous = F32_bits(SS->damping);
			SS->damping = *(F32*)value;
#ifdef NOLFSRC_MODERN
			F32 limit = rate * 0.499F;     // 1 Hz below half still grows
#else
			// Retail: at exactly half the sample rate the filter is not
			// stable, and the sound grows until it is only noise
			F32 limit = rate * 0.5F;
#endif
			if (SS->damping > limit)
				SS->damping = limit;
			else if (SS->damping < MIN_CUTOFF)
				SS->damping = MIN_CUTOFF;
			set_delays(SS, S);
		}
		break;

	case REVERB_MIX:
		previous = F32_bits(SS->mix);
		SS->mix = *(F32*)value;
		if (SS->mix > 1.0F)
			SS->mix = 1.0F;
		else if (SS->mix < 0.0F)
			SS->mix = 0.0F;
		set_delays(SS, S);
		break;

	case REVERB_ENVIRONMENT:
		{
			previous = F32_bits(SS->environment);
			SS->environment = *(F32*)value;
			if (SS->environment > MAX_ENVIRONMENT)
				SS->environment = MAX_ENVIRONMENT;
			else if (SS->environment < 0.0F)
				SS->environment = 0.0F;

			S32 e = (S32)SS->environment;
			SS->reverb_time = environments[e].time * 1000.0F;
			SS->mix = environments[e].mix;
			SS->damping = environments[e].damping * (rate * 0.125F);
			SS->predelay_time = environments[e].predelay;

			if (SS->predelay_time > MAX_PREDELAY_TIME)
				SS->predelay_time = MAX_PREDELAY_TIME;
			else if (SS->predelay_time < 0.0F)
				SS->predelay_time = 0.0F;
			if (SS->damping > rate * 0.125F)
				SS->damping = rate * 0.125F;
			else if (SS->damping < 200.0F)
				SS->damping = 200.0F;
			if (SS->mix > 1.0F)
				SS->mix = 1.0F;
			else if (SS->mix < 0.0F)
				SS->mix = 0.0F;
			if (SS->reverb_time > MAX_REVERB_TIME)
				SS->reverb_time = MAX_REVERB_TIME;
			else if (SS->reverb_time < MIN_REVERB_TIME)
				SS->reverb_time = MIN_REVERB_TIME;
			set_delays(SS, S);
		}
		break;

	case LOWPASS_CUTOFF:
		previous = F32_bits(SS->cutoff);
		SS->cutoff = *(F32*)value;
		if (SS->cutoff < MIN_CUTOFF)
			SS->cutoff = MIN_CUTOFF;
		set_delays(SS, S);
		break;

	case REVERB_QUALITY:
		previous = F32_bits((F32)SS->quality);
		SS->quality = *(F32*)value > SMALL ? 1 : 0;
		break;
	}
	return previous;
}

#define FILTER_ATTRIBUTES \
	ATTRIBUTE("Reverb Time",            REVERB_TIME,        RIB_PERCENT) \
	ATTRIBUTE("Reverb PreDelay",        REVERB_PREDELAY,    RIB_PERCENT) \
	ATTRIBUTE("Reverb Damping",         REVERB_DAMPING,     RIB_PERCENT) \
	ATTRIBUTE("Reverb Mix",             REVERB_MIX,         RIB_PERCENT) \
	ATTRIBUTE("Reverb EAX Environment", REVERB_ENVIRONMENT, RIB_PERCENT) \
	ATTRIBUTE("Lowpass Cutoff",         LOWPASS_CUTOFF,     RIB_PERCENT) \
	ATTRIBUTE("Reverb Quality",         REVERB_QUALITY,     RIB_PERCENT)

#include "fltmain.h"

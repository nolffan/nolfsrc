// Capture.flt: writes the finished mix to a wave file
//
// The mixer's thread puts each block in a ring buffer, and a thread of the
// filter's own writes the ring buffer to the file.

#define FILTER_NAME "Capture Filter"
#define FILTER_OWN_DRIVER
#include "flt.h"
#include <mmsystem.h>

#define RING_SIZE   (1024 * 1024)
#define WRITE_LIMIT 32768       // the most to write at one time
#define IDLE_MS     300

#define FORMAT_16BIT  1
#define FORMAT_STEREO 2

struct DRIVERSTATE
{
	HDIGDRIVER dig;
	S32*       build_buffer;
	S32        build_size;
	U8*        ring;
	U8*        ring_end;
	S32        ring_size;
	U8*        read;
	U8*        write;
	S32        capturing;
	S32        rate;
	S32        format;
	HANDLE     file;
	HANDLE     thread;
	HANDLE     stop;            // the event that ends the thread
	U32        bytes_written;
};

struct WAVEHEADER
{
	U32 riff;
	U32 riff_size;
	U32 wave;
	U32 fmt;
	U32 fmt_size;
	U16 format_tag;
	U16 channels;
	U32 samples_per_sec;
	U32 bytes_per_sec;
	U16 block_align;
	U16 bits_per_sample;
	U32 data;
	U32 data_size;
};

enum { CAPTURE_FILENAME };

static char         filename[256] = "default.wav";
static volatile LONG flushing;
static char         previous_filename[256];

U32 __stdcall FLT_set_provider_preference(S32 preference, void const* value)
{
	switch (preference)
	{
	case CAPTURE_FILENAME:
		strcpy(previous_filename, filename);
#ifdef NOLFSRC_MODERN
		lstrcpyn(filename, (char const*)value, sizeof(filename));
#else
		strcpy(filename, (char const*)value);
#endif
		return (U32)previous_filename;
	}
	return (U32)-1;
}

void __fastcall flush_ring(DRIVERSTATE* DRV);

static DWORD WINAPI capture_thread(LPVOID parameter)
{
	DRIVERSTATE* DRV = (DRIVERSTATE*)parameter;

	while (WaitForSingleObject(DRV->stop, IDLE_MS) == WAIT_TIMEOUT)
	{
		if (DRV->capturing)
			flush_ring(DRV);
	}
	return 0;
}

void __fastcall flush_ring(DRIVERSTATE* DRV)
{
	__asm lock inc flushing
	while (flushing != 1)
		Sleep(1);

	while (DRV->write != DRV->read)
	{
		U8* end = DRV->write;
		if (end < DRV->read)
			end = DRV->ring_end;

		S32 bytes = end - DRV->read;
		if (bytes > WRITE_LIMIT)
			bytes = WRITE_LIMIT;

		DWORD written;
		WriteFile(DRV->file, DRV->read, bytes, &written, NULL);
		Sleep(1);

		DRV->read += bytes;
		if (DRV->read >= DRV->ring_end)
			DRV->read -= DRV->ring_size;
		DRV->bytes_written += written;
	}

	__asm lock dec flushing
}

void __fastcall write_header(DRIVERSTATE* DRV);

DRIVERSTATE* __stdcall FLT_open_driver(HDIGDRIVER dig, S32* build_buffer, S32 build_size)
{
	if (!filename[0])
	{
		strcpy(error_text, "NULL filename");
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
	DRV->capturing = FALSE;
	DRV->ring_size = RING_SIZE;
	DRV->ring = (U8*)AIL_mem_alloc_lock(RING_SIZE);
	if (!DRV->ring)
	{
		strcpy(error_text, "Could not allocate capture buffer");
		AIL_mem_free_lock(DRV);
		return NULL;
	}
	DWORD id;
	DRV->ring_end = DRV->ring + DRV->ring_size;
	DRV->read = DRV->ring;
	DRV->write = DRV->ring;

	AIL_digital_configuration(dig, &DRV->rate, &DRV->format, NULL);

	DRV->stop = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (!DRV->stop)
	{
		strcpy(error_text, "Could not create thread event");
		goto failed;
	}

	DRV->thread = CreateThread(NULL, 0, capture_thread, DRV, 0, &id);
	if (!DRV->thread)
	{
		strcpy(error_text, "Could not create IO thread");
#ifdef NOLFSRC_MODERN
		CloseHandle(DRV->stop);
#endif
		goto failed;
	}

	DRV->file = CreateFile(filename, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (DRV->file == INVALID_HANDLE_VALUE)
	{
		strcpy(error_text, "Could not create file");
#ifdef NOLFSRC_MODERN
		// The retail filter leaves the thread running on freed memory
		SetEvent(DRV->stop);
		WaitForSingleObject(DRV->thread, INFINITE);
		CloseHandle(DRV->stop);
		CloseHandle(DRV->thread);
#endif
failed:
		AIL_mem_free_lock(DRV->ring);
		AIL_mem_free_lock(DRV);
		return NULL;
	}

	DRV->read = DRV->ring;
	DRV->write = DRV->ring;
	DRV->bytes_written = 0;
	write_header(DRV);
	DRV->capturing = TRUE;
	return DRV;
}

void __fastcall write_header(DRIVERSTATE* DRV)
{
	WAVEHEADER header;

	header.riff = mmioFOURCC('R', 'I', 'F', 'F');
	header.riff_size = DRV->bytes_written + sizeof(header) - 8;
	header.wave = mmioFOURCC('W', 'A', 'V', 'E');
	header.fmt = mmioFOURCC('f', 'm', 't', ' ');
	header.fmt_size = 16;
	header.format_tag = WAVE_FORMAT_PCM;
	header.channels = (DRV->format & FORMAT_STEREO) ? 2 : 1;
	header.samples_per_sec = DRV->rate;
	header.bits_per_sample = (DRV->format & FORMAT_16BIT) ? 16 : 8;
	header.block_align = (header.channels * header.bits_per_sample) / 8;
	header.bytes_per_sec = (header.channels * header.bits_per_sample * DRV->rate) / 8;
	header.data = mmioFOURCC('d', 'a', 't', 'a');
	header.data_size = DRV->bytes_written;

	DWORD written;
	SetFilePointer(DRV->file, 0, NULL, FILE_BEGIN);
	WriteFile(DRV->file, &header, sizeof(header), &written, NULL);
}

S32 __stdcall FLT_close_driver(DRIVERSTATE* DRV)
{
	SetEvent(DRV->stop);
	WaitForSingleObject(DRV->thread, INFINITE);
	CloseHandle(DRV->stop);
	CloseHandle(DRV->thread);

	if (DRV->capturing)
	{
		DRV->capturing = FALSE;
		flush_ring(DRV);
		write_header(DRV);
		CloseHandle(DRV->file);
	}

	if (DRV->ring)
	{
		AIL_mem_free_lock(DRV->ring);
		DRV->ring = NULL;
	}
	AIL_mem_free_lock(DRV);
	return 0;
}

void __stdcall FLT_premix_process(DRIVERSTATE* DRV)
{
}

void __stdcall FLT_postmix_process(DRIVERSTATE* DRV)
{
	S32* src = DRV->build_buffer;
	U32 samples = (U32)DRV->build_size / sizeof(S32);
	U32 room;

	if (DRV->read == DRV->write)
		room = DRV->ring_size;
	else if (DRV->read > DRV->write)
		room = DRV->read - DRV->write - 2;
	else
		room = DRV->ring_size - (DRV->write - DRV->read) - 2;

	// What does not fit is lost
	if (DRV->format & FORMAT_16BIT)
	{
		room /= 2;
		if (samples > room)
			samples = room;

		while (samples--)
		{
			S32 s = *src++ >> 11;
			if (s > 32767)
				s = 32767;
			else if (s < -32768)
				s = -32768;
			*(S16*)DRV->write = (S16)s;
			DRV->write += 2;
			if (DRV->write >= DRV->ring_end)
				DRV->write -= DRV->ring_size;
		}
	}
	else
	{
		if (samples > room)
			samples = room;

		while (samples--)
		{
			S32 s = *src++ >> 19;
			if (s > 127)
				s = 127;
			else if (s < -128)
				s = -128;
			*DRV->write = (U8)(s + 128);
			DRV->write += 1;
			if (DRV->write >= DRV->ring_end)
				DRV->write -= DRV->ring_size;
		}
	}
}

#define FILTER_ATTRIBUTES \
	{ RIB_PREFERENCE, "Filename", CAPTURE_FILENAME, RIB_STRING },

#include "fltmain.h"

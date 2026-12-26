// ----------------------------------------------------------------------- //
//
// MODULE  : p1_filters.cpp
//
// PURPOSE : Package P1 (MODERN.md), M-P1-39: loads our sound filters.  See
//           p1_filters.h.
//
//           Modern build only (NOLFSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#include "p1_filters.h"

#include <windows.h>
#include <string.h>

typedef void* (__stdcall *LoadProviderFn)(const char* pPath);

void P1_LoadSoundFilters()
{
	static const char* const s_Filters[] =
	{
		"Autopan", "Bandpass", "Capture",  "Chorus",  "Compress",
		"Flange",  "Highpass", "Laginter", "Lowpass", "Mdelay",
		"Parmeq",  "Phaser",   "Reson",    "Reverb1", "Reverb2",
		"Reverb3", "Ringmod",  "Sdelay",   "Shelfeq",
	};
	char			path[MAX_PATH + 32];
	char*			pName;
	DWORD			nLen;
	int				i;
	LoadProviderFn	pfnLoad;

	pfnLoad = (LoadProviderFn)GetProcAddress(GetModuleHandleA("mss32.dll"),
	                                         "RIB_load_provider_library");
	if (!pfnLoad)
		return;

	// The full path: the working directory can be another one.
	nLen = GetModuleFileNameA(NULL, path, MAX_PATH);
	if (!nLen || nLen >= MAX_PATH)
		return;

	pName = strrchr(path, '\\');
	if (!pName)
		return;

	strcpy(pName + 1, "filters\\");
	pName += strlen(pName);

	for (i = 0; i < sizeof(s_Filters) / sizeof(s_Filters[0]); i++)
	{
		strcpy(pName, s_Filters[i]);
		strcat(pName, ".flt");

		if (GetFileAttributesA(path) != 0xffffffff)
			pfnLoad(path);
	}
}

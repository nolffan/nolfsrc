// nolfplat_com.cpp -- the little of COM the engine calls (include/nolfcom.h):
// DirectMusic is the only thing it creates, and natively there is none, so
// CoCreateInstance fails as on a PC without it and the game runs without
// music (docs/ANDROID.md, M5).

#include "nolfplat.h"

#include <stdlib.h>

#include "nolfplat_guids.inc"

extern "C" HRESULT CoInitialize(LPVOID) { return S_OK; }
extern "C" HRESULT CoInitializeEx(LPVOID, DWORD) { return S_OK; }
extern "C" void CoUninitialize(void) {}

extern "C" HRESULT CoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* ppv)
{
    if (ppv)
        *ppv = NULL;
    return REGDB_E_CLASSNOTREG;
}

extern "C" void* CoTaskMemAlloc(size_t n) { return plat_Malloc(n); }
extern "C" void  CoTaskMemFree(void* p) { plat_Free(p); }

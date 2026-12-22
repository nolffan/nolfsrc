// nolfplat_com.cpp -- the little of COM the engine calls (include/nolfcom.h):
// DirectMusic is the only thing it creates, and natively there is none, so
// CoCreateInstance fails as on a PC without it and the game runs without
// music (docs/ANDROID.md, M5).

#include "nolfplat.h"

#include <stdlib.h>

#define NOLF_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    extern "C" const GUID name = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }

NOLF_GUID(GUID_NULL,          0x00000000, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
NOLF_GUID(IID_IUnknown,       0x00000000, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);
NOLF_GUID(IID_IStream,        0x0000000C, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);
NOLF_GUID(IID_IPersistStream, 0x00000109, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);

extern "C" HRESULT CoInitialize(LPVOID) { return S_OK; }
extern "C" HRESULT CoInitializeEx(LPVOID, DWORD) { return S_OK; }
extern "C" void CoUninitialize(void) {}

extern "C" HRESULT CoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* ppv)
{
    if (ppv)
        *ppv = NULL;
    return REGDB_E_CLASSNOTREG;
}

extern "C" void* CoTaskMemAlloc(size_t n) { return malloc(n); }
extern "C" void  CoTaskMemFree(void* p) { free(p); }

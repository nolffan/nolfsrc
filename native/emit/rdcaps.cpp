// rdcaps.cpp -- the 64-bit builds: what the renderer's core reads from the
// device it draws with, which is on the other side of native/host.
#include "../../src/modern/render/rdev.h"

void mr_Print(const char* pFormat, ...);         // the console

extern "C" {
const char g_RDDll[] = "gles.ren", g_RDLog[] = "gles.log", g_RDCard[] = "OpenGLES";
RDCaps g_RDCaps;
bool nolf_CreateDevice(void* hWnd, uint32_t nWidth, uint32_t nHeight, bool bWindowed, int nSwapInterval, int nSamples,
                       RDCaps* pCaps, void (*pPrint)(const char*, ...));
bool rd_CreateDevice(void* hWnd, uint32_t nWidth, uint32_t nHeight, bool bWindowed, int nSwapInterval, int nSamples)
{
    return nolf_CreateDevice(hWnd, nWidth, nHeight, bWindowed, nSwapInterval, nSamples, &g_RDCaps, mr_Print);
}
}

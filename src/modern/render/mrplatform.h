// mrplatform.h -- what the renderer core needs from the system under it.
//
// The display modes and the engine's window sized for a mode: the Mac
// renderer did these with DrawSprocket, mr_window.cpp does them with
// user32 and ChangeDisplaySettings. The device on that window is the
// backend's (rdev.h). Everything else in the core is the engine's
// interface, so a native build for another system (Linux, under its own
// port of the engine) supplies these calls and an OpenGL device, and
// leaves the rest as it is.

#ifndef MRPLATFORM_H
#define MRPLATFORM_H

#if defined(_WIN32) || defined(NOLF_SDL)
#include <windows.h>        // NOLF_SDL: native/include's stand-in (the types only)
#else
#include <strings.h>
#define _stricmp strcasecmp
#endif
#include <stdint.h>

#ifdef NOLF_NATIVE              // (C names: the 64-bit builds find these by name, native/host)
extern "C" {
#endif

// Every display mode at 16 and 32 bits, 640x480 and up, once each.
typedef void (*PlatModeFn)(uint32_t nWidth, uint32_t nHeight, uint32_t nBitDepth, void* pUser);
void plat_EnumModes(PlatModeFn fn, void* pUser);

// Size the engine's window (RenderStructInit::m_hWnd) for the mode: the
// whole display at that mode for full screen, else a centred window whose
// client area is the mode. *pbWindowed comes back true when the display
// could not be switched. plat_CloseWindow undoes it.
void plat_OpenWindow(void* hWnd, uint32_t nWidth, uint32_t nHeight, bool* pbWindowed);
void plat_CloseWindow(void);

#ifdef NOLF_NATIVE
}
#endif

#endif

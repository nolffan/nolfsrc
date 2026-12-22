// nolfplat_names.cpp -- the Windows API's ...A names, for the engine files
// that declare them themselves rather than taking nolfwin.h's macros: each
// forwards to the plain name.

#include "nolfplat.h"

#undef LoadStringA
#undef FormatMessageA
#undef LoadIconA
#undef LoadCursorA
#undef DefWindowProcA
#undef PeekMessageA
#undef DispatchMessageA
#undef CreateWindowExA
#undef RegisterClassA
#undef GetClassLongA
#undef FindResourceA
#undef GetTempFileNameA

extern "C" int LoadStringA(HINSTANCE h, UINT nID, char* pBuf, int nMax) { return LoadString(h, nID, pBuf, nMax); }

extern "C" DWORD FormatMessageA(DWORD nFlags, LPCVOID pSource, DWORD nId, DWORD nLang, char* pBuf, DWORD nSize,
                                va_list* pArgs)
{
    return FormatMessage(nFlags, pSource, nId, nLang, pBuf, nSize, pArgs);
}

extern "C" HRSRC FindResourceA(HMODULE h, const char* pName, const char* pType) { return FindResource(h, pName, pType); }

extern "C" UINT GetTempFileNameA(LPCSTR pPath, LPCSTR pPrefix, UINT nUnique, char* pOut)
{
    return GetTempFileName(pPath, pPrefix, nUnique, pOut);
}

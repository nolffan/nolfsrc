// bridge_render.cpp -- the device under the renderer (src/modern/render's
// rdev.h and mrplatform.h) for the renderer's core in the 64-bit builds,
// which is among the game's code (bridge.h).

#include "bridge.h"
#include "../../src/modern/render/mrplatform.h"
#include "../../src/modern/render/rdev.h"

// Text to a function of the game's that takes printf's arguments: those are
// 32-bit words somewhere.
static void PrintTo(uint32_t pPrint, const char* pFormat, va_list a)
{
    char* p = (char*)low_malloc(1024);
    vsnprintf(p, 1024, pFormat, a);
    uint32_t* pArgs = (uint32_t*)low_malloc(4);
    *pArgs = (uint32_t)(uintptr_t)p;
    ((void (*)(uint64_t, uint64_t))(uintptr_t)pPrint)(low_String("%s"), (uintptr_t)pArgs);
    low_free(pArgs);
    low_free(p);
}

// The core's, for the device
static uint32_t s_pConsole;
void mr_Print(const char* pFormat, ...)
{
    va_list a;
    va_start(a, pFormat);
    PrintTo(s_pConsole, pFormat, a);
    va_end(a);
}

// (the core has a copy of g_RDCaps: native/emit/rdcaps.cpp)
static uint64_t g_CreateDevice(uint32_t hWnd, uint32_t w, uint32_t h, uint32_t bWindowed, uint32_t nSwap,
                               uint32_t nSamples, uint32_t pCaps, uint32_t pPrint)
{
    s_pConsole = pPrint;
    bool ok = rd_CreateDevice(low_From(hWnd), w, h, (bWindowed & 0xff) != 0, (int)nSwap, (int)nSamples);
    *(RDCaps*)(uintptr_t)pCaps = g_RDCaps;
    return ok;
}

static uint32_t s_pPrint;
static void Print(const char* pFormat, ...)
{
    va_list a;
    va_start(a, pFormat);
    PrintTo(s_pPrint, pFormat, a);
    va_end(a);
}
static uint64_t g_PrintInfo(uint32_t pPrint)
{
    s_pPrint = pPrint;
    rd_PrintInfo(Print);
    return 0;
}

static const Import s_List[] = {
    IMPORT(rd_DestroyDevice), IMPORT(rd_Present), IMPORT(rd_Describe), IMPORT(rd_Enable), IMPORT(rd_Disable),
    IMPORT(rd_CullBack), IMPORT(rd_BlendFunc), IMPORT(rd_AlphaGreater), IMPORT(rd_DepthFunc), IMPORT(rd_DepthMask),
    IMPORT(rd_ColorMask), IMPORT(rd_FogColor), IMPORT(rd_FogRange), IMPORT(rd_Viewport), IMPORT(rd_DepthRange),
    IMPORT(rd_NearDepth), IMPORT(rd_Scissor), IMPORT(rd_PushAttrib), IMPORT(rd_PopAttrib), IMPORT(rd_ActiveTexture),
    IMPORT(rd_TexEnv), IMPORT(rd_TexCombine), IMPORT(rd_GenTexture), IMPORT(rd_DeleteTexture), IMPORT(rd_BindTexture),
    IMPORT(rd_TexImage), IMPORT(rd_TexSubImage), IMPORT(rd_CompressedTexImage), IMPORT(rd_TexFilter),
    IMPORT(rd_TexWrap), IMPORT(rd_TexMaxLevel), IMPORT(rd_TexAniso), IMPORT(rd_MatrixMode), IMPORT(rd_LoadIdentity),
    IMPORT(rd_LoadMatrix), IMPORT(rd_MultMatrix), IMPORT(rd_PushMatrix), IMPORT(rd_PopMatrix), IMPORT(rd_Ortho),
    IMPORT(rd_Begin), IMPORT(rd_End), IMPORT(rd_Color4ub), IMPORT(rd_Color4f), IMPORT(rd_TexCoord2f),
    IMPORT(rd_TexCoord4f), IMPORT(rd_MultiTexCoord2f), IMPORT(rd_Vertex2f), IMPORT(rd_Vertex3f),
    IMPORT(rd_ClearColor), IMPORT(rd_Clear), IMPORT(rd_ReadPixels), IMPORT(plat_EnumModes), IMPORT(plat_OpenWindow),
    IMPORT(plat_CloseWindow),
    IMPORT_RAW(nolf_CreateDevice, g_CreateDevice), IMPORT_RAW(rd_PrintInfo, g_PrintInfo),
    { NULL, NULL }
};

void bridge_Render() { image_AddImports(s_List); }

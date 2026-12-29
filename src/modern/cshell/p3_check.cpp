// p3_check.cpp -- the check boxes and check marks, drawn sharp (MODERN.md,
// M-P3-31). See p3_check.h.

#include "stdafx.h"
#include "ltguimgr.h"
#include "InterfaceResMgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p3_check.h"

#define P3_CHECK_SAMPLES    4           // per pixel, each way
#define P3_CHECK_MAX_PTS    4

// A layer: a frame (the box: its outer edges and thickness), or a stroke
// (a line through up to P3_CHECK_MAX_PTS points, of a width, with flat ends
// and round corners, as the bitmaps' ticks have), in one colour. In the bitmap's pixel units: pixel
// (i, j) covers [i, i+1] x [j, j+1].
struct P3CheckLayer
{
	int     bStroke;
	uint8   r, g, b;
	float   fWidth;                     // the frame's thickness, the stroke's width
	int     nPts;                       // a frame: 2 (top-left, bottom-right)
	float   afPt[P3_CHECK_MAX_PTS][2];
};

struct P3CheckShape
{
	const char          *szName;        // the bitmap's file name, without its folder
	int                 nSize;          // the bitmap's width and height
	int                 nLayers;
	const P3CheckLayer  *pLayers;
};

// The 32x32 bitmaps: the frame from (7,7) to (25,25), 2 pixels thick; the
// tick from its short arm's end down to its point and up past the box's
// top-right corner, black with an orange edge (white with a grey edge on
// the HUD).
#define P3_FRAME32(r,g,b)   { 0, r, g, b, 2.0f, 2, { { 7.0f, 7.0f }, { 25.0f, 25.0f } } }
#define P3_TICK32(r,g,b,w)  { 1, r, g, b, w, 3, { { 11.0f, 13.4f }, { 13.6f, 20.0f }, { 28.6f, 1.8f } } }
#define P3_HUDTICK(r,g,b,w) { 1, r, g, b, w, 3, { { 11.0f, 15.2f }, { 12.8f, 20.8f }, { 28.2f, 2.6f } } }
// The 16x16 bitmaps: the frame from (3,3) to (13,13), 1 pixel thick; the
// tick, black with an olive edge; the cross, red with a tan edge.
#define P3_FRAME16          { 0, 45, 45, 45, 1.0f, 2, { { 3.0f, 3.0f }, { 13.0f, 13.0f } } }
#define P3_TICK16(r,g,b,w)  { 1, r, g, b, w, 3, { { 5.6f, 6.4f }, { 7.5f, 9.3f }, { 13.4f, 1.2f } } }
#define P3_CROSS16A(r,g,b,w) { 1, r, g, b, w, 2, { { 4.4f, 4.4f }, { 12.2f, 11.6f } } }
#define P3_CROSS16B(r,g,b,w) { 1, r, g, b, w, 2, { { 12.6f, 0.6f }, { 4.0f, 14.6f } } }

static const P3CheckLayer s_aCheckOff[] = { P3_FRAME32(35, 35, 35) };
static const P3CheckLayer s_aCheckOn[] =
{
	P3_FRAME32(35, 35, 35),
	P3_TICK32(215, 146, 6, 5.2f),
	P3_TICK32(0, 0, 0, 3.6f),
};
static const P3CheckLayer s_aHUDCheckOff[] = { P3_FRAME32(225, 225, 225) };
static const P3CheckLayer s_aHUDCheckOn[] =
{
	P3_FRAME32(225, 225, 225),
	P3_HUDTICK(160, 160, 160, 4.0f),
	P3_HUDTICK(240, 240, 240, 2.4f),
};
static const P3CheckLayer s_aSmallOff[] = { P3_FRAME16 };
static const P3CheckLayer s_aSmallOn[] =
{
	P3_FRAME16,
	P3_TICK16(172, 190, 88, 3.0f),
	P3_TICK16(0, 0, 0, 1.6f),
};
static const P3CheckLayer s_aSlotLock[] =
{
	P3_FRAME16,
	P3_CROSS16A(192, 168, 78, 3.4f),
	P3_CROSS16B(192, 168, 78, 3.4f),
	P3_CROSS16A(224, 0, 0, 2.0f),
	P3_CROSS16B(224, 0, 0, 2.0f),
};

#define P3_LAYERS(a)        (sizeof(a) / sizeof((a)[0])), (a)

static const P3CheckShape s_aShapes[] =
{
	{ "check-on.pcx",        32, P3_LAYERS(s_aCheckOn) },
	{ "check-off.pcx",       32, P3_LAYERS(s_aCheckOff) },
	{ "HUDcheck-on.pcx",     32, P3_LAYERS(s_aHUDCheckOn) },
	{ "HUDcheck-off.pcx",    32, P3_LAYERS(s_aHUDCheckOff) },
	{ "small_check-on.pcx",  16, P3_LAYERS(s_aSmallOn) },
	{ "small_check-off.pcx", 16, P3_LAYERS(s_aSmallOff) },
	{ "slot_full.pcx",       16, P3_LAYERS(s_aSmallOn) },
	{ "slot_empty.pcx",      16, P3_LAYERS(s_aSmallOff) },
	{ "slot_lock.pcx",       16, P3_LAYERS(s_aSlotLock) },
};
#define P3_SHAPES           (sizeof(s_aShapes) / sizeof(s_aShapes[0]))

static int P3_FindShape(const char *szBitmap)
{
	if (!szBitmap)
		return -1;
	const char *szName = szBitmap;
	for (const char *p = szBitmap; *p; p++)
	{
		if (*p == '\\' || *p == '/')
			szName = p + 1;
	}
	for (int i = 0; i < (int)P3_SHAPES; i++)
	{
		if (stricmp(szName, s_aShapes[i].szName) == 0)
			return i;
	}
	return -1;
}

LTBOOL P3_IsCheck(const char *szBitmap)
{
	return (P3_FindShape(szBitmap) >= 0) ? LTTRUE : LTFALSE;
}

// The layer's coverage of each pixel of an nW x nH box at fScale: drawn by
// GDI at P3_CHECK_SAMPLES times the size, then averaged. Into pCover
// (nW * nH, 0-255); false if GDI could not draw it.
static bool P3_CheckCoverage(const P3CheckLayer &layer, float fScale, int nW, int nH, uint8 *pCover)
{
	const int k = P3_CHECK_SAMPLES;
	const float f = fScale * (float)k;
	int nBigW = nW * k, nBigH = nH * k;

	HDC hDC = CreateCompatibleDC(NULL);
	if (!hDC)
		return false;
	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
	bmi.bmiHeader.biWidth = nBigW;
	bmi.bmiHeader.biHeight = -nBigH;           // top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	void *pBits = NULL;
	HBITMAP hBmp = CreateDIBSection(hDC, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
	if (!hBmp || !pBits)
	{
		if (hBmp)
			DeleteObject(hBmp);
		DeleteDC(hDC);
		return false;
	}
	HGDIOBJ hOldBmp = SelectObject(hDC, hBmp);
	memset(pBits, 0, nBigW * nBigH * 4);

	if (!layer.bStroke)
	{
		// the frame: its outer rectangle, less its inner one
		RECT rcOut, rcIn;
		rcOut.left   = (LONG)(layer.afPt[0][0] * f + 0.5f);
		rcOut.top    = (LONG)(layer.afPt[0][1] * f + 0.5f);
		rcOut.right  = (LONG)(layer.afPt[1][0] * f + 0.5f);
		rcOut.bottom = (LONG)(layer.afPt[1][1] * f + 0.5f);
		LONG nT = (LONG)(layer.fWidth * f + 0.5f);
		if (nT < 1)
			nT = 1;
		rcIn.left   = rcOut.left + nT;
		rcIn.top    = rcOut.top + nT;
		rcIn.right  = rcOut.right - nT;
		rcIn.bottom = rcOut.bottom - nT;
		HBRUSH hWhite = CreateSolidBrush(RGB(255, 255, 255));
		FillRect(hDC, &rcOut, hWhite);
		DeleteObject(hWhite);
		if (rcIn.right > rcIn.left && rcIn.bottom > rcIn.top)
			FillRect(hDC, &rcIn, (HBRUSH)GetStockObject(BLACK_BRUSH));
	}
	else
	{
		POINT aPt[P3_CHECK_MAX_PTS];
		for (int i = 0; i < layer.nPts; i++)
		{
			aPt[i].x = (LONG)(layer.afPt[i][0] * f + 0.5f);
			aPt[i].y = (LONG)(layer.afPt[i][1] * f + 0.5f);
		}
		LOGBRUSH lb;
		lb.lbStyle = BS_SOLID;
		lb.lbColor = RGB(255, 255, 255);
		lb.lbHatch = 0;
		DWORD nPenW = (DWORD)(layer.fWidth * f + 0.5f);
		if (nPenW < 1)
			nPenW = 1;
		HPEN hPen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT | PS_JOIN_ROUND, nPenW, &lb, 0, NULL);
		if (hPen)
		{
			HGDIOBJ hOldPen = SelectObject(hDC, hPen);
			Polyline(hDC, aPt, layer.nPts);
			SelectObject(hDC, hOldPen);
			DeleteObject(hPen);
		}
	}
	GdiFlush();

	const uint32 *pPix = (const uint32*)pBits;
	for (int y = 0; y < nH; y++)
	{
		for (int x = 0; x < nW; x++)
		{
			int nSum = 0;
			for (int sy = 0; sy < k; sy++)
			{
				const uint32 *pRow = pPix + (y * k + sy) * nBigW + x * k;
				for (int sx = 0; sx < k; sx++)
					nSum += (pRow[sx] & 0xFF);
			}
			pCover[y * nW + x] = (uint8)(nSum / (k * k));
		}
	}

	SelectObject(hDC, hOldBmp);
	DeleteObject(hBmp);
	DeleteDC(hDC);
	return true;
}

// A shape made at a scale: its coverage (white on black) and its colours
// (on black, at that coverage).
struct P3CheckMade
{
	int         nShape;
	float       fScale;
	HSURFACE    hCover;
	HSURFACE    hColour;
};

#define P3_CHECK_CACHE      24
static P3CheckMade s_aMade[P3_CHECK_CACHE];
static int s_nMade = 0;

static void P3_CheckFreeAll()
{
	for (int i = 0; i < s_nMade; i++)
	{
		if (s_aMade[i].hCover)
			g_pLTClient->DeleteSurface(s_aMade[i].hCover);
		if (s_aMade[i].hColour)
			g_pLTClient->DeleteSurface(s_aMade[i].hColour);
	}
	s_nMade = 0;
}

static const P3CheckMade *P3_CheckMake(const char *szBitmap, float fScale)
{
	int nShape = P3_FindShape(szBitmap);
	if (nShape < 0 || fScale <= 0.0f)
		return NULL;
	int i;
	for (i = 0; i < s_nMade; i++)
	{
		if (s_aMade[i].nShape == nShape && s_aMade[i].fScale == fScale)
			return &s_aMade[i];
	}
	if (s_nMade >= P3_CHECK_CACHE)
		P3_CheckFreeAll();      // the scales changed many times: start again

	const P3CheckShape &shape = s_aShapes[nShape];
	int nW = (int)((float)shape.nSize * fScale + 0.5f);
	if (nW < 1)
		nW = 1;
	int nH = nW;
	int nPix = nW * nH;

	uint8 *pCover = new uint8[nPix];
	int *pA = new int[nPix];
	int *pR = new int[nPix];
	int *pG = new int[nPix];
	int *pB = new int[nPix];
	if (!pCover || !pA || !pR || !pG || !pB)
	{
		delete [] pCover; delete [] pA; delete [] pR; delete [] pG; delete [] pB;
		return NULL;
	}
	memset(pA, 0, nPix * sizeof(int));
	memset(pR, 0, nPix * sizeof(int));
	memset(pG, 0, nPix * sizeof(int));
	memset(pB, 0, nPix * sizeof(int));

	// each layer over the ones before it, with its colour at its coverage
	for (int l = 0; l < shape.nLayers; l++)
	{
		const P3CheckLayer &layer = shape.pLayers[l];
		if (!P3_CheckCoverage(layer, fScale, nW, nH, pCover))
			continue;
		for (int p = 0; p < nPix; p++)
		{
			int c = pCover[p];
			if (!c)
				continue;
			pA[p] = c + pA[p] * (255 - c) / 255;
			pR[p] = layer.r * c / 255 + pR[p] * (255 - c) / 255;
			pG[p] = layer.g * c / 255 + pG[p] * (255 - c) / 255;
			pB[p] = layer.b * c / 255 + pB[p] * (255 - c) / 255;
		}
	}

	HSURFACE hCover = g_pLTClient->CreateSurface(nW, nH);
	HSURFACE hColour = g_pLTClient->CreateSurface(nW, nH);
	if (hCover && hColour)
	{
		LTRect rcAll(0, 0, nW, nH);
		g_pLTClient->FillRect(hCover, &rcAll, SETRGB(0, 0, 0));
		g_pLTClient->FillRect(hColour, &rcAll, SETRGB(0, 0, 0));
		for (int y = 0; y < nH; y++)
		{
			for (int x = 0; x < nW; x++)
			{
				int p = y * nW + x;
				if (pA[p])
					g_pLTClient->SetPixel(hCover, x, y, SETRGB(pA[p], pA[p], pA[p]));
				if (pR[p] || pG[p] || pB[p])
					g_pLTClient->SetPixel(hColour, x, y, SETRGB(pR[p], pG[p], pB[p]));
			}
		}
	}
	delete [] pCover; delete [] pA; delete [] pR; delete [] pG; delete [] pB;
	if (!hCover || !hColour)
	{
		if (hCover)
			g_pLTClient->DeleteSurface(hCover);
		if (hColour)
			g_pLTClient->DeleteSurface(hColour);
		return NULL;
	}

	P3CheckMade &made = s_aMade[s_nMade++];
	made.nShape = nShape;
	made.fScale = fScale;
	made.hCover = hCover;
	made.hColour = hColour;
	return &made;
}

LTBOOL P3_CheckDraw(HSURFACE hDest, const char *szBitmap, int x, int y, float fScale)
{
	if (!hDest)
		return LTFALSE;
	const P3CheckMade *pMade = P3_CheckMake(szBitmap, fScale);
	if (!pMade)
		return LTFALSE;

	// As the fonts and the menus' arrows draw: the coverage is taken out of
	// what is under it, and the colours are added in its place. The blend
	// modes act only on a blit to the screen; elsewhere the colours are
	// drawn with black as the transparent colour.
	if (hDest == g_pLTClient->GetScreenSurface())
	{
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_MASK);
		g_pLTClient->DrawSurfaceToSurface(hDest, pMade->hCover, LTNULL, x, y);
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_ADD);
		g_pLTClient->SetOptimized2DColor(SETRGB(255, 255, 255));
		g_pLTClient->DrawSurfaceToSurface(hDest, pMade->hColour, LTNULL, x, y);
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_ALPHA);
	}
	else
		g_pLTClient->DrawSurfaceToSurfaceTransparent(hDest, pMade->hColour, LTNULL, x, y, SETRGB(0, 0, 0));
	return LTTRUE;
}

HSURFACE P3_CheckSurface(const char *szBitmap, float fScale)
{
	const P3CheckMade *pMade = P3_CheckMake(szBitmap, fScale);
	return pMade ? pMade->hColour : LTNULL;
}

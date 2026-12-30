// p3_shapes.cpp -- small interface bitmaps of plain shapes (check boxes,
// check marks, scroll arrows), drawn sharp (MODERN.md, M-P3-31, M-P3-33).
// See p3_shapes.h.

#include "stdafx.h"
#include "ltguimgr.h"
#include "InterfaceResMgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p3_shapes.h"

#define P3_CHECK_SAMPLES    4           // per pixel, each way
#define P3_CHECK_MAX_PTS    10

// A layer: a frame (the box: its outer edges and thickness), a stroke (a
// line through up to P3_CHECK_MAX_PTS points, of a width, with flat ends
// and round corners, as the bitmaps' ticks have), or a polygon (filled), in
// one colour. In the bitmap's pixel units: pixel (i, j) covers
// [i, i+1] x [j, j+1].
enum { P3_LAYER_FRAME, P3_LAYER_STROKE, P3_LAYER_POLY };
struct P3CheckLayer
{
	int     nType;
	uint8   r, g, b;
	float   fWidth;                     // the frame's thickness, the stroke's width (a polygon: 0)
	int     nPts;                       // a frame: 2 (top-left, bottom-right)
	float   afPt[P3_CHECK_MAX_PTS][2];
};

struct P3CheckShape
{
	const char          *szName;        // the bitmap's file name, without its folder
	int                 nW, nH;         // the bitmap's width and height
	int                 nLayers;        // 0: an empty bitmap (a disabled arrow)
	const P3CheckLayer  *pLayers;
};

// The 32x32 bitmaps: the frame from (7,7) to (25,25), 2 pixels thick; the
// tick from its short arm's end down to its point and up past the box's
// top-right corner, black with an orange edge (white with a grey edge on
// the HUD).
#define P3_FRAME32(r,g,b)   { P3_LAYER_FRAME, r, g, b, 2.0f, 2, { { 7.0f, 7.0f }, { 25.0f, 25.0f } } }
#define P3_TICK32(r,g,b,w)  { P3_LAYER_STROKE, r, g, b, w, 3, { { 11.0f, 13.4f }, { 13.6f, 20.0f }, { 28.6f, 1.8f } } }
#define P3_HUDTICK(r,g,b,w) { P3_LAYER_STROKE, r, g, b, w, 3, { { 11.0f, 15.2f }, { 12.8f, 20.8f }, { 28.2f, 2.6f } } }
// The 16x16 bitmaps: the frame from (3,3) to (13,13), 1 pixel thick; the
// tick, black with an olive edge; the cross, red with a tan edge.
#define P3_FRAME16          { P3_LAYER_FRAME, 45, 45, 45, 1.0f, 2, { { 3.0f, 3.0f }, { 13.0f, 13.0f } } }
#define P3_TICK16(r,g,b,w)  { P3_LAYER_STROKE, r, g, b, w, 3, { { 5.6f, 6.4f }, { 7.5f, 9.3f }, { 13.4f, 1.2f } } }
#define P3_CROSS16A(r,g,b,w) { P3_LAYER_STROKE, r, g, b, w, 2, { { 4.4f, 4.4f }, { 12.2f, 11.6f } } }
#define P3_CROSS16B(r,g,b,w) { P3_LAYER_STROKE, r, g, b, w, 2, { { 12.6f, 0.6f }, { 4.0f, 14.6f } } }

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

// The scroll arrows: a page's (24x24: a head 24 wide and 12 high over a
// shaft 12 wide) and a list's (18x24: a head 16 wide over a shaft 8 wide),
// black, white when highlighted; their disabled bitmaps are empty.
#define P3_ARROWUP(c)   { P3_LAYER_POLY, c, c, c, 0.0f, 7, { { 12.0f, 0.0f }, { 24.0f, 12.0f }, { 18.0f, 12.0f }, \
						  { 18.0f, 24.0f }, { 6.0f, 24.0f }, { 6.0f, 12.0f }, { 0.0f, 12.0f } } }
#define P3_ARROWDN(c)   { P3_LAYER_POLY, c, c, c, 0.0f, 7, { { 6.0f, 0.0f }, { 18.0f, 0.0f }, { 18.0f, 12.0f }, \
						  { 24.0f, 12.0f }, { 12.0f, 24.0f }, { 0.0f, 12.0f }, { 6.0f, 12.0f } } }
#define P3_LISTUP(c)    { P3_LAYER_POLY, c, c, c, 0.0f, 9, { { 9.0f, 2.0f }, { 17.0f, 10.0f }, { 17.0f, 11.0f }, \
						  { 13.0f, 11.0f }, { 13.0f, 23.0f }, { 5.0f, 23.0f }, { 5.0f, 11.0f }, { 1.0f, 11.0f }, { 1.0f, 10.0f } } }
#define P3_LISTDN(c)    { P3_LAYER_POLY, c, c, c, 0.0f, 9, { { 5.0f, 1.0f }, { 13.0f, 1.0f }, { 13.0f, 13.0f }, \
						  { 17.0f, 13.0f }, { 17.0f, 14.0f }, { 9.0f, 22.0f }, { 1.0f, 14.0f }, { 1.0f, 13.0f }, { 5.0f, 13.0f } } }
static const P3CheckLayer s_aArrowUp[]  = { P3_ARROWUP(0) };
static const P3CheckLayer s_aArrowUpH[] = { P3_ARROWUP(255) };
static const P3CheckLayer s_aArrowDn[]  = { P3_ARROWDN(0) };
static const P3CheckLayer s_aArrowDnH[] = { P3_ARROWDN(255) };
static const P3CheckLayer s_aListUp[]   = { P3_LISTUP(0) };
static const P3CheckLayer s_aListUpH[]  = { P3_LISTUP(255) };
static const P3CheckLayer s_aListDn[]   = { P3_LISTDN(0) };
static const P3CheckLayer s_aListDnH[]  = { P3_LISTDN(255) };

// The sliders' arrows (20x15): a wedge with a flat back, filled green
// (yellow when highlighted, grey when disabled), in a black line (dark
// olive when highlighted or disabled) with an orange edge along its two
// slanted sides and a blunt tip.
#define P3_SLIDER_EDGE_R    { P3_LAYER_POLY, 227, 143, 71, 0.0f, 6, { { 1.0f, 0.48f }, { 2.5f, 0.28f }, { 20.0f, 6.65f }, \
							  { 20.0f, 8.35f }, { 2.5f, 14.72f }, { 1.0f, 14.52f } } }
#define P3_SLIDER_LINE_R(r,g,b) { P3_LAYER_POLY, r, g, b, 0.0f, 4, { { 1.0f, 0.48f }, { 19.0f, 7.04f }, { 19.0f, 7.96f }, \
							  { 1.0f, 14.52f } } }
#define P3_SLIDER_FILL_R(r,g,b) { P3_LAYER_POLY, r, g, b, 0.0f, 3, { { 2.0f, 2.34f }, { 16.18f, 7.5f }, { 2.0f, 12.66f } } }
#define P3_SLIDER_EDGE_L    { P3_LAYER_POLY, 227, 143, 71, 0.0f, 6, { { 19.0f, 0.48f }, { 17.5f, 0.28f }, { 0.0f, 6.65f }, \
							  { 0.0f, 8.35f }, { 17.5f, 14.72f }, { 19.0f, 14.52f } } }
#define P3_SLIDER_LINE_L(r,g,b) { P3_LAYER_POLY, r, g, b, 0.0f, 4, { { 19.0f, 0.48f }, { 1.0f, 7.04f }, { 1.0f, 7.96f }, \
							  { 19.0f, 14.52f } } }
#define P3_SLIDER_FILL_L(r,g,b) { P3_LAYER_POLY, r, g, b, 0.0f, 3, { { 18.0f, 2.34f }, { 3.82f, 7.5f }, { 18.0f, 12.66f } } }
static const P3CheckLayer s_aSliderL[]  = { P3_SLIDER_EDGE_L, P3_SLIDER_LINE_L(0, 0, 0),   P3_SLIDER_FILL_L(188, 207, 103) };
static const P3CheckLayer s_aSliderLH[] = { P3_SLIDER_EDGE_L, P3_SLIDER_LINE_L(48, 47, 0), P3_SLIDER_FILL_L(255, 252, 0) };
static const P3CheckLayer s_aSliderLD[] = { P3_SLIDER_EDGE_L, P3_SLIDER_LINE_L(48, 47, 0), P3_SLIDER_FILL_L(128, 128, 128) };
static const P3CheckLayer s_aSliderR[]  = { P3_SLIDER_EDGE_R, P3_SLIDER_LINE_R(0, 0, 0),   P3_SLIDER_FILL_R(188, 207, 103) };
static const P3CheckLayer s_aSliderRH[] = { P3_SLIDER_EDGE_R, P3_SLIDER_LINE_R(48, 47, 0), P3_SLIDER_FILL_R(255, 252, 0) };
static const P3CheckLayer s_aSliderRD[] = { P3_SLIDER_EDGE_R, P3_SLIDER_LINE_R(48, 47, 0), P3_SLIDER_FILL_R(128, 128, 128) };

#define P3_LAYERS(a)        (sizeof(a) / sizeof((a)[0])), (a)

static const P3CheckShape s_aShapes[] =
{
	{ "check-on.pcx",        32, 32, P3_LAYERS(s_aCheckOn) },
	{ "check-off.pcx",       32, 32, P3_LAYERS(s_aCheckOff) },
	{ "HUDcheck-on.pcx",     32, 32, P3_LAYERS(s_aHUDCheckOn) },
	{ "HUDcheck-off.pcx",    32, 32, P3_LAYERS(s_aHUDCheckOff) },
	{ "small_check-on.pcx",  16, 16, P3_LAYERS(s_aSmallOn) },
	{ "small_check-off.pcx", 16, 16, P3_LAYERS(s_aSmallOff) },
	{ "slot_full.pcx",       16, 16, P3_LAYERS(s_aSmallOn) },
	{ "slot_empty.pcx",      16, 16, P3_LAYERS(s_aSmallOff) },
	{ "slot_lock.pcx",       16, 16, P3_LAYERS(s_aSlotLock) },
	{ "ArrowUp.pcx",         24, 24, P3_LAYERS(s_aArrowUp) },
	{ "ArrowUpH.pcx",        24, 24, P3_LAYERS(s_aArrowUpH) },
	{ "ArrowUpD.pcx",        24, 24, 0, NULL },
	{ "ArrowDn.pcx",         24, 24, P3_LAYERS(s_aArrowDn) },
	{ "ArrowDnH.pcx",        24, 24, P3_LAYERS(s_aArrowDnH) },
	{ "ArrowDnD.pcx",        24, 24, 0, NULL },
	{ "ListArrowUp.pcx",     18, 24, P3_LAYERS(s_aListUp) },
	{ "ListArrowUpH.pcx",    18, 24, P3_LAYERS(s_aListUpH) },
	{ "ListArrowUpD.pcx",    18, 24, 0, NULL },
	{ "ListArrowDn.pcx",     18, 24, P3_LAYERS(s_aListDn) },
	{ "ListArrowDnH.pcx",    18, 24, P3_LAYERS(s_aListDnH) },
	{ "ListArrowDnD.pcx",    18, 24, 0, NULL },
	{ "slider_left.pcx",     20, 15, P3_LAYERS(s_aSliderL) },
	{ "slider_left_h.pcx",   20, 15, P3_LAYERS(s_aSliderLH) },
	{ "slider_left_d.pcx",   20, 15, P3_LAYERS(s_aSliderLD) },
	{ "slider_right.pcx",    20, 15, P3_LAYERS(s_aSliderR) },
	{ "slider_right_h.pcx",  20, 15, P3_LAYERS(s_aSliderRH) },
	{ "slider_right_d.pcx",  20, 15, P3_LAYERS(s_aSliderRD) },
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

	if (layer.nType == P3_LAYER_FRAME)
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
	else if (layer.nType == P3_LAYER_POLY)
	{
		POINT aPt[P3_CHECK_MAX_PTS];
		for (int i = 0; i < layer.nPts; i++)
		{
			aPt[i].x = (LONG)(layer.afPt[i][0] * f + 0.5f);
			aPt[i].y = (LONG)(layer.afPt[i][1] * f + 0.5f);
		}
		HBRUSH hWhite = CreateSolidBrush(RGB(255, 255, 255));
		HGDIOBJ hOldBrush = SelectObject(hDC, hWhite);
		HGDIOBJ hOldPen = SelectObject(hDC, GetStockObject(NULL_PEN));
		SetPolyFillMode(hDC, WINDING);
		Polygon(hDC, aPt, layer.nPts);
		SelectObject(hDC, hOldPen);
		SelectObject(hDC, hOldBrush);
		DeleteObject(hWhite);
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

#define P3_CHECK_CACHE      48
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
	int nW = (int)((float)shape.nW * fScale + 0.5f);
	int nH = (int)((float)shape.nH * fScale + 0.5f);
	if (nW < 1)
		nW = 1;
	if (nH < 1)
		nH = 1;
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

LTBOOL P3_ShapeDraw(HSURFACE hDest, const char *szBitmap, int x, int y, float fScale)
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

HSURFACE P3_ShapeSurface(const char *szBitmap, float fScale)
{
	const P3CheckMade *pMade = P3_CheckMake(szBitmap, fScale);
	return pMade ? pMade->hColour : LTNULL;
}

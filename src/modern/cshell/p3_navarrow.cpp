// p3_navarrow.cpp -- the menus' Back and Continue arrows (MODERN.md,
// M-P3-29). See p3_navarrow.h.

#include "stdafx.h"
#include "ltguimgr.h"
#include "InterfaceResMgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p3_navarrow.h"

// The retail bitmap's size (INTERFACE\BackArrow.pcx; NextArrow.pcx is the
// same arrow, mirrored), and the outline of the arrow in it, traced from
// its pixels: the tip, the upper barb, the notch above the shaft, the
// shaft's two far corners, the notch below it, the lower barb.
#define P3_NAV_W            61
#define P3_NAV_H            51
#define P3_NAV_SAMPLES      4           // per pixel, each way
#define P3_NAV_POINTS       7

static const float s_afOutline[P3_NAV_POINTS][2] =
{
	{  2.0f, 24.5f },
	{ 17.5f,  4.0f },
	{ 18.5f, 17.0f },
	{ 57.0f,  6.0f },
	{ 54.0f, 44.0f },
	{ 20.5f, 32.5f },
	{ 20.5f, 46.0f },
};

// The coverage masks, white on black, at the scale they were made for:
// [Back, Continue][opaque, half]
static HSURFACE s_ahMask[2][2];
static float s_fMaskScale = 0.0f;

// The arrow's coverage of each pixel of a box nW x nH at fScale: the
// polygon filled by GDI at P3_NAV_SAMPLES times the size, then averaged.
// Into pCover (nW * nH); false if GDI could not draw it.
static bool P3_NavCoverage(LTBOOL bNext, float fScale, int nW, int nH, uint8 *pCover)
{
	const int k = P3_NAV_SAMPLES;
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

	POINT aPt[P3_NAV_POINTS];
	int i;
	for (i = 0; i < P3_NAV_POINTS; i++)
	{
		float x = s_afOutline[i][0];
		if (bNext)
			x = (float)P3_NAV_W - x;
		aPt[i].x = (LONG)(x * fScale * (float)k + 0.5f);
		aPt[i].y = (LONG)(s_afOutline[i][1] * fScale * (float)k + 0.5f);
	}
	HBRUSH hBrush = CreateSolidBrush(RGB(255, 255, 255));
	HGDIOBJ hOldBrush = SelectObject(hDC, hBrush);
	HGDIOBJ hOldPen = SelectObject(hDC, GetStockObject(NULL_PEN));
	SetPolyFillMode(hDC, WINDING);
	Polygon(hDC, aPt, P3_NAV_POINTS);
	GdiFlush();
	SelectObject(hDC, hOldPen);
	SelectObject(hDC, hOldBrush);
	DeleteObject(hBrush);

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

static void P3_NavFreeMasks()
{
	for (int d = 0; d < 2; d++)
	{
		for (int a = 0; a < 2; a++)
		{
			if (s_ahMask[d][a])
				g_pLTClient->DeleteSurface(s_ahMask[d][a]);
			s_ahMask[d][a] = LTNULL;
		}
	}
}

// The masks for the menu scale, made again when it changes.
static void P3_NavMakeMasks()
{
	float fScale = P3_MenuScale();
	if (fScale == s_fMaskScale)
		return;
	P3_NavFreeMasks();
	s_fMaskScale = fScale;

	int nW = (int)((float)P3_NAV_W * fScale) + 2;
	int nH = (int)((float)P3_NAV_H * fScale) + 2;
	uint8 *pCover = new uint8[nW * nH];
	if (!pCover)
		return;
	for (int d = 0; d < 2; d++)
	{
		if (!P3_NavCoverage(d ? LTTRUE : LTFALSE, fScale, nW, nH, pCover))
			continue;
		for (int a = 0; a < 2; a++)
		{
			HSURFACE hMask = g_pLTClient->CreateSurface(nW, nH);
			if (!hMask)
				continue;
			LTRect rcAll(0, 0, nW, nH);
			g_pLTClient->FillRect(hMask, &rcAll, SETRGB(0, 0, 0));
			for (int y = 0; y < nH; y++)
			{
				for (int x = 0; x < nW; x++)
				{
					int v = pCover[y * nW + x];
					if (a)
						v = (v + 1) / 2;     // the sprite's half-transparent white
					if (v)
						g_pLTClient->SetPixel(hMask, x, y, SETRGB(v, v, v));
				}
			}
			s_ahMask[d][a] = hMask;
		}
	}
	delete [] pCover;
}

LTRect P3_NavArrowBox(LTIntPt pos)
{
	return LTRect(pos.x, pos.y, pos.x + P3_NAV_W, pos.y + P3_NAV_H);
}

void P3_NavArrowDraw(HSURFACE hDest, LTBOOL bNext, LTIntPt pos, LTBOOL bSelected)
{
	if (!hDest)
		return;
	P3_NavMakeMasks();
	HSURFACE hMask = s_ahMask[bNext ? 1 : 0][bSelected ? 0 : 1];
	if (!hMask)
		return;

	// As the fonts draw (ltguifont.cpp): the mask takes the coverage out of
	// what is under it, and white is added in its place. The blend modes
	// act only on a blit to the screen.
	int x = P3_MenuX(pos.x), y = P3_MenuY(pos.y);
	LTBOOL bScreen = (hDest == g_pLTClient->GetScreenSurface());
	if (bScreen)
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_MASK);
	g_pLTClient->DrawSurfaceToSurface(hDest, hMask, LTNULL, x, y);
	if (bScreen)
	{
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_ADD);
		g_pLTClient->SetOptimized2DColor(SETRGB(255, 255, 255));
		g_pLTClient->DrawSurfaceToSurface(hDest, hMask, LTNULL, x, y);
		g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_ALPHA);
	}
}

LTBOOL P3_PointOnNav(CLTGUICtrl *pCtrl, LTIntPt pos, int x, int y)
{
	if (!pCtrl)
		return LTFALSE;
	if (P3_PointOnCtrl(pCtrl, x, y))
		return LTTRUE;

	// One box over the arrow and the text: the arrow's, grown to the text's
	x += g_pInterfaceResMgr->GetXOffset();
	y += g_pInterfaceResMgr->GetYOffset();
	LTRect rc = P3_MenuRect(P3_NavArrowBox(pos));
	LTIntPt text = pCtrl->GetPos();
	int nLeft = P3_MenuX(text.x), nTop = P3_MenuY(text.y);
	int nRight = nLeft + pCtrl->GetWidth(), nBottom = nTop + pCtrl->GetHeight();
	if (nLeft < rc.left) rc.left = nLeft;
	if (nTop < rc.top) rc.top = nTop;
	if (nRight > rc.right) rc.right = nRight;
	if (nBottom > rc.bottom) rc.bottom = nBottom;
	return (x >= rc.left && x <= rc.right && y >= rc.top && y <= rc.bottom);
}

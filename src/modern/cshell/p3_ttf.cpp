// p3_ttf.cpp -- the menus' text from TrueType fonts (MODERN.md, M-P3-24,
// M-P3-25). See p3_ttf.h.

#include "stdafx.h"
#include <stdio.h>
#include "VarTrack.h"
#include "ltguimgr.h"
#include "iltstream.h"
#include "cshell/p2_log.h"
#include "cshell/p3_ui.h"
#include "cshell/p3_ttf.h"

#define P3_TTF_SHEET_WIDTH  2048        // within every renderer's texture size
#define P3_TTF_PAD          2           // black columns and rows around a glyph
#define P3_TTF_FIRST        33          // '!' .. '~', the bitmap fonts' characters
#define P3_TTF_COUNT        94
#define P3_TTF_MAX_SIZE     (16 * 1024 * 1024)

#ifndef ANTIALIASED_QUALITY
#define ANTIALIASED_QUALITY 4
#endif

typedef HANDLE (WINAPI *P3AddFontMemResourceEx_t)(PVOID, DWORD, PVOID, DWORD *);

// The faces, as the retail images have three: the menu face (medium,
// large: a heavy grotesque with square counters), the title face (title: a
// condensed heavy grotesque) and the monospaced face (small, help, the
// console); the message font's face (a plain grotesque) and the chooser
// font's (a bold serif). Each is read from nolfsrc.rez and added for this process only,
// from memory; its face name is read from the file.
enum { P3_FACE_MENU, P3_FACE_TITLE, P3_FACE_MONO, P3_FACE_SANS, P3_FACE_SERIF, P3_TTF_FACES };
#define P3_TTF_DIR          "INTERFACE\\FONTS\\TTF\\"
static const char *s_aszFile[P3_TTF_FACES] =
{
	P3_TTF_DIR "AdLib.ttf", P3_TTF_DIR "Anton-Regular.ttf", P3_TTF_DIR "NotoSansMono-Regular.ttf",
	P3_TTF_DIR "LiberationSans-Bold.ttf", P3_TTF_DIR "LiberationSerif-Bold.ttf"
};
static char s_aszFace[P3_TTF_FACES][LF_FACESIZE];
static float s_afCap[P3_TTF_FACES];     // capital height over the em (0: not measured)
static int s_anLoaded[P3_TTF_FACES] = { -1, -1, -1, -1, -1 };

// Each retail font's image (P3_TTF_SMALL ... P3_TTF_HUD): its height, the height
// of its capitals and the row of its baseline, in pixels at scale 1, as the
// retail images (INTERFACE\FONTS\font_*.pcx) have them; and its face.
struct P3TTFRetail
{
	float fCell, fCap, fBase;
	int   nFace;
	int   nWeight;
};
static const P3TTFRetail s_aRetail[P3_TTF_FONTS] =
{
	{ 14.0f,  7.0f, 10.0f, P3_FACE_MONO,  FW_BOLD   },    // small,  font_small_0.pcx
	{ 20.0f, 11.5f, 15.0f, P3_FACE_MENU,  FW_NORMAL },    // medium, font_med_0.pcx
	{ 28.0f, 15.5f, 20.5f, P3_FACE_MENU,  FW_NORMAL },    // large,  font_large_0.pcx
	{ 14.0f,  7.0f, 10.0f, P3_FACE_MONO,  FW_BOLD   },    // help,   font_help.pcx (the small font's image)
	{ 32.0f, 22.5f, 27.0f, P3_FACE_TITLE, FW_NORMAL },    // title,  font_title.pcx
	{ 19.0f, 10.5f, 14.5f, P3_FACE_SANS,  FW_BOLD   },    // message, MsgFontFore.pcx
	{ 16.0f,  8.0f, 10.0f, P3_FACE_SERIF, FW_BOLD   },    // chooser, HUD_chooser.pcx
	{ 31.0f, 17.0f, 24.0f, P3_FACE_SANS,  FW_BOLD   },    // HUD numbers, NumberFontFore.pcx (the digits' height)
};

// A face's glyphs fitted into a cell: the em (CreateFont's negative height),
// the width (CreateFont's width; 0 for the face's own), the baseline's row.
struct P3TTFCell
{
	int nCell;
	int nEm;
	int nWidth;
	int nBase;
	int nWeight;
	int nSample;	// P3_TTF_Sample()'s width
};

VarTrack g_vtP3TrueTypeFonts;

static uint32 P3_TTF_BE(const uint8 *p, int n)
{
	uint32 v = 0;
	while (n--)
		v = (v << 8) | *p++;
	return v;
}

// The family name (name ID 1) in a TrueType font's name table, as ANSI:
// the Windows (Unicode) record first, else the Macintosh (Roman) one.
static bool P3_TTF_FamilyName(const uint8 *pData, uint32 nSize, char *szFace, int nFace)
{
	bool bOK = false;
	if (nSize <= 12)
		return false;
	uint32 nTables = P3_TTF_BE(pData + 4, 2);
	for (uint32 t = 0; t < nTables && 12 + 16 * (t + 1) <= nSize && !bOK; t++)
	{
		const uint8 *pRec = pData + 12 + 16 * t;
		if (memcmp(pRec, "name", 4) != 0)
			continue;
		uint32 nOff = P3_TTF_BE(pRec + 8, 4), nLen = P3_TTF_BE(pRec + 12, 4);
		if (nOff + 6 > nSize || nOff + nLen > nSize || nOff + nLen < nOff)
			break;
		const uint8 *pName = pData + nOff;
		uint32 nCount = P3_TTF_BE(pName + 2, 2), nStrings = nOff + P3_TTF_BE(pName + 4, 2);
		for (int nPass = 0; nPass < 2 && !bOK; nPass++)
		{
			for (uint32 r = 0; r < nCount && nOff + 6 + 12 * (r + 1) <= nSize; r++)
			{
				const uint8 *pN = pName + 6 + 12 * r;
				uint32 nPlatform = P3_TTF_BE(pN, 2), nID = P3_TTF_BE(pN + 6, 2);
				uint32 nSLen = P3_TTF_BE(pN + 8, 2), nSOff = nStrings + P3_TTF_BE(pN + 10, 2);
				if (nID != 1 || nPlatform != (nPass ? 1u : 3u) || nSOff + nSLen > nSize)
					continue;
				int n = 0;
				if (nPlatform == 3)	// UTF-16BE; a face name outside Latin-1 is not used
				{
					for (uint32 c = 0; c + 1 < nSLen && n < nFace - 1; c += 2)
					{
						uint32 ch = P3_TTF_BE(pData + nSOff + c, 2);
						szFace[n++] = ch < 256 ? (char)ch : '?';
					}
				}
				else
				{
					for (uint32 c = 0; c < nSLen && n < nFace - 1; c++)
						szFace[n++] = (char)pData[nSOff + c];
				}
				szFace[n] = '\0';
				bOK = n > 0 && !strchr(szFace, '?');
				if (bOK)
					break;
			}
		}
	}
	return bOK;
}

// A file read whole, through the engine's file functions (the .rez
// archives, and the resource directories). NULL when there is none;
// delete [] it.
static uint8 *P3_TTF_Read(const char *szFile, uint32 *pnSize)
{
	uint8 *pData = NULL;
	*pnSize = 0;
	ILTStream *pStream = NULL;
	if (g_pLTClient->OpenFile((char*)szFile, &pStream) != LT_OK || !pStream)
		return NULL;
	unsigned long nSize = 0;
	if (pStream->GetLen(&nSize) == LT_OK && nSize > 12 && nSize < P3_TTF_MAX_SIZE)
	{
		pData = new uint8[nSize];
		if (pData && pStream->Read(pData, nSize) == LT_OK && pStream->ErrorStatus() == LT_OK)
			*pnSize = (uint32)nSize;
	}
	pStream->Release();
	if (!*pnSize)
	{
		delete [] pData;
		pData = NULL;
	}
	return pData;
}

// A font file added for this process only, from memory; its face name into
// szFace. Windows keeps its own copy of the data.
static bool P3_TTF_Add(const char *szFile, char *szFace)
{
	static P3AddFontMemResourceEx_t s_pAdd = NULL;
	static bool s_bLooked = false;
	if (!s_bLooked)
	{
		s_bLooked = true;
		HMODULE hGdi = GetModuleHandleA("gdi32.dll");
		s_pAdd = hGdi ? (P3AddFontMemResourceEx_t)GetProcAddress(hGdi, "AddFontMemResourceEx") : NULL;
	}
	if (!s_pAdd)
		return false;

	uint32 nSize = 0;
	uint8 *pData = P3_TTF_Read(szFile, &nSize);
	if (!pData)
		return false;
	char szName[LF_FACESIZE];
	DWORD nFonts = 0;
	bool bOK = P3_TTF_FamilyName(pData, nSize, szName, sizeof(szName)) &&
			   s_pAdd(pData, nSize, NULL, &nFonts) != NULL && nFonts > 0;
	delete [] pData;
	if (bOK)
		strcpy(szFace, szName);
	return bOK;
}

// To the console and modern.log
static void P3_TTF_Note(const char *szFormat, const char *a, const char *b)
{
	char szLine[512];
	_snprintf(szLine, sizeof(szLine), szFormat, a, b);
	szLine[sizeof(szLine) - 1] = '\0';
	g_pLTClient->CPrint("%s", szLine);
	ModernLog("%s", szLine);
}

static bool P3_TTF_Wanted()
{
	if (!g_vtP3TrueTypeFonts.IsInitted())
		g_vtP3TrueTypeFonts.Init(g_pLTClient, "TrueTypeFonts", LTNULL, 1.0f);
	return g_vtP3TrueTypeFonts.GetFloat(1.0f) != 0.0f;
}

static int P3_TTF_Load(int nFace)
{
	if (s_anLoaded[nFace] >= 0)
		return s_anLoaded[nFace];
	s_anLoaded[nFace] = 0;

	if (P3_TTF_Add(s_aszFile[nFace], s_aszFace[nFace]))
	{
		s_anLoaded[nFace] = 1;
		P3_TTF_Note("TrueTypeFonts: %s (%s)", s_aszFace[nFace], s_aszFile[nFace]);
	}
	else
		P3_TTF_Note("TrueTypeFonts: could not load %s; the bitmap fonts are used instead%s", s_aszFile[nFace], "");
	return s_anLoaded[nFace];
}

int P3_TTF_Enabled()
{
	return P3_TTF_Wanted() && P3_TTF_Load(P3_FACE_MENU) && P3_TTF_Load(P3_FACE_TITLE);
}

// Menu text as the game has it: mostly lower case, some capitals, digits
const char *P3_TTF_Sample()
{
	return "Intelligence gallery Select mission Continue game Multiplayer "
		   "Performance Superspy Quick weapon switch Back 0123456789";
}

static HFONT P3_TTF_CreateFont(int nFace, int nHeight, int nWidth, int nWeight)
{
	return CreateFontA(nHeight, nWidth, 0, 0, nWeight, FALSE, FALSE, FALSE, ANSI_CHARSET,
					   OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
					   DEFAULT_PITCH | FF_DONTCARE, s_aszFace[nFace]);
}

// The ink of a glyph at the DC's font: its top above the baseline and its
// bottom below it, in pixels. False when the glyph has no outline.
static bool P3_TTF_Ink(HDC hDC, int nChar, int *pnTop, int *pnBottom)
{
	static const MAT2 mIdentity = { {0, 1}, {0, 0}, {0, 0}, {0, 1} };
	GLYPHMETRICS gm;
	if (GetGlyphOutlineA(hDC, (UINT)nChar, GGO_METRICS, &gm, 0, NULL, &mIdentity) == GDI_ERROR || !gm.gmBlackBoxY)
		return false;
	*pnTop = gm.gmptGlyphOrigin.y;
	*pnBottom = (int)gm.gmBlackBoxY - gm.gmptGlyphOrigin.y;
	return true;
}

// The face's capital height over its em, from its 'H' at an em of 256.
static float P3_TTF_CapRatio(HDC hDC, int nFace)
{
	if (s_afCap[nFace] > 0.0f)
		return s_afCap[nFace];
	s_afCap[nFace] = 0.7f;
	HFONT hFont = P3_TTF_CreateFont(nFace, -256, 0, FW_NORMAL);
	if (hFont)
	{
		HGDIOBJ hOld = SelectObject(hDC, hFont);
		int nTop, nBottom;
		if (P3_TTF_Ink(hDC, 'H', &nTop, &nBottom) && nTop > 0)
			s_afCap[nFace] = (float)nTop / 256.0f;
		SelectObject(hDC, hOld);
		DeleteObject(hFont);
	}
	return s_afCap[nFace];
}

// The width of P3_TTF_Sample() in the DC's font.
static int P3_TTF_SampleWidth(HDC hDC)
{
	SIZE sz;
	const char *szSample = P3_TTF_Sample();
	return GetTextExtentPoint32A(hDC, szSample, (int)strlen(szSample), &sz) ? (int)sz.cx : 0;
}

// The face fitted to a cell nCell high: capitals nCap high on the baseline
// nBase rows down, and P3_TTF_Sample() no wider than nMaxWidth (0: any
// width). A face wider than that is first made narrower, to 85% of its own
// width at most, then smaller. Descenders stay in the cell where they can.
static P3TTFCell P3_TTF_Fit(HDC hDC, int nFace, int nCell, float fCap, float fBase, int nMaxWidth, int nWeight)
{
	P3TTFCell c;
	c.nCell = nCell;
	c.nWeight = nWeight;
	c.nWidth = 0;
	c.nSample = 0;
	c.nEm = (int)(fCap / P3_TTF_CapRatio(hDC, nFace) + 0.5f);
	if (c.nEm < 4)
		c.nEm = 4;
	c.nBase = (int)(fBase + 0.5f);

	HFONT hFont = P3_TTF_CreateFont(nFace, -c.nEm, 0, nWeight);
	if (!hFont)
		return c;
	HGDIOBJ hOld = SelectObject(hDC, hFont);
	int nSample = P3_TTF_SampleWidth(hDC);
	TEXTMETRICA tm;
	GetTextMetricsA(hDC, &tm);
	SelectObject(hDC, hOld);
	DeleteObject(hFont);

	if (nMaxWidth > 0 && nSample > nMaxWidth)
	{
		float f = (float)nMaxWidth / (float)nSample;
		float fNarrow = f < 0.85f ? 0.85f : f;
		if (f < fNarrow)
		{
			c.nEm = (int)((float)c.nEm * f / fNarrow);
			if (c.nEm < 4)
				c.nEm = 4;
			hFont = P3_TTF_CreateFont(nFace, -c.nEm, 0, nWeight);
			if (hFont)
			{
				hOld = SelectObject(hDC, hFont);
				GetTextMetricsA(hDC, &tm);
				SelectObject(hDC, hOld);
				DeleteObject(hFont);
			}
		}
		c.nWidth = (int)((float)tm.tmAveCharWidth * fNarrow);
		if (c.nWidth < 1)
			c.nWidth = 1;

		// The width is whole pixels: narrower still while the sample is
		// too wide (a few steps)
		for (int nStep = 0; nStep < 4 && c.nWidth > 1; nStep++)
		{
			hFont = P3_TTF_CreateFont(nFace, -c.nEm, c.nWidth, nWeight);
			if (!hFont)
				break;
			hOld = SelectObject(hDC, hFont);
			nSample = P3_TTF_SampleWidth(hDC);
			SelectObject(hDC, hOld);
			DeleteObject(hFont);
			if (nSample <= nMaxWidth)
				break;
			c.nWidth--;
		}
	}

	// The lowest ink of the glyphs that go below the baseline
	hFont = P3_TTF_CreateFont(nFace, -c.nEm, c.nWidth, nWeight);
	if (hFont)
	{
		hOld = SelectObject(hDC, hFont);
		c.nSample = P3_TTF_SampleWidth(hDC);
		int nLow = 0, nHigh = 0;
		const char *szLow = "gjpqyQ,;_";
		for (const char *p = szLow; *p; p++)
		{
			int nTop, nBottom;
			if (P3_TTF_Ink(hDC, *p, &nTop, &nBottom) && nBottom > nLow)
				nLow = nBottom;
		}
		int nTop, nBottom;
		if (P3_TTF_Ink(hDC, 'H', &nTop, &nBottom))
			nHigh = nTop;
		if (c.nBase + nLow > nCell)
			c.nBase = nCell - nLow;
		if (c.nBase < nHigh)
			c.nBase = nHigh;
		SelectObject(hDC, hOld);
		DeleteObject(hFont);
	}
	return c;
}

static bool P3_TTF_MakeFace(CLTGUIFont *pFont, int nFace, const P3TTFCell &cell, const char *szRefName, bool bWholeInk = false);

bool P3_TTF_MakeFont(CLTGUIFont *pFont, int nWhich, float fScale, int nRetailHeight, int nRetailWidth, const char *szRefName, bool bWholeInk)
{
	if (!pFont || nWhich < 0 || nWhich >= P3_TTF_FONTS || !P3_TTF_Enabled())
		return false;
	const P3TTFRetail &r = s_aRetail[nWhich];
	if (!P3_TTF_Load(r.nFace))
		return false;

	// The retail image's proportions, at its own height times the scale
	float fCell = (float)nRetailHeight * fScale;
	float fRatio = fCell / r.fCell;
	int nCell = (int)(fCell + 0.5f);
	if (nCell < 6)
		nCell = 6;

	HDC hDC = CreateCompatibleDC(NULL);
	if (!hDC)
		return false;
	int nMaxWidth = nRetailWidth > 0 ? (int)((float)nRetailWidth * fScale) : 0;
	P3TTFCell cell = P3_TTF_Fit(hDC, r.nFace, nCell, r.fCap * fRatio, r.fBase * fRatio, nMaxWidth, r.nWeight);
	DeleteDC(hDC);
	ModernLog("TrueTypeFonts: %s in %s: cell %d, em %d, width %d, baseline %d; sample %d wide (at most %d)",
			  szRefName, s_aszFace[r.nFace], cell.nCell, cell.nEm, cell.nWidth, cell.nBase, cell.nSample, nMaxWidth);
	return P3_TTF_MakeFace(pFont, r.nFace, cell, szRefName, bWholeInk);
}

CLTGUIFont *P3_TTF_ConsoleFont(int nScreenHeight)
{
	static CLTGUIFont *s_pFont = NULL;
	static int s_nHeight = 0;			// the height last asked for
	static bool s_bMade = false;		// and whether it was made

	if (!P3_TTF_Wanted() || !P3_TTF_Load(P3_FACE_MONO))
		return NULL;

	// About 22 lines in the console's half of a 1080-line screen; never
	// smaller than the retail small font.
	int nHeight = nScreenHeight / 48;
	if (nHeight < 14)
		nHeight = 14;
	if (nHeight != s_nHeight)
	{
		if (!s_pFont)
			s_pFont = new CLTGUIFont;
		s_nHeight = nHeight;
		// The face's own cell: a CreateFont height of the cell (nEm 0)
		P3TTFCell cell;
		cell.nCell = nHeight;
		cell.nEm = 0;
		cell.nWidth = 0;
		cell.nBase = -1;
		cell.nWeight = FW_NORMAL;
		cell.nSample = 0;
		s_bMade = s_pFont && P3_TTF_MakeFace(s_pFont, P3_FACE_MONO, cell, "P3TTF_CONSOLE");
	}
	return s_bMade ? s_pFont : NULL;
}

// The font remade from face nFace, fitted to the cell.
static bool P3_TTF_MakeFace(CLTGUIFont *pFont, int nFace, const P3TTFCell &cell, const char *szRefName, bool bWholeInk)
{
	HDC hDC = CreateCompatibleDC(NULL);
	if (!hDC)
		return false;
	// nEm 0: a positive height is the cell's (ascent and descent), as the
	// bitmap fonts' images are
	HFONT hFont = cell.nEm ? P3_TTF_CreateFont(nFace, -cell.nEm, cell.nWidth, cell.nWeight)
						   : P3_TTF_CreateFont(nFace, cell.nCell, cell.nWidth, cell.nWeight);
	if (!hFont)
	{
		DeleteDC(hDC);
		return false;
	}
	HGDIOBJ hOldFont = SelectObject(hDC, hFont);

	TEXTMETRICA tm;
	GetTextMetricsA(hDC, &tm);
	uint32 nCell = cell.nEm ? (uint32)cell.nCell : (uint32)tm.tmHeight;
	int nBase = cell.nBase >= 0 ? cell.nBase : tm.tmAscent;
	SIZE szSpace;
	uint32 nSpace = GetTextExtentPoint32A(hDC, " ", 1, &szSpace) ? (uint32)szSpace.cx : 0;

	// Each glyph's box: its advance, widened to its ink where that reaches
	// past it, with black around it; boxes flow into rows.
	uint32 aX[P3_TTF_COUNT], aY[P3_TTF_COUNT], aW[P3_TTF_COUNT];
	int    aDrawX[P3_TTF_COUNT], aBoxL[P3_TTF_COUNT], aBoxR[P3_TTF_COUNT];
	uint32 x = 0, y = 0, nWidest = 0;
	int i;
	for (i = 0; i < P3_TTF_COUNT; i++)
	{
		ABC abc;
		int nAdvance, nLeft = 0, nRight;
		if (GetCharABCWidthsA(hDC, P3_TTF_FIRST + i, P3_TTF_FIRST + i, &abc))
		{
			nAdvance = abc.abcA + (int)abc.abcB + abc.abcC;
			if (abc.abcA < 0)
				nLeft = -abc.abcA;      // ink left of the pen
			nRight = abc.abcA + (int)abc.abcB;
			if (nRight < nAdvance)
				nRight = nAdvance;
		}
		else
		{
			SIZE sz;
			char c = (char)(P3_TTF_FIRST + i);
			GetTextExtentPoint32A(hDC, &c, 1, &sz);
			nAdvance = nRight = sz.cx;
		}
		if (nAdvance < 1)
			nAdvance = 1;
		// bWholeInk: the glyph is its ink's width, and a pixel more for the
		// ink a bold made from a regular face spreads past what GDI reports
		// (tmOverhang)
		int nInkExtra = bWholeInk ? (tm.tmOverhang > 0 ? (int)tm.tmOverhang : 1) : 0;
		nRight += nInkExtra;
		uint32 nBox = (uint32)(nLeft + nRight) + 2 * P3_TTF_PAD;
		if (x + nBox > P3_TTF_SHEET_WIDTH && x > 0)
		{
			x = 0;
			y += nCell + 2 * P3_TTF_PAD;
		}
		// The glyph's source rectangle is its advance from the pen; the ink
		// either side of it is drawn too (the box), but only the advance is
		// copied, as the retail fonts' glyphs are as wide as they step.
		aDrawX[i] = (int)x + P3_TTF_PAD + nLeft;
		aBoxL[i] = (int)x;
		aBoxR[i] = (int)(x + nBox);
		aX[i] = (uint32)aDrawX[i];
		aY[i] = y + P3_TTF_PAD;
		aW[i] = (uint32)nAdvance;
		if (bWholeInk)
		{
			aX[i] = x + P3_TTF_PAD;
			aW[i] = (uint32)(nLeft + nRight);
		}
		x += nBox;
		if (x > nWidest)
			nWidest = x;
	}
	uint32 nSheetW = nWidest, nSheetH = y + nCell + 2 * P3_TTF_PAD;

	// The glyphs, white on black, onto a 32-bit DIB.
	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
	bmi.bmiHeader.biWidth = (LONG)nSheetW;
	bmi.bmiHeader.biHeight = -(LONG)nSheetH;          // top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	void *pBits = NULL;
	HBITMAP hBmp = CreateDIBSection(hDC, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
	bool bOK = false;
	if (hBmp && pBits)
	{
		HGDIOBJ hOldBmp = SelectObject(hDC, hBmp);
		memset(pBits, 0, nSheetW * nSheetH * 4);
		SetBkMode(hDC, TRANSPARENT);
		SetTextColor(hDC, RGB(255, 255, 255));
		SetTextAlign(hDC, TA_LEFT | TA_BASELINE);
		for (i = 0; i < P3_TTF_COUNT; i++)
		{
			// clipped to its box, so that ink past the cell does not reach
			// the next row's glyphs
			char c = (char)(P3_TTF_FIRST + i);
			RECT rc;
			rc.left = aBoxL[i];
			rc.right = aBoxR[i];
			rc.top = (int)aY[i] - P3_TTF_PAD;
			rc.bottom = (int)aY[i] + (int)nCell + P3_TTF_PAD;
			ExtTextOutA(hDC, aDrawX[i], (int)aY[i] + nBase, ETO_CLIPPED, &rc, &c, 1, NULL);
		}
		GdiFlush();

		// Onto an engine surface: black, then the lit pixels.
		HSURFACE hSheet = g_pLTClient->CreateSurface(nSheetW, nSheetH);
		if (hSheet)
		{
			LTRect rcAll(0, 0, (int)nSheetW, (int)nSheetH);
			g_pLTClient->FillRect(hSheet, &rcAll, SETRGB(0, 0, 0));
			const uint8 *p = (const uint8*)pBits;
			for (uint32 py = 0; py < nSheetH; py++)
			{
				for (uint32 px = 0; px < nSheetW; px++, p += 4)
				{
					uint8 v = p[0] > p[1] ? p[0] : p[1];
					if (p[2] > v) v = p[2];
					if (v)
						g_pLTClient->SetPixel(hSheet, px, py, SETRGB(v, v, v));
				}
			}
			bOK = pFont->InitFromGlyphs(g_pLTClient, hSheet, (char*)szRefName, nCell, aX, aY, aW, nSpace) != LTFALSE;
			if (!bOK)
				g_pLTClient->DeleteSurface(hSheet);
		}
		SelectObject(hDC, hOldBmp);
	}
	if (hBmp)
		DeleteObject(hBmp);
	SelectObject(hDC, hOldFont);
	DeleteObject(hFont);
	DeleteDC(hDC);
	return bOK;
}

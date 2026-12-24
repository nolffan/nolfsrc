// p3_ttf.cpp -- the menus' text from a TrueType font (MODERN.md, M-P3-24).
// See p3_ttf.h.

#include "stdafx.h"
#include <stdio.h>
#include "VarTrack.h"
#include "ltguimgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p3_ttf.h"

#define P3_TTF_SHEET_WIDTH  2048        // within every renderer's texture size
#define P3_TTF_PAD          2           // black columns and rows around a glyph
#define P3_TTF_FIRST        33          // '!' .. '~', the bitmap fonts' characters
#define P3_TTF_COUNT        94

#ifndef FR_PRIVATE
#define FR_PRIVATE          0x10
#endif
#ifndef ANTIALIASED_QUALITY
#define ANTIALIASED_QUALITY 4
#endif

typedef int (WINAPI *P3AddFontResourceEx_t)(LPCSTR, DWORD, PVOID);

// The fonts: each file, added for this process only (it is not installed),
// and the face it holds.
enum { P3_TTF_MENU, P3_TTF_CONSOLE, P3_TTF_FACES };
static const char *s_aszFile[P3_TTF_FACES] = { "fonts\\BowlbyOneSC-Regular.ttf", "fonts\\NotoSansMono-Regular.ttf" };
static char s_aszFace[P3_TTF_FACES][LF_FACESIZE] = { "Bowlby One SC", "Noto Sans Mono" };

// The player's own AdLib, the typeface of the game's own menu fonts: a
// commercial font that this project cannot ship. Any fonts\adlib*.ttf
// (its files have different names); its face name comes from the file.
#define P3_TTF_ADLIB        "fonts\\adlib*.ttf"

VarTrack g_vtP3MenuFont;

static uint32 P3_TTF_BE(const uint8 *p, int n)
{
	uint32 v = 0;
	while (n--)
		v = (v << 8) | *p++;
	return v;
}

// The family name (name ID 1) in a TrueType file's name table, as ANSI:
// the Windows (Unicode) record first, else the Macintosh (Roman) one.
static bool P3_TTF_FamilyName(const char *szFile, char *szFace, int nFace)
{
	FILE *f = fopen(szFile, "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	long nSize = ftell(f);
	fseek(f, 0, SEEK_SET);
	bool bOK = false;
	uint8 *pData = (nSize > 12 && nSize < 64 * 1024 * 1024) ? new uint8[nSize] : NULL;
	if (pData && fread(pData, 1, nSize, f) == (size_t)nSize)
	{
		uint32 nTables = P3_TTF_BE(pData + 4, 2);
		for (uint32 t = 0; t < nTables && 12 + 16 * (t + 1) <= (uint32)nSize && !bOK; t++)
		{
			const uint8 *pRec = pData + 12 + 16 * t;
			if (memcmp(pRec, "name", 4) != 0)
				continue;
			uint32 nOff = P3_TTF_BE(pRec + 8, 4), nLen = P3_TTF_BE(pRec + 12, 4);
			if (nOff + 6 > (uint32)nSize || nOff + nLen > (uint32)nSize)
				break;
			const uint8 *pName = pData + nOff;
			uint32 nCount = P3_TTF_BE(pName + 2, 2), nStrings = nOff + P3_TTF_BE(pName + 4, 2);
			for (int nPass = 0; nPass < 2 && !bOK; nPass++)
			{
				for (uint32 r = 0; r < nCount && nOff + 6 + 12 * (r + 1) <= (uint32)nSize; r++)
				{
					const uint8 *pN = pName + 6 + 12 * r;
					uint32 nPlatform = P3_TTF_BE(pN, 2), nID = P3_TTF_BE(pN + 6, 2);
					uint32 nSLen = P3_TTF_BE(pN + 8, 2), nSOff = nStrings + P3_TTF_BE(pN + 10, 2);
					if (nID != 1 || nPlatform != (nPass ? 1u : 3u) || nSOff + nSLen > (uint32)nSize)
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
	}
	delete [] pData;
	fclose(f);
	return bOK;
}

static int P3_TTF_Load(int nFace)
{
	static int s_anLoaded[P3_TTF_FACES] = { -1, -1 };
	if (s_anLoaded[nFace] >= 0)
		return s_anLoaded[nFace];

	s_anLoaded[nFace] = 0;
	HMODULE hGdi = GetModuleHandleA("gdi32.dll");
	P3AddFontResourceEx_t pAdd = hGdi ? (P3AddFontResourceEx_t)GetProcAddress(hGdi, "AddFontResourceExA") : NULL;
	if (!pAdd)
		return 0;

	// The menus: the player's AdLib, when there is one and MenuFont is not 2
	if (nFace == P3_TTF_MENU && g_vtP3MenuFont.GetFloat(1.0f) != 2.0f)
	{
		WIN32_FIND_DATAA fd;
		HANDLE hFind = FindFirstFileA(P3_TTF_ADLIB, &fd);
		if (hFind != INVALID_HANDLE_VALUE)
		{
			char szFile[MAX_PATH], szFace[LF_FACESIZE];
			_snprintf(szFile, sizeof(szFile), "fonts\\%s", fd.cFileName);
			szFile[sizeof(szFile) - 1] = '\0';
			FindClose(hFind);
			if (P3_TTF_FamilyName(szFile, szFace, sizeof(szFace)) && pAdd(szFile, FR_PRIVATE, NULL) > 0)
			{
				strcpy(s_aszFace[nFace], szFace);
				g_pLTClient->CPrint("MenuFont: the menus use %s (%s)", szFace, szFile);
				return s_anLoaded[nFace] = 1;
			}
			g_pLTClient->CPrint("MenuFont: could not load %s; %s is used instead", szFile, s_aszFace[nFace]);
		}
	}

	if (pAdd(s_aszFile[nFace], FR_PRIVATE, NULL) > 0)
		s_anLoaded[nFace] = 1;
	else
		g_pLTClient->CPrint("MenuFont: could not load %s; the bitmap fonts are used instead", s_aszFile[nFace]);
	return s_anLoaded[nFace];
}

static int P3_TTF_Wanted()
{
	if (!g_vtP3MenuFont.IsInitted())
		g_vtP3MenuFont.Init(g_pLTClient, "MenuFont", LTNULL, 1.0f);
	return g_vtP3MenuFont.GetFloat(1.0f) != 0.0f;
}

int P3_TTF_Enabled()
{
	return P3_TTF_Wanted() && P3_TTF_Load(P3_TTF_MENU);
}

static bool P3_TTF_MakeFace(CLTGUIFont *pFont, int nFace, int nHeight, const char *szRefName);

bool P3_TTF_MakeFont(CLTGUIFont *pFont, int nRetailHeight, float fScale, const char *szRefName)
{
	if (!pFont || !P3_TTF_Enabled())
		return false;
	return P3_TTF_MakeFace(pFont, P3_TTF_MENU, (int)((float)nRetailHeight * fScale + 0.5f), szRefName);
}

CLTGUIFont *P3_TTF_ConsoleFont(int nScreenHeight)
{
	static CLTGUIFont *s_pFont = NULL;
	static int s_nHeight = 0;			// the height last asked for
	static bool s_bMade = false;		// and whether it was made

	if (!P3_TTF_Wanted() || !P3_TTF_Load(P3_TTF_CONSOLE))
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
		s_bMade = s_pFont && P3_TTF_MakeFace(s_pFont, P3_TTF_CONSOLE, nHeight, "P3TTF_CONSOLE");
	}
	return s_bMade ? s_pFont : NULL;
}

// The font remade from face nFace, its cells nHeight pixels high.
static bool P3_TTF_MakeFace(CLTGUIFont *pFont, int nFace, int nHeight, const char *szRefName)
{
	if (nHeight < 6)
		nHeight = 6;

	HDC hDC = CreateCompatibleDC(NULL);
	if (!hDC)
		return false;
	// A positive height is the cell's (ascent and descent), as the bitmap
	// fonts' images are.
	HFONT hFont = CreateFontA(nHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
							  OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
							  DEFAULT_PITCH | FF_DONTCARE, s_aszFace[nFace]);
	if (!hFont)
	{
		DeleteDC(hDC);
		return false;
	}
	HGDIOBJ hOldFont = SelectObject(hDC, hFont);

	TEXTMETRICA tm;
	GetTextMetricsA(hDC, &tm);
	uint32 nCell = (uint32)tm.tmHeight;
	SIZE szSpace;
	uint32 nSpace = GetTextExtentPoint32A(hDC, " ", 1, &szSpace) ? (uint32)szSpace.cx : 0;

	// Each glyph's box: its advance, widened to its ink where that reaches
	// past it, with black around it; boxes flow into rows.
	uint32 aX[P3_TTF_COUNT], aY[P3_TTF_COUNT], aW[P3_TTF_COUNT];
	int    aDrawX[P3_TTF_COUNT];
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
		aX[i] = (uint32)aDrawX[i];
		aY[i] = y + P3_TTF_PAD;
		aW[i] = (uint32)nAdvance;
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
		SetTextAlign(hDC, TA_LEFT | TA_TOP);
		for (i = 0; i < P3_TTF_COUNT; i++)
		{
			char c = (char)(P3_TTF_FIRST + i);
			TextOutA(hDC, aDrawX[i], (int)aY[i], &c, 1);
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

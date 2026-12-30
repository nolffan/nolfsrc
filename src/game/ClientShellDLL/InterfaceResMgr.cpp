// InterfaceResMgr.cpp: implementation of the CInterfaceResMgr class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ClientRes.h"
#include "gameclientshell.h"
#include "InterfaceResMgr.h"
#include "ClientButeMgr.h"
#ifdef NOLFSRC_MODERN
// M-P1-06: window placement
#include "cshell/p1_modern.h"
#endif
#ifdef NOLFSRC_MODERN
// M-P3: menus and HUD at any resolution
#include "cshell/p3_ui.h"
#include "cshell/p3_ttf.h"
#endif


CInterfaceResMgr*   g_pInterfaceResMgr = LTNULL;

namespace
{
	char g_szFontName[128];
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CInterfaceResMgr::CInterfaceResMgr()
{
	g_pInterfaceResMgr = this;

	m_hSurfLoading	 = NULL;
	m_hSurfCursor = NULL;
	m_hTransColor = SETRGB(255,0,255);

    m_pTitleFont = LTNULL;
    m_pLargeFont = LTNULL;
    m_pMediumFont = LTNULL;
    m_pSmallFont = LTNULL;
    m_pHelpFont = LTNULL;

    m_pMsgForeFont = LTNULL;
    m_pHUDForeFont = LTNULL;
    m_pAirFont = LTNULL;
    m_pChooserFont = LTNULL;
#ifdef NOLFSRC_MODERN
	m_pP3DialogueFont = LTNULL;
	m_pP3StoryFont = LTNULL;
#endif

	m_Offset.x =  -1;
	m_Offset.y =  -1;

	m_dwScreenWidth = -1;
	m_dwScreenHeight = -1;

	m_fXRatio = 1.0f;
	m_fYRatio = 1.0f;

}

CInterfaceResMgr::~CInterfaceResMgr()
{
    g_pInterfaceResMgr = LTNULL;
}

//////////////////////////////////////////////////////////////////////
// Function name	: CInterfaceResMgr::Init
// Description	    :
// Return type      : LTBOOL
// Argument         : ILTClient* pClientDE
// Argument         : CGameClientShell* pClientShell
//////////////////////////////////////////////////////////////////////
LTBOOL CInterfaceResMgr::Init(ILTClient* pClientDE, CGameClientShell* pClientShell)
{
	if (!pClientDE)
	{
        return LTFALSE;
	}

    HSTRING hString;

	// Set the English flag
    hString = g_pLTClient->FormatString(IDS_GAME_LANGUAGE);
    if (hString && _mbsicmp((const unsigned char*)"english", (const unsigned char*)g_pLTClient->GetStringData(hString)) != 0)
    {
        m_bEnglish=LTFALSE;
	}
	else
    {
        m_bEnglish=LTTRUE;
	}
    g_pLTClient->FreeString(hString);
    hString=LTNULL;

	// Load the virtual key codes for yes responses
    hString=g_pLTClient->FormatString(IDS_MENU_VKEY_YES);
	if (hString)
	{
        m_nYesVKeyCode=atoi(g_pLTClient->GetStringData(hString));
        g_pLTClient->FreeString(hString);
        hString=LTNULL;
	}

	// Load the virtual key codes for no responses
    hString=g_pLTClient->FormatString(IDS_MENU_VKEY_NO);
	if (hString)
	{
        m_nNoVKeyCode=atoi(g_pLTClient->GetStringData(hString));
        g_pLTClient->FreeString(hString);
        hString=LTNULL;
	}

	// Init the InterfaceSurfMgr class
    m_InterfaceSurfMgr.Init(g_pLTClient);
#ifdef NOLFSRC_MODERN
	// M-P3: the package's console variables
	P3_InitVars();
#endif

	// set resolution dependant variables
	ScreenDimsChanged();


	// Initialize the fonts
    if (!InitFonts())
	{
        return LTFALSE;
	}

    return LTTRUE;
}

//////////////////////////////////////////////////////////////////////
// Function name	: CInterfaceResMgr::Term
// Description	    :
// Return type		: void
//////////////////////////////////////////////////////////////////////

void CInterfaceResMgr::Term()
{
	Clean();

	// Terminate the InterfaceSurfMgr class
	m_InterfaceSurfMgr.Term();

	if (m_hSurfCursor)
	{
        g_pLTClient->DeleteSurface(m_hSurfCursor);
		m_hSurfCursor = NULL;
	}

	if ( m_pHelpFont )
	{
		m_pHelpFont->Term();
		debug_delete(m_pHelpFont);
        m_pHelpFont=LTNULL;
	}
	if ( m_pSmallFont )
	{
		m_pSmallFont->Term();
		debug_delete(m_pSmallFont);
        m_pSmallFont=LTNULL;
	}
	if ( m_pMediumFont )
	{
		m_pMediumFont->Term();
		debug_delete(m_pMediumFont);
        m_pMediumFont=LTNULL;
	}
	if ( m_pLargeFont )
	{
		m_pLargeFont->Term();
		debug_delete(m_pLargeFont);
        m_pLargeFont=LTNULL;
	}
	if ( m_pTitleFont )
	{
		m_pTitleFont->Term();
		debug_delete(m_pTitleFont);
        m_pTitleFont=LTNULL;
	}
	if ( m_pMsgForeFont )
	{
		m_pMsgForeFont->Term();
		debug_delete(m_pMsgForeFont);
        m_pMsgForeFont=LTNULL;
	}
	if ( m_pHUDForeFont )
	{
		m_pHUDForeFont->Term();
		debug_delete(m_pHUDForeFont);
        m_pHUDForeFont=LTNULL;
	}
	if ( m_pAirFont )
	{
		m_pAirFont->Term();
		debug_delete(m_pAirFont);
        m_pAirFont=LTNULL;
	}
	if ( m_pChooserFont )
	{
		m_pChooserFont->Term();
		debug_delete(m_pChooserFont);
        m_pChooserFont=LTNULL;
	}
#ifdef NOLFSRC_MODERN
	if ( m_pP3DialogueFont )
	{
		m_pP3DialogueFont->Term();
		debug_delete(m_pP3DialogueFont);
		m_pP3DialogueFont = LTNULL;
	}
	if ( m_pP3StoryFont )
	{
		m_pP3StoryFont->Term();
		debug_delete(m_pP3StoryFont);
		m_pP3StoryFont = LTNULL;
	}
#endif

}

//////////////////////////////////////////////////////////////////////
// Function name	: CInterfaceResMgr::Setup
// Description	    :
// Return type      : LTBOOL
//////////////////////////////////////////////////////////////////////

LTBOOL CInterfaceResMgr::Setup()
{
	//preload common surfaces

    return LTTRUE;
}

//////////////////////////////////////////////////////////////////////
// Function name	: CInterfaceResMgr::Clean
// Description	    :
// Return type		: void
//////////////////////////////////////////////////////////////////////

void CInterfaceResMgr::Clean()
{
    if (g_pLTClient)
	{
		if (m_hSurfLoading)
		{
            g_pLTClient->DeleteSurface(m_hSurfLoading);
			m_hSurfLoading = NULL;
		}

		// free shared surfaces
		m_InterfaceSurfMgr.FreeAllSurfaces();


	}
}

//////////////////////////////////////////////////////////////////////
// Function name	: CInterfaceResMgr::DrawFolder
// Description	    :
// Return type		: void
//////////////////////////////////////////////////////////////////////
void CInterfaceResMgr::DrawFolder()
{
    _ASSERT(g_pLTClient);
    if (!g_pLTClient) return;

#ifdef NOLFSRC_MODERN
	// M-P3-01: the offset is negative on screens narrower than 4:3
	if (!m_dwScreenWidth)
		ScreenDimsChanged();
#else
	if (m_Offset.x < 0)
		ScreenDimsChanged();
#endif

	// The screen surface
    HSURFACE hScreen = g_pLTClient->GetScreenSurface();

	// Render the current folder
	g_pInterfaceMgr->GetFolderMgr()->Render(hScreen);

	return;
}

void CInterfaceResMgr::DrawLoadScreen()
{
    _ASSERT(g_pLTClient);
    if (!g_pLTClient) return;

	// The screen surface
    HSURFACE hScreen = g_pLTClient->GetScreenSurface();
	HSURFACE hLoad   = GetSurfaceLoading();
    uint32 dwScreenWidth=0;
    uint32 dwScreenHeight=0;
    uint32 dwLoadWidth=0;
    uint32 dwLoadHeight=0;

	_ASSERT(hLoad && hScreen);
	if (!hLoad || !hScreen) return;

	// Get the dims of the screen and the working surface
    g_pLTClient->GetSurfaceDims(hScreen, &dwScreenWidth, &dwScreenHeight);
    g_pLTClient->GetSurfaceDims(hLoad, &dwLoadWidth, &dwLoadHeight);

	// Center the image and blit it to the screen
	int nLeft=(dwScreenWidth/2)-(dwLoadWidth/2);
	int nTop=(dwScreenHeight/2)-(dwLoadHeight/2);
    g_pLTClient->DrawSurfaceToSurfaceTransparent(hScreen, hLoad, NULL, nLeft, nTop,m_hTransColor);


	return;
}

void CInterfaceResMgr::DrawMessage(CLTGUIFont* pFont, int nMessageId)
{
    _ASSERT(g_pLTClient && pFont);
    if (!g_pLTClient || !pFont) return;

	// The screen surface
    HSURFACE hScreen = g_pLTClient->GetScreenSurface();
	HSURFACE hBlank  = CreateSurfaceBlank();
	uint32 dwScreenWidth=0;
    uint32 dwScreenHeight=0;
    uint32 dwWidth=0;
    uint32 dwHeight=0;

	_ASSERT(hBlank);
	if (!hBlank) return;

	// Get the string...
    HSTRING hStr = g_pLTClient->FormatString(nMessageId);

	_ASSERT(hStr);
	if (!hStr)
	{
        g_pLTClient->DeleteSurface(hBlank);
		return;
	}

	// Get the dims of the screen and the working surface
	g_pLTClient->GetSurfaceDims(hScreen, &dwScreenWidth, &dwScreenHeight);
    g_pLTClient->GetSurfaceDims(hBlank, &dwWidth, &dwHeight);


	// Center the image and blit it to the screen
	int nLeft=(dwScreenWidth/2)-(dwWidth/2);
	int nTop=(dwScreenHeight/2)-(dwHeight/2);
    g_pLTClient->DrawSurfaceToSurfaceTransparent(hScreen, hBlank, NULL, nLeft, nTop, m_hTransColor);

    g_pLTClient->DeleteSurface(hBlank);

	// Center the string on the surface...
    LTIntPt size = pFont->GetTextExtents(hStr);
	pFont->Draw(hStr, hScreen, dwScreenWidth/2, (dwScreenHeight - size.y)/2, LTF_JUSTIFY_CENTER,kWhite);
    g_pLTClient->FreeString(hStr);

	return;
}

LTBOOL CInterfaceResMgr::InitFonts()
{


	m_pSmallFont = debug_new(CLTGUIFont);
	m_pMediumFont = debug_new(CLTGUIFont);
	m_pLargeFont = debug_new(CLTGUIFont);
	m_pHelpFont = debug_new(CLTGUIFont);
	m_pTitleFont = debug_new(CLTGUIFont);
	m_pMsgForeFont = debug_new(CLTGUIFont);
	m_pHUDForeFont = debug_new(CLTGUIFont);
	m_pAirFont = debug_new(CLTGUIFont);
	m_pChooserFont = debug_new(CLTGUIFont);

	// Initialize the bitmap fonts if we are in english
	if (IsEnglish())
	{
        // ************* help font
		g_pLayoutMgr->GetHelpFont(g_szFontName,sizeof(g_szFontName));
		if (!SetupFont(m_pHelpFont))
		{
			debug_delete(m_pHelpFont);
            m_pHelpFont=LTNULL;
            return LTFALSE;
		}
        // *********** small font
		g_pLayoutMgr->GetSmallFontBase(g_szFontName,sizeof(g_szFontName));
        if (!SetupFont(m_pSmallFont))
		{
			debug_delete(m_pSmallFont);
            m_pSmallFont=LTNULL;
            return LTFALSE;
		}

        // *********** medium font
		g_pLayoutMgr->GetMediumFontBase(g_szFontName,sizeof(g_szFontName));
        if (!SetupFont(m_pMediumFont))
		{
			debug_delete(m_pMediumFont);
            m_pMediumFont=LTNULL;
            return LTFALSE;
		}
#ifdef NOLFSRC_MODERN
		// M-P3-23: the same image again, for the dialogue at the HUD's scale
		m_pP3DialogueFont = debug_new(CLTGUIFont);
		if (!SetupFont(m_pP3DialogueFont))
		{
			debug_delete(m_pP3DialogueFont);
			m_pP3DialogueFont = LTNULL;
		}
#endif

        // *********** Large font
		g_pLayoutMgr->GetLargeFontBase(g_szFontName,sizeof(g_szFontName));
        if (!SetupFont(m_pLargeFont))
		{
			debug_delete(m_pLargeFont);
            m_pLargeFont=LTNULL;
            return LTFALSE;
		}


        // ************* Title font
		g_pLayoutMgr->GetTitleFont(g_szFontName,sizeof(g_szFontName));
		if (!SetupFont(m_pTitleFont))
		{
			if (!SetupFont(m_pTitleFont,LTFALSE))
			{
				debug_delete(m_pTitleFont);
				m_pTitleFont=LTNULL;
				return LTFALSE;
			}
		}


        // ************* Foreground HUD (i.e. white) HUD font
		g_pLayoutMgr->GetMsgForeFont(g_szFontName,sizeof(g_szFontName));
        if (!SetupFont(m_pMsgForeFont))
		{
			debug_delete(m_pMsgForeFont);
            m_pMsgForeFont=LTNULL;
            return LTFALSE;
		}
#ifdef NOLFSRC_MODERN
		// M-P3-23: the same image again, for the text to read (P3GetStoryFont)
		m_pP3StoryFont = debug_new(CLTGUIFont);
		if (!SetupFont(m_pP3StoryFont))
		{
			debug_delete(m_pP3StoryFont);
			m_pP3StoryFont = LTNULL;
		}
#endif


        uint32 dwFlags = LTF_INCLUDE_SYMBOLS_1 | LTF_INCLUDE_NUMBERS | LTF_INCLUDE_SYMBOLS_2;
        // ************* Foreground HUD (i.e. white) HUD font
		g_pLayoutMgr->GetHUDForeFont(g_szFontName,sizeof(g_szFontName));
        if (!SetupFont(m_pHUDForeFont,LTTRUE,dwFlags))
		{
			debug_delete(m_pHUDForeFont);
            m_pHUDForeFont=LTNULL;
            return LTFALSE;
		}

        // ************* Air font
		g_pLayoutMgr->GetAirFont(g_szFontName,sizeof(g_szFontName));
#ifdef NOLFSRC_MODERN
		// M-P3-19: blended like the other bitmap fonts (no black boxes); the
		// retail image is made for colour keying and cannot be split up for
		// blending, so it falls back to that (M-P4-10 is about the images)
        if (!SetupFont(m_pAirFont,LTTRUE,dwFlags) && !SetupFont(m_pAirFont,LTFALSE,dwFlags))
#else
        if (!SetupFont(m_pAirFont,LTFALSE,dwFlags))
#endif
		{
			debug_delete(m_pAirFont);
            m_pAirFont=LTNULL;
            return LTFALSE;
		}

        // ************* Weapon Chooser font
		g_pLayoutMgr->GetChooserFont(g_szFontName,sizeof(g_szFontName));
#ifdef NOLFSRC_MODERN
		// M-P3-19: blended like the other bitmap fonts, falling back to colour
		// keying for an image made for it (see the air font)
		if (!SetupFont(m_pChooserFont,LTTRUE) && !SetupFont(m_pChooserFont,LTFALSE))
#else
		if (!SetupFont(m_pChooserFont,LTFALSE))
#endif
		{
			debug_delete(m_pChooserFont);
            m_pChooserFont=LTNULL;
            return LTFALSE;
		}
	}
	else
	{
        // TODO: put these into string table for localization
		// Initialize the engine fonts for non-english resource files
		if (!InitEngineFont(m_pSmallFont, IDS_SMALL_FONT_NAME, IDS_SMALL_FONT_WIDTH, IDS_SMALL_FONT_HEIGHT, LTFALSE))
            return LTFALSE;
		if (!InitEngineFont(m_pHelpFont, IDS_SMALL_FONT_NAME, IDS_SMALL_FONT_WIDTH, IDS_SMALL_FONT_HEIGHT, LTFALSE))
            return LTFALSE;
		if (!InitEngineFont(m_pMediumFont, IDS_MEDIUM_FONT_NAME, IDS_MEDIUM_FONT_WIDTH, IDS_MEDIUM_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pLargeFont, IDS_LARGE_FONT_NAME, IDS_LARGE_FONT_WIDTH, IDS_LARGE_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pTitleFont, IDS_TITLE_FONT_NAME, IDS_TITLE_FONT_WIDTH, IDS_TITLE_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pMsgForeFont, IDS_MEDIUM_FONT_NAME, IDS_MEDIUM_FONT_WIDTH, IDS_MEDIUM_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pHUDForeFont, IDS_LARGE_FONT_NAME, IDS_LARGE_FONT_WIDTH, IDS_LARGE_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pAirFont, IDS_LARGE_FONT_NAME, IDS_LARGE_FONT_WIDTH, IDS_LARGE_FONT_HEIGHT, LTTRUE))
            return LTFALSE;
		if (!InitEngineFont(m_pChooserFont, IDS_SMALL_FONT_NAME, IDS_SMALL_FONT_WIDTH, IDS_SMALL_FONT_HEIGHT, LTFALSE))
            return LTFALSE;

	}

    // TODO: reimplement this stuff
	// Set the wrapping method
//  HSTRING hString=g_pLTClient->FormatString(IDS_FONT_WRAP_USE_SPACES);
//  if (_mbsicmp((const unsigned char*)g_pLTClient->GetStringData(hString), (const unsigned char*)"1") == 0)
//	{
        CLTGUIFont::SetWrapMethod(LTTRUE);
//	}
//	else
//	{
//      CLTGUIFont::SetWrapMethod(LTFALSE);
//	}

#ifdef NOLFSRC_MODERN
	// M-P3-23: the menu fonts at the page's scale
	ScaleMenuFonts();
#endif

    return LTTRUE;

}

// *******************************************************************

// Initialize an engine font from string IDs that represent the name, width, and height
LTBOOL CInterfaceResMgr::InitEngineFont(CLTGUIFont *pFont, int nNameID, int nWidthID, int nHeightID, LTBOOL bBold)
{
	if (!pFont)
	{
        return LTFALSE;
	}

	// Get the font name, width, and height
    HSTRING hName=g_pLTClient->FormatString(nNameID);
    HSTRING hWidth=g_pLTClient->FormatString(nWidthID);
    HSTRING hHeight=g_pLTClient->FormatString(nHeightID);

	LITHFONTCREATESTRUCT lfCS;
	char szFontName[256] = "";
    strncpy(szFontName,g_pLTClient->GetStringData(hName),sizeof(szFontName));

	lfCS.szFontName	= szFontName;
    lfCS.nWidth     = atoi(g_pLTClient->GetStringData(hWidth));
    lfCS.nHeight    = atoi(g_pLTClient->GetStringData(hHeight));
    lfCS.bItalic    = LTFALSE;
    lfCS.bBold      = bBold;
    lfCS.bUnderline = LTFALSE;

	// Initialize the font
    LTBOOL bResult;

    bResult=pFont->Init(g_pLTClient, &lfCS);

	if (!bResult)
	{
		char szString[1024];
        sprintf(szString, "Cannot initialize font: %s", g_pLTClient->GetStringData(hName));
        g_pLTClient->CPrint(szString);
	}

	// Free the strings
    g_pLTClient->FreeString(hName);
    g_pLTClient->FreeString(hWidth);
    g_pLTClient->FreeString(hHeight);

	return bResult;
}

LTBOOL CInterfaceResMgr::InitEngineFont(CLTGUIFont *pFont, char *lpszName, int nWidth, int nHeight, LTBOOL bBold)
{
	if (!pFont)
	{
        return LTFALSE;
	}

	LITHFONTCREATESTRUCT lfCS;
	char szFontName[256] = "";
	strncpy(szFontName,lpszName,sizeof(szFontName));

	lfCS.szFontName	= szFontName;
	lfCS.nWidth		= nWidth;
	lfCS.nHeight	= nHeight;
    lfCS.bItalic    = LTFALSE;
    lfCS.bBold      = bBold;
    lfCS.bUnderline = LTFALSE;

	// Initialize the font
    LTBOOL bResult;
    bResult=pFont->Init(g_pLTClient, &lfCS);

	if (!bResult)
	{
        g_pLTClient->CPrint("Cannot initialize font: %s", lpszName);
	}


	return bResult;
}

#define USABLE_HEIGHT_I 480
#define USABLE_HEIGHT_F 480.0f

void CInterfaceResMgr::ScreenDimsChanged()
{
    if (!g_pLTClient) return;

	RMode currentMode;
    g_pLTClient->GetRenderMode(&currentMode);

#ifdef NOLFSRC_MODERN
	// M-P3-01: the menus' 640x480 page is the centred 4:3 area, scaled by
	// the height ratio: offset by the side margin only
	m_Offset.x = P3_MenuMargin((int)currentMode.m_Width, (int)currentMode.m_Height);
	m_Offset.y = 0;
#else
	m_Offset.x = (int)(currentMode.m_Width - 640) / 2;
	m_Offset.y = (int)(currentMode.m_Height - USABLE_HEIGHT_I) / 2;
#endif

	m_fXRatio = (float)currentMode.m_Width / 640.0f;
	m_fYRatio = (float)currentMode.m_Height / USABLE_HEIGHT_F;

	m_dwScreenWidth = currentMode.m_Width;
	m_dwScreenHeight = currentMode.m_Height;

#ifdef NOLFSRC_MODERN
	// M-P1-06: size, centre or un-frame the window for the new mode
	P1Window_Apply();

	// M-P3-23: the menu fonts follow the page
	ScaleMenuFonts();
#endif
}

#ifdef NOLFSRC_MODERN
// M-P3-23: the five fonts the menus draw with (and the message boxes, the
// loading screen, dialogue choices and the credits, which use them too) are
// drawn at the menu page's scale, the screen's height over
// 480, as the page itself is. The HUD's fonts are left as they are (the
// HUD has its own scale, M-P3-12). Bitmap fonts only: the engine fonts of
// other languages are not affected.
void CInterfaceResMgr::ScaleMenuFonts()
{
	LTFLOAT fScale = P3_MenuScale();
	CLTGUIFont* apFonts[] = { m_pSmallFont, m_pMediumFont, m_pLargeFont, m_pHelpFont, m_pTitleFont };

	// M-P3-24: the fonts drawn afresh from the TrueType fonts at this scale
	// (TrueTypeFonts), when they are in use, each fitted to its retail image's
	// height and to its retail width of a sample text, times the scale;
	// without them they are the retail images scaled. Only English: other
	// languages use engine fonts. (The order is P3_TTF_SMALL ...)
	const int nFonts = sizeof(apFonts) / sizeof(apFonts[0]);
	static LTFLOAT s_afTTFScale[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };	// 0: not drawn from it
	static int s_anRetailHeight[5] = { 0, 0, 0, 0, 0 };
	static int s_anRetailWidth[5] = { 0, 0, 0, 0, 0 };
	static char* s_aszRef[5] = { "P3TTF_SMALL", "P3TTF_MED", "P3TTF_LARGE", "P3TTF_HELP", "P3TTF_TITLE" };
	LTBOOL bTTF[5] = { LTFALSE, LTFALSE, LTFALSE, LTFALSE, LTFALSE };
	if (IsEnglish() && P3_TTF_Enabled())
	{
		for (int j = 0; j < nFonts; j++)
		{
			if (!apFonts[j])
				continue;
			if (!s_anRetailHeight[j])
			{
				// still the retail image: its height and the sample's
				// width at scale 1
				LTFLOAT fOld = apFonts[j]->GetScale();
				if (fOld <= 0.0f)
					fOld = 1.0f;
				s_anRetailHeight[j] = (int)((LTFLOAT)apFonts[j]->GetHeight() / fOld + 0.5f);
				HSTRING hSample = g_pLTClient->CreateString((char*)P3_TTF_Sample());
				if (hSample)
				{
					s_anRetailWidth[j] = (int)((LTFLOAT)apFonts[j]->GetTextExtents(hSample).x / fOld + 0.5f);
					g_pLTClient->FreeString(hSample);
				}
			}
			if (s_afTTFScale[j] == fScale)
				bTTF[j] = LTTRUE;		// already drawn at this scale
			else if (P3_TTF_MakeFont(apFonts[j], j, fScale, s_anRetailHeight[j], s_anRetailWidth[j], s_aszRef[j]))
				bTTF[j] = LTTRUE;
			s_afTTFScale[j] = bTTF[j] ? fScale : s_afTTFScale[j];
		}
	}

	for (int i = 0; i < nFonts; i++)
	{
		if (apFonts[i] && !bTTF[i])
			apFonts[i]->SetScale(fScale);
	}

	P3ScaleMsgFont();
}

// M-P3-23: the in-game text (messages, subtitles, mission text, the
// objectives, the multiplayer scores; also the credits' small lines) is
// drawn at the HUD's scale (M-P3-12), as the HUD it is drawn with. The
// callers lay it out in screen pixels, and scale their own measures by
// P3MsgScale. Called before each use, as UIScale can change at any time.
// So is the chooser font (the weapon and ammo choosers, the sunglasses'
// mode), and the HUD's numbers (the health, armour and ammo counts).
// M-P3-24: in English with the TrueType fonts (TrueTypeFonts), each
// is drawn afresh from its face at that scale (Liberation Sans Bold;
// Liberation Serif Bold; Liberation Sans Bold), fitted to the retail
// image's height and to its width of the sample text (the HUD's numbers'
// image has digits only: no width limit, nRetailWidth -1); otherwise the
// retail image is scaled.
struct P3HUDFont
{
	LTFLOAT	fScale;			// the scale the font has (0: not set)
	int		nRetailHeight;	// the retail image's, at scale 1
	int		nRetailWidth;	// P3_TTF_Sample()'s, at scale 1 (-1: no limit)
	LTBOOL	bTTF;			// the font is drawn from its TrueType face
};
static P3HUDFont s_P3MsgFont = { 0.0f, 0, 0, LTFALSE };
static P3HUDFont s_P3ChooserFont = { 0.0f, 0, 0, LTFALSE };
static P3HUDFont s_P3HUDNumFont = { 0.0f, 0, -1, LTFALSE };

static void P3ScaleHUDFont(CLTGUIFont *pFont, P3HUDFont &f, int nWhich, char *szRef, LTBOOL bEnglish, LTFLOAT fScale = 0.0f)
{
	if (!pFont)
		return;
	if (fScale <= 0.0f)
		fScale = P3_HUDScale();
	if (f.fScale == fScale)
		return;

	if (bEnglish && P3_TTF_Enabled())
	{
		if (!f.nRetailHeight)
		{
			// still the retail image
			LTFLOAT fOld = pFont->GetScale();
			if (fOld <= 0.0f)
				fOld = 1.0f;
			f.nRetailHeight = (int)((LTFLOAT)pFont->GetHeight() / fOld + 0.5f);
			HSTRING hSample = (f.nRetailWidth < 0) ? LTNULL : g_pLTClient->CreateString((char*)P3_TTF_Sample());
			if (hSample)
			{
				f.nRetailWidth = (int)((LTFLOAT)pFont->GetTextExtents(hSample).x / fOld + 0.5f);
				g_pLTClient->FreeString(hSample);
			}
		}
		if (P3_TTF_MakeFont(pFont, nWhich, fScale, f.nRetailHeight, f.nRetailWidth > 0 ? f.nRetailWidth : 0, szRef))
		{
			f.bTTF = LTTRUE;
			f.fScale = fScale;
			return;
		}
	}
	// The glyphs drawn from a TrueType face are at their size at scale 1
	if (!f.bTTF)
		pFont->SetScale(fScale);
	f.fScale = fScale;
}

void CInterfaceResMgr::P3ScaleMsgFont()
{
	P3ScaleHUDFont(m_pMsgForeFont, s_P3MsgFont, P3_TTF_MSG, "P3TTF_MSG", IsEnglish());
}

LTFLOAT CInterfaceResMgr::P3MsgScale()
{
	return s_P3MsgFont.fScale > 0.0f ? s_P3MsgFont.fScale : (m_pMsgForeFont ? m_pMsgForeFont->GetScale() : 1.0f);
}

void CInterfaceResMgr::P3ScaleChooserFont()
{
	P3ScaleHUDFont(m_pChooserFont, s_P3ChooserFont, P3_TTF_CHOOSER, "P3TTF_CHOOSER", IsEnglish());
}

LTBOOL CInterfaceResMgr::P3ChooserTTF()
{
	return s_P3ChooserFont.bTTF;
}

void CInterfaceResMgr::P3ScaleHUDNumFont()
{
	P3ScaleHUDFont(m_pHUDForeFont, s_P3HUDNumFont, P3_TTF_HUD, "P3TTF_HUD", IsEnglish());
}

// The in-game dialogue and its choices were in the medium menu font: at
// the menu scale, as retail at 640x480, they covered most of the view.
// They are in the same face (AdLib) at the HUD's scale, as the subtitles.
static P3HUDFont s_P3DialogueFont = { 0.0f, 0, 0, LTFALSE };

CLTGUIFont* CInterfaceResMgr::P3GetDialogueFont()
{
	if (!m_pP3DialogueFont)
		return m_pMediumFont;
	P3ScaleHUDFont(m_pP3DialogueFont, s_P3DialogueFont, P3_TTF_MEDIUM, "P3TTF_DIALOGUE", IsEnglish());
	return m_pP3DialogueFont;
}

// The subtitles, the mission text and the intelligence items' text are
// text to read, over cinematics or a picture: at the HUD's scale, as the
// other in-game text, they were small (half the page's, at the default
// HUD size). They are in the message font's face at P3_TextScale, at
// least the size retail has at 640x480, from a second copy of that font.
static P3HUDFont s_P3StoryFont = { 0.0f, 0, 0, LTFALSE };

CLTGUIFont* CInterfaceResMgr::P3GetStoryFont()
{
	if (!m_pP3StoryFont)
	{
		P3ScaleMsgFont();
		return m_pMsgForeFont;
	}
	P3ScaleHUDFont(m_pP3StoryFont, s_P3StoryFont, P3_TTF_MSG, "P3TTF_STORY", IsEnglish(), P3_TextScale());
	return m_pP3StoryFont;
}

LTFLOAT CInterfaceResMgr::P3StoryScale()
{
	return m_pP3StoryFont ? s_P3StoryFont.fScale : P3MsgScale();
}
#endif


HSURFACE CInterfaceResMgr::GetSurfaceLoading()
{
	// The loading image
	if (!m_hSurfLoading)
        m_hSurfLoading = g_pLTClient->CreateSurfaceFromBitmap("menu\\art\\loading.pcx");
	_ASSERT(m_hSurfLoading);
	return m_hSurfLoading;
};

HSURFACE CInterfaceResMgr::CreateSurfaceBlank()
{
    return g_pLTClient->CreateSurfaceFromBitmap("menu\\art\\blanktag.pcx");
};


HSURFACE CInterfaceResMgr::GetSurfaceCursor()
{
	if (!m_hSurfCursor)
        m_hSurfCursor = g_pLTClient->CreateSurfaceFromBitmap("interface\\cursor0.pcx");
	_ASSERT(m_hSurfCursor);
	return m_hSurfCursor;
};


const char *CInterfaceResMgr::GetSoundSelect()
{
	if (m_csSoundSelect.IsEmpty())
	{
		m_csSoundSelect = g_pClientButeMgr->GetInterfaceAttributeString("SelectSound");
	}
	_ASSERT(!m_csSoundSelect.IsEmpty());
	return m_csSoundSelect;
};

const char *CInterfaceResMgr::GetSoundUnselectable()
{
	if (m_csSoundUnselectable.IsEmpty())
	{
		m_csSoundUnselectable = g_pClientButeMgr->GetInterfaceAttributeString("UnselectableSound");
	}
	_ASSERT(!m_csSoundUnselectable.IsEmpty());
	return m_csSoundUnselectable;
};

const char *CInterfaceResMgr::GetSoundChange()
{
	if (m_csSoundChange.IsEmpty())
	{
		m_csSoundChange = g_pClientButeMgr->GetInterfaceAttributeString("SelectChangeSound");
	}
	_ASSERT(!m_csSoundChange.IsEmpty());
	return m_csSoundChange;
};

const char *CInterfaceResMgr::GetSoundPageChange()
{
	if (m_csSoundPageChange.IsEmpty())
	{
		m_csSoundPageChange = g_pClientButeMgr->GetInterfaceAttributeString("PageChangeSound");
	}
	_ASSERT(!m_csSoundPageChange.IsEmpty());
	return m_csSoundPageChange;
};

const char *CInterfaceResMgr::GetSoundArrowUp()
{
	if (m_csSoundArrowUp.IsEmpty())
	{
		m_csSoundArrowUp = g_pClientButeMgr->GetInterfaceAttributeString("ArrowUpSound");
	}
	_ASSERT(!m_csSoundArrowUp.IsEmpty());
	return m_csSoundArrowUp;
};

const char *CInterfaceResMgr::GetSoundArrowDown()
{
	if (m_csSoundArrowDown.IsEmpty())
	{
		m_csSoundArrowDown = g_pClientButeMgr->GetInterfaceAttributeString("ArrowDownSound");
	}
	_ASSERT(!m_csSoundArrowDown.IsEmpty());
	return m_csSoundArrowDown;
};

const char *CInterfaceResMgr::GetSoundArrowLeft()
{
	if (m_csSoundArrowLeft.IsEmpty())
	{
		m_csSoundArrowLeft = g_pClientButeMgr->GetInterfaceAttributeString("ArrowLeftSound");
	}
	_ASSERT(!m_csSoundArrowLeft.IsEmpty());
	return m_csSoundArrowLeft;
};

const char *CInterfaceResMgr::GetSoundArrowRight()
{
	if (m_csSoundArrowRight.IsEmpty())
	{
		m_csSoundArrowRight = g_pClientButeMgr->GetInterfaceAttributeString("ArrowRightSound");
	}
	_ASSERT(!m_csSoundArrowRight.IsEmpty());
	return m_csSoundArrowRight;
};



const char *CInterfaceResMgr::GetObjectiveAddedSound()
{
	if (m_csSoundObjAdd.IsEmpty())
	{
		m_csSoundObjAdd = g_pClientButeMgr->GetInterfaceAttributeString("ObjAddSound");
	}
	_ASSERT(!m_csSoundObjAdd.IsEmpty());
	return m_csSoundObjAdd;
};

const char *CInterfaceResMgr::GetObjectiveRemovedSound()
{
	if (m_csSoundObjRemove.IsEmpty())
	{
		m_csSoundObjRemove = g_pClientButeMgr->GetInterfaceAttributeString("ObjRemoveSound");
	}
	_ASSERT(!m_csSoundObjRemove.IsEmpty());
	return m_csSoundObjRemove;
};

const char *CInterfaceResMgr::GetObjectiveCompletedSound()
{
	if (m_csSoundObjComplete.IsEmpty())
	{
		m_csSoundObjComplete = g_pClientButeMgr->GetInterfaceAttributeString("ObjCompleteSound");
	}
	_ASSERT(!m_csSoundObjComplete.IsEmpty());
	return m_csSoundObjComplete;
};


// Creates a surface just large enough for the string.
// You can make the surface a little larger with extraPixelsX and extraPixelsY.
HSURFACE CInterfaceResMgr::CreateSurfaceFromString(CLTGUIFont *pFont, HSTRING hString, HLTCOLOR hBackColor,
												int extraPixelsX, int extraPixelsY, int nWidth)
{
    LTIntPt sz;
	if (nWidth > 0)
		sz = pFont->GetTextExtentsFormat(hString,nWidth);
	else
		sz = pFont->GetTextExtents(hString);

    LTRect rect;
	rect.left = 0;
	rect.top = 0;
	rect.right = sz.x+extraPixelsX;
	rect.bottom = sz.y+extraPixelsY;

    HSURFACE hSurf  = g_pLTClient->CreateSurface(sz.x+extraPixelsX,sz.y+extraPixelsY);
#ifdef NOLFSRC_MODERN
	// M-P5-33: an empty string has no size, and the engine makes no
	// surface for it; there is then nothing to fill or draw
	if (!hSurf) return LTNULL;
#endif
    g_pLTClient->FillRect(hSurf,&rect,hBackColor);
	if (nWidth > 0)
		pFont->DrawFormat(hString, hSurf,extraPixelsX/2,extraPixelsY/2,nWidth,kWhite);
	else
		pFont->Draw(hString, hSurf,extraPixelsX/2,extraPixelsY/2,LTF_JUSTIFY_LEFT,kWhite);

	return hSurf;

}

HSURFACE CInterfaceResMgr::CreateSurfaceFromString(CLTGUIFont *pFont, int nStringId, HLTCOLOR hBackColor,
												int extraPixelsX, int extraPixelsY, int nWidth)
{
    HSTRING hString = g_pLTClient->FormatString(nStringId);
#ifdef NOLFSRC_MODERN
	// fixed: free the string before the return, not after it (RETAIL_BUGS.md)
	HSURFACE hSurf = CreateSurfaceFromString(pFont, hString, hBackColor, extraPixelsX, extraPixelsY, nWidth);
    g_pLTClient->FreeString(hString);
	return hSurf;
#else
	return CreateSurfaceFromString(pFont, hString, hBackColor, extraPixelsX, extraPixelsY, nWidth);
    g_pLTClient->FreeString(hString);
#endif
}

HSURFACE CInterfaceResMgr::CreateSurfaceFromString(CLTGUIFont *pFont, char *lpszString, HLTCOLOR hBackColor,
												int extraPixelsX, int extraPixelsY, int nWidth)
{
    HSTRING hString = g_pLTClient->CreateString(lpszString);
#ifdef NOLFSRC_MODERN
	// fixed: free the string before the return, not after it (RETAIL_BUGS.md)
	HSURFACE hSurf = CreateSurfaceFromString(pFont, hString, hBackColor, extraPixelsX, extraPixelsY, nWidth);
    g_pLTClient->FreeString(hString);
	return hSurf;
#else
	return CreateSurfaceFromString(pFont, hString, hBackColor, extraPixelsX, extraPixelsY, nWidth);
    g_pLTClient->FreeString(hString);
#endif
}



LTBOOL CInterfaceResMgr::SetupFont(CLTGUIFont *pFont, LTBOOL bBlend, uint32 dwFlags)
{

	LITHFONTCREATESTRUCT lithFont;
	lithFont.szFontBitmap = g_szFontName;
	lithFont.nGroupFlags = dwFlags;
	if (bBlend)
	{
		lithFont.bChromaKey = LTFALSE;
		lithFont.hTransColor = kBlack;
	}
	else
	{
		lithFont.bChromaKey = LTTRUE;
		lithFont.hTransColor = SETRGB(255,0,255);
	}
    if ( !pFont->Init(g_pLTClient, &lithFont) )
	{
		char szString[512];
		sprintf(szString, "Cannot load font: %s", g_szFontName);
        g_pLTClient->CPrint(szString);

        return LTFALSE;
	}

    return LTTRUE;
}
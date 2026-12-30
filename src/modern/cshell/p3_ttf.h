// p3_ttf.h -- the menus' text from TrueType fonts (MODERN.md, M-P3-24,
// M-P3-25). Compiled only into the modern build.
//
// The game's menu fonts are bitmaps drawn for a 640x480 screen; scaled up
// (M-P3-23) they are soft and blocky. With TrueTypeFonts 1 the menu fonts are
// drawn instead from TrueType fonts, at the size the screen needs. The
// retail menu fonts have three looks, and each gets a face:
//
//   - medium and large: AdLib, the retail face (a freeware AdLib, by
//     A. Carr);
//   - title: Anton, near to the retail condensed heavy grotesque;
//   - small and help: Noto Sans Mono, near to the retail small font, a
//     narrow sans of one width.
//
// The developer console (M-P3-25) is in Noto Sans Mono too. The message
// font (messages, subtitles, mission text, objectives, scores: the retail
// MsgFontFore.pcx, a plain bold grotesque) is in Liberation Sans Bold, at
// the HUD's scale (M-P3-12) and not the menu scale. The chooser font (the
// weapon and ammo choosers' names and counts, the sunglasses' mode: the
// retail HUD_chooser.pcx, a bold serif) is in Liberation Serif Bold, at the
// HUD's scale too. The HUD's numbers (the health, armour and ammo counts:
// the retail NumberFontFore.pcx, a bold grotesque) are in Liberation Sans
// Bold, at the HUD's scale.
//
// Each font is fitted to its retail bitmap font: its cell is the retail
// image's height times the menu scale, its capitals are as tall as the
// retail capitals, its baseline is on the retail baseline, and a line of
// text is not wider than the retail font makes it (the glyphs are made
// narrower, then smaller, when the face is wider).
//
// Our fonts are in nolfsrc.rez, in INTERFACE\FONTS\TTF\: AdLib.ttf
// (freeware), and with their licences (SIL Open Font License 1.1)
// Anton-Regular.ttf, Anton-OFL.txt, NotoSansMono-Regular.ttf,
// NotoSansMono-OFL.txt, LiberationSans-Bold.ttf, LiberationSerif-Bold.ttf,
// Liberation-OFL.txt. The game reads them
// through the engine's file functions, and adds them for its own process
// only, from memory (AddFontMemResourceEx): no font file is written or
// installed.
//
// The face name comes from the file's name table.
//
// Windows draws the glyphs, white on black and antialiased, onto a sheet the
// game's bitmap-font code then draws from as it does from its own images.

#ifndef P3_TTF_H
#define P3_TTF_H

class CLTGUIFont;

// The retail menu fonts, in CInterfaceResMgr's order; then the message
// font, the chooser font and the HUD's numbers' font.
enum
{
	P3_TTF_SMALL = 0,
	P3_TTF_MEDIUM,
	P3_TTF_LARGE,
	P3_TTF_HELP,
	P3_TTF_TITLE,
	P3_TTF_MENU_FONTS,
	P3_TTF_MSG = P3_TTF_MENU_FONTS,
	P3_TTF_CHOOSER,
	P3_TTF_HUD,
	P3_TTF_FONTS
};

// Whether the menus use the TrueType fonts (TrueTypeFonts, and the font files
// loaded): nonzero if so.
int         P3_TTF_Enabled();

// The text whose width in the retail font limits the TrueType font's
// width (P3_TTF_MakeFont's nRetailWidth).
const char *P3_TTF_Sample();

// Font nWhich (P3_TTF_SMALL ... P3_TTF_HUD) remade from its TrueType
// face for the scale fScale (the menu scale; the HUD scale for P3_TTF_MSG,
// P3_TTF_CHOOSER and P3_TTF_HUD). nRetailHeight is the retail bitmap font's height,
// nRetailWidth the width of P3_TTF_Sample() in it (both at scale 1; 0 for
// no width limit). bWholeInk: each glyph is as wide as its ink, which can
// reach past its step (a bold made from a regular face does), and steps by
// that (for a lone glyph that must not be cut, as the weapon hotkey
// numbers). False when the TrueType fonts are not in use or the font could
// not be drawn; the font is then as it was.
bool        P3_TTF_MakeFont(CLTGUIFont *pFont, int nWhich, float fScale,
							int nRetailHeight, int nRetailWidth, const char *szRefName,
							bool bWholeInk = false);

// M-P3-25: the developer console's font (M-P2-01), Noto Sans Mono at a size
// for nScreenHeight, remade when that changes; NULL when the TrueType fonts
// are not in use (TrueTypeFonts 0) or it could not be drawn, and the console then
// uses the small font.
CLTGUIFont *P3_TTF_ConsoleFont(int nScreenHeight);

#endif // P3_TTF_H

// p3_check.h -- the check boxes and check marks of the menus and the HUD,
// drawn sharp at any scale (MODERN.md, M-P3-31). Compiled only into the
// modern build.
//
// In retail they are small bitmaps: INTERFACE\check-on.pcx and
// check-off.pcx (32x32: the mission list, the objectives, the multiplayer
// summary), small_check-on.pcx and small_check-off.pcx, slot_full.pcx,
// slot_empty.pcx and slot_lock.pcx (16x16: the mission list and the
// equipment selection pages), and HUDcheck-on.pcx and HUDcheck-off.pcx
// (32x32, white on black: the objectives in play). Made larger with the
// text, their pixels show.
//
// Here each is a set of shapes traced from the bitmap (the box's frame, the
// tick's or the cross's strokes, each in its colour), in the bitmap's own
// pixel units, drawn antialiased at the scale: the same size and place as
// the bitmap at that scale, and the same look.

#ifndef P3_CHECK_H
#define P3_CHECK_H

// Whether szBitmap (a path as the game gives it, e.g.
// "interface\\check-on.pcx") is one of the bitmaps above.
LTBOOL      P3_IsCheck(const char *szBitmap);

// Draw the check bitmap szBitmap at fScale with its top-left corner at the
// screen point x, y. False (nothing drawn) if it is not one of the bitmaps
// above, or if it could not be made.
LTBOOL      P3_CheckDraw(HSURFACE hDest, const char *szBitmap, int x, int y, float fScale);

// The check bitmap szBitmap at fScale as one surface: its colours on black
// (for the HUD's white-on-black checks, which are drawn as a mask). LTNULL
// if it is not one of the bitmaps above, or if it could not be made. The
// surface is the module's: do not free it.
HSURFACE    P3_CheckSurface(const char *szBitmap, float fScale);

#endif // P3_CHECK_H

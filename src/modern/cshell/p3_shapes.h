// p3_shapes.h -- small interface bitmaps of plain shapes, drawn sharp at
// any scale (MODERN.md, M-P3-31, M-P3-33). Compiled only into the modern
// build.
//
// In retail these are small bitmaps. Made larger with the text, their
// pixels show:
//
//   - the check boxes and check marks (M-P3-31): INTERFACE\check-on.pcx
//     and check-off.pcx (32x32: the mission list, the objectives, the
//     multiplayer summary), small_check-on.pcx and small_check-off.pcx,
//     slot_full.pcx, slot_empty.pcx and slot_lock.pcx (16x16: the mission
//     list and the equipment selection pages), and HUDcheck-on.pcx and
//     HUDcheck-off.pcx (32x32, white on black: the objectives in play);
//   - the scroll arrows (M-P3-33): ArrowUp.pcx and ArrowDn.pcx (24x24: a
//     folder's long pages, e.g. Configure controls, Select mission) and
//     ListArrowUp.pcx and ListArrowDn.pcx (18x24: list controls), black,
//     with their highlighted (H: white) and disabled (D: empty) forms.
//   - the sliders' arrows (M-P3-33): slider_left.pcx and slider_right.pcx
//     (20x15), with their highlighted (_h) and disabled (_d) forms.
//
// Here each is a set of shapes traced from the bitmap (a frame, strokes,
// polygons, each in its colour), in the bitmap's own pixel units, drawn
// antialiased at the scale: the same size and place as the bitmap at that
// scale, and the same look.

#ifndef P3_SHAPES_H
#define P3_SHAPES_H

// Draw the bitmap szBitmap (a path as the game gives it, e.g.
// "interface\\check-on.pcx") at fScale with its top-left corner at the
// screen point x, y, from its shapes. False (nothing drawn) if it is not
// one of the bitmaps above, or if it could not be made.
LTBOOL      P3_ShapeDraw(HSURFACE hDest, const char *szBitmap, int x, int y, float fScale);

// The bitmap szBitmap at fScale as one surface: its colours on black (for
// the HUD's white-on-black checks, which are drawn as a mask). LTNULL if it
// is not one of the bitmaps above, or if it could not be made. The surface
// is the module's: do not free it.
HSURFACE    P3_ShapeSurface(const char *szBitmap, float fScale);

#endif // P3_SHAPES_H

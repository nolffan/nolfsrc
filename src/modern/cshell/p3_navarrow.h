// p3_navarrow.h -- the menus' Back and Continue arrows, drawn in 2D at the
// screen's resolution (MODERN.md, M-P3-29). Compiled only into the modern
// build.
//
// In retail each folder's Back (or OK) and Continue item is two things: the
// text, which is the control, and an arrow behind it. The arrow is a 3D
// sprite (FX.txt ArrowBackSpr1, ArrowContinueSpr1), a half-transparent
// white arrow, with a white bitmap of the same arrow
// (INTERFACE\BackArrow.pcx, NextArrow.pcx) drawn over it while the item is
// selected. Only the text takes the mouse: a click on the arrow does nothing
// (issue #60).
//
// Here the arrow is a polygon in the shape of the retail bitmap's outline
// (61x51 layout units), drawn antialiased at the menu scale: half-
// transparent white, and opaque white while the item is selected, as in
// retail. The folder draws it in place of the sprite and the bitmap, and the
// item takes the mouse over the arrow and the text together.

#ifndef P3_NAVARROW_H
#define P3_NAVARROW_H

class CLTGUICtrl;

// The arrow's box, in layout units, with its top-left corner at pos.
LTRect      P3_NavArrowBox(LTIntPt pos);

// Draw the arrow (bNext: Continue's, which points right) with its box's
// top-left corner at the layout point pos.
void        P3_NavArrowDraw(HSURFACE hDest, LTBOOL bNext, LTIntPt pos, LTBOOL bSelected);

// Whether a mouse point (as the folders get it) is on the item: its text
// (the control, drawn at its layout position) or its arrow at pos.
LTBOOL      P3_PointOnNav(CLTGUICtrl *pCtrl, LTIntPt pos, int x, int y);

#endif // P3_NAVARROW_H

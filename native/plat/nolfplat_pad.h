// nolfplat_pad.h -- the controller and the touch controls (nolfplat_pad.cpp).
#ifndef NOLFPLAT_PAD_H
#define NOLFPLAT_PAD_H

// The touch controls over the picture: triangles, in OpenGL's -1..1, white
// at an opacity. How many corners there are; 0: nothing to draw.
struct PlatOverlayVertex { float x, y, a; };
int  plat_TouchOverlay(int w, int h, const PlatOverlayVertex** ppVerts);

// Before the window: the hints; after SDL starts: the controllers
void plat_InitPad();
// A finger as the mouse, in the window's coordinates: 1 down, 0 moved, -1 up
void plat_FingerMouse(int x, int y, int nButton);
// NOLF_TOUCH: the mouse is a finger, and nothing else
bool plat_MouseIsFinger();
// The view turned, as by that much of the mouse (nolfplat_dinput.cpp)
void plat_MouseLook(int dx, int dy);
// Whether the mouse can be held in the window, giving motion only. Under
// WSL it cannot: every move there is measured from where it was held, which
// drags the view towards the Windows cursor.
bool plat_CanHoldMouse();

#endif

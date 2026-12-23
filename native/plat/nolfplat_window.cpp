// nolfplat_window.cpp -- the engine's window on SDL2: the window class,
// CreateWindowEx, the message loop, the keyboard's and mouse's state, the
// cursor, and the little of GDI the engine draws its system fonts with.
//
// The engine (clientwin.cpp) runs the Windows way: a window procedure,
// PeekMessage/TranslateMessage/DispatchMessage, WM_ACTIVATEAPP to drop and
// rebuild the renderer, WM_KEYDOWN/WM_CHAR for its console; the game hooks
// the procedure (SetWindowLong(GWL_WNDPROC)) for the menus' mouse and text.
// So here the window keeps a procedure, and SDL's events become those
// messages, in the window's coordinates scaled to the size the game draws
// at (plat_SetDrawSize).

#include "nolfplat.h"
#include "nolfplat_pad.h"

#include <SDL.h>
#include <SDL_syswm.h>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <vector>

// ---- the window ---------------------------------------------------------------------------

struct PlatWindow {
    SDL_Window* pSDL;
    WNDPROC     pProc;
    std::string sTitle;
    LONG        nStyle;
    LONG_PTR    nUserData;
};

static std::map<std::string, WNDCLASS> s_Classes;       // by name, lower case
static PlatWindow*    s_pMain;
static std::deque<MSG> s_Queue;
static std::vector<PlatEventHook> s_Hooks;
static int            s_nDrawW = 640, s_nDrawH = 480;   // what the game draws at
static int            s_nShowCursor;                    // ShowCursor's count
static bool           s_bQuitPosted;
static int            s_nQuitCode;
static POINT          s_LastMouse;                      // in draw coordinates
static Uint32         s_nButtons;

static PlatWindow s_Desktop;                            // GetDesktopWindow's
#define DESKTOP_HWND ((HWND)&s_Desktop)

SDL_Window* plat_SDLWindow() { return s_pMain ? s_pMain->pSDL : NULL; }
HWND        plat_MainWindow() { return (HWND)s_pMain; }
void        plat_AddEventHook(PlatEventHook fn) { s_Hooks.push_back(fn); }

// The renderer tells the window the size it draws at, for the mouse.
extern "C" void plat_SetDrawSize(int w, int h)
{
    if (w > 0 && h > 0)
    {
        s_nDrawW = w;
        s_nDrawH = h;
    }
}

static void plat_InitSDL()
{
    static bool s_bInit;
    if (s_bInit)
        return;
    s_bInit = true;
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    // OpenGL ES through EGL and libGLESv2, as on a phone (the renderer
    // calls GLES functions directly)
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    // fingers come as themselves (nolfplat_pad.cpp), not as a mouse
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) < 0)
        plat_Log("nolf: SDL_Init: %s", SDL_GetError());
    plat_InitPad();
}

// SDL's window coordinates to the game's (the frame is drawn at the draw
// size and scaled onto the window keeping its proportions, gles_device.cpp).
static void plat_ToDraw(int wx, int wy, int* px, int* py)
{
    int ww = s_nDrawW, wh = s_nDrawH;
    if (s_pMain && s_pMain->pSDL)
        SDL_GetWindowSize(s_pMain->pSDL, &ww, &wh);
    int w = ww, h = (int)((long long)ww * s_nDrawH / s_nDrawW);
    if (h > wh)
    {
        h = wh;
        w = (int)((long long)wh * s_nDrawW / s_nDrawH);
    }
    int x0 = (ww - w) / 2, y0 = (wh - h) / 2;
    int x = w ? (int)((long long)(wx - x0) * s_nDrawW / w) : 0;
    int y = h ? (int)((long long)(wy - y0) * s_nDrawH / h) : 0;
    *px = x < 0 ? 0 : x >= s_nDrawW ? s_nDrawW - 1 : x;
    *py = y < 0 ? 0 : y >= s_nDrawH ? s_nDrawH - 1 : y;
}

ATOM RegisterClass(const WNDCLASS* pClass)
{
    std::string name = pClass->lpszClassName ? (LPCSTR)pClass->lpszClassName : "";
    for (size_t i = 0; i < name.size(); i++)
        name[i] = (char)tolower((unsigned char)name[i]);
    s_Classes[name] = *pClass;
    return 1;
}

BOOL UnregisterClass(LPCSTR, HINSTANCE) { return TRUE; }

HWND CreateWindowEx(DWORD, LPCSTR pClass, LPCSTR pTitle, DWORD dwStyle, int x, int y, int w, int h, HWND, HMENU,
                    HINSTANCE, LPVOID)
{
    plat_InitSDL();
    std::string name = pClass ? pClass : "";
    for (size_t i = 0; i < name.size(); i++)
        name[i] = (char)tolower((unsigned char)name[i]);
    PlatWindow* pw = new PlatWindow;
    pw->pProc = s_Classes.count(name) ? (WNDPROC)s_Classes[name].lpfnWndProc : DefWindowProc;
    pw->sTitle = pTitle ? pTitle : "";
    pw->nStyle = (LONG)dwStyle;
    pw->nUserData = 0;
    (void)x;
    (void)y;
    // The renderer sizes it for the mode (plat_OpenWindow); OpenGL ES, as
    // the renderer draws with
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    pw->pSDL = SDL_CreateWindow(pw->sTitle.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                w > 0 ? w : 640, h > 0 ? h : 480,
                                SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!pw->pSDL)
    {
        plat_Log("nolf: SDL_CreateWindow: %s", SDL_GetError());
        delete pw;
        return NULL;
    }
    if (!s_pMain)
        s_pMain = pw;
#ifndef __ANDROID__                     // (it brings up the keyboard)
    SDL_StartTextInput();
#endif
    return (HWND)pw;
}

BOOL DestroyWindow(HWND hWnd)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw || hWnd == DESKTOP_HWND)
        return FALSE;
    if (pw->pProc)
        CallWindowProc(pw->pProc, hWnd, WM_DESTROY, 0, 0);
    if (pw->pSDL)
        SDL_DestroyWindow(pw->pSDL);
    pw->pSDL = NULL;
    if (pw == s_pMain)
        s_pMain = NULL;
    // the engine still names the window after destroying it: kept
    return TRUE;
}

BOOL ShowWindow(HWND hWnd, int nCmd)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw || !pw->pSDL)
        return FALSE;
    switch (nCmd)
    {
    case SW_HIDE:       SDL_HideWindow(pw->pSDL); break;
    case SW_MINIMIZE:   SDL_MinimizeWindow(pw->pSDL); break;
    case SW_MAXIMIZE:   SDL_MaximizeWindow(pw->pSDL); break;
    case SW_RESTORE:    SDL_RestoreWindow(pw->pSDL); break;
    default:            SDL_ShowWindow(pw->pSDL); SDL_RaiseWindow(pw->pSDL); break;
    }
    return TRUE;
}

BOOL UpdateWindow(HWND) { return TRUE; }
BOOL InvalidateRect(HWND, const RECT*, BOOL) { return TRUE; }
BOOL IsWindow(HWND hWnd) { return hWnd && ((PlatWindow*)hWnd)->pSDL; }
BOOL IsWindowVisible(HWND hWnd)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    return pw && pw->pSDL && (SDL_GetWindowFlags(pw->pSDL) & SDL_WINDOW_SHOWN);
}
BOOL IsIconic(HWND hWnd)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    return pw && pw->pSDL && (SDL_GetWindowFlags(pw->pSDL) & SDL_WINDOW_MINIMIZED);
}
HWND GetParent(HWND) { return NULL; }
HWND GetDesktopWindow(void) { return DESKTOP_HWND; }
HWND FindWindow(const char*, const char*) { return NULL; }
HWND GetFocus(void) { return (HWND)s_pMain; }
HWND SetFocus(HWND hWnd) { return hWnd; }
BOOL SetForegroundWindow(HWND) { return TRUE; }
HWND GetForegroundWindow(void)
{
    return s_pMain && s_pMain->pSDL && (SDL_GetWindowFlags(s_pMain->pSDL) & SDL_WINDOW_INPUT_FOCUS) ? (HWND)s_pMain : NULL;
}
HWND SetCapture(HWND hWnd) { return hWnd; }
BOOL ReleaseCapture(void) { return TRUE; }

static void plat_DisplayRect(RECT* pRect)
{
    plat_InitSDL();
    SDL_Rect r = { 0, 0, 640, 480 };
    SDL_GetDisplayBounds(0, &r);
    pRect->left = r.x;
    pRect->top = r.y;
    pRect->right = r.x + r.w;
    pRect->bottom = r.y + r.h;
}

BOOL GetWindowRect(HWND hWnd, RECT* pRect)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pRect)
        return FALSE;
    if (hWnd == DESKTOP_HWND || !pw || !pw->pSDL)
    {
        plat_DisplayRect(pRect);
        return TRUE;
    }
    int x, y, w, h;
    SDL_GetWindowPosition(pw->pSDL, &x, &y);
    SDL_GetWindowSize(pw->pSDL, &w, &h);
    pRect->left = x;
    pRect->top = y;
    pRect->right = x + w;
    pRect->bottom = y + h;
    return TRUE;
}

// The client area is the size the game draws at: its mouse coordinates
// and its cursor live there.
BOOL GetClientRect(HWND hWnd, RECT* pRect)
{
    if (!pRect)
        return FALSE;
    if (hWnd == DESKTOP_HWND)
        return GetWindowRect(hWnd, pRect);
    pRect->left = pRect->top = 0;
    pRect->right = s_nDrawW;
    pRect->bottom = s_nDrawH;
    return TRUE;
}

BOOL SetWindowPos(HWND hWnd, HWND, int x, int y, int w, int h, UINT nFlags)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw || !pw->pSDL)
        return FALSE;
    if (!(nFlags & SWP_NOSIZE) && w > 0 && h > 0)
        SDL_SetWindowSize(pw->pSDL, w, h);
    if (!(nFlags & SWP_NOMOVE))
        SDL_SetWindowPosition(pw->pSDL, x, y);
    if (nFlags & SWP_SHOWWINDOW)
        SDL_ShowWindow(pw->pSDL);
    return TRUE;
}

BOOL MoveWindow(HWND hWnd, int x, int y, int w, int h, BOOL) { return SetWindowPos(hWnd, NULL, x, y, w, h, 0); }

LONG GetWindowLong(HWND hWnd, int nIndex) { return (LONG)GetWindowLongPtr(hWnd, nIndex); }
LONG SetWindowLong(HWND hWnd, int nIndex, LONG nValue) { return (LONG)SetWindowLongPtr(hWnd, nIndex, (LONG_PTR)(uintptr_t)(DWORD)nValue); }

LONG_PTR GetWindowLongPtr(HWND hWnd, int nIndex)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw)
        return 0;
    switch (nIndex)
    {
    case GWL_WNDPROC:  return (LONG_PTR)pw->pProc;
    case GWL_STYLE:    return pw->nStyle;
    case GWL_USERDATA: return pw->nUserData;
    default:           return 0;
    }
}

LONG_PTR SetWindowLongPtr(HWND hWnd, int nIndex, LONG_PTR nValue)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw)
        return 0;
    LONG_PTR old = GetWindowLongPtr(hWnd, nIndex);
    switch (nIndex)
    {
    case GWL_WNDPROC:  pw->pProc = (WNDPROC)nValue; break;
    case GWL_STYLE:    pw->nStyle = (LONG)nValue; break;
    case GWL_USERDATA: pw->nUserData = nValue; break;
    default:           break;
    }
    return old;
}

int GetWindowText(HWND hWnd, char* pBuf, int nMax)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pBuf || nMax <= 0)
        return 0;
    snprintf(pBuf, (size_t)nMax, "%s", pw ? pw->sTitle.c_str() : "");
    return (int)strlen(pBuf);
}

BOOL SetWindowText(HWND hWnd, const char* pText)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw)
        return FALSE;
    pw->sTitle = pText ? pText : "";
    if (pw->pSDL)
        SDL_SetWindowTitle(pw->pSDL, pw->sTitle.c_str());
    return TRUE;
}

BOOL AdjustWindowRect(RECT*, DWORD, BOOL) { return TRUE; }

// Screen coordinates are the client's: the game never sees the desktop.
BOOL ClientToScreen(HWND, POINT*) { return TRUE; }
BOOL ScreenToClient(HWND, POINT*) { return TRUE; }
int  MapWindowPoints(HWND, HWND, POINT*, UINT) { return 0; }

DWORD GetClassLong(HWND, int) { return 0; }
DWORD SetClassLong(HWND, int, LONG) { return 0; }

// ---- messages -----------------------------------------------------------------------------

LRESULT CallWindowProc(FARPROC pProc, HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    return pProc ? NOLF_CALL((WNDPROC)pProc, hWnd, nMsg, wParam, lParam) : 0;
}

LRESULT DefWindowProc(HWND hWnd, UINT nMsg, WPARAM, LPARAM)
{
    if (nMsg == WM_CLOSE)
        DestroyWindow(hWnd);
    return 0;
}

LRESULT SendMessage(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    PlatWindow* pw = (PlatWindow*)hWnd;
    if (!pw || hWnd == DESKTOP_HWND || !pw->pProc)
        return nMsg >= LB_ADDSTRING && nMsg <= LB_GETCOUNT ? LB_ERR : 0;
    return CallWindowProc(pw->pProc, hWnd, nMsg, wParam, lParam);
}

BOOL PostMessage(HWND hWnd, UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    MSG m;
    memset(&m, 0, sizeof(m));
    m.hwnd = hWnd;
    m.message = nMsg;
    m.wParam = wParam;
    m.lParam = lParam;
    m.time = GetTickCount();
    s_Queue.push_back(m);
    return TRUE;
}

void PostQuitMessage(int nExitCode)
{
    s_bQuitPosted = true;
    s_nQuitCode = nExitCode;
}

static void plat_Post(UINT nMsg, WPARAM wParam, LPARAM lParam)
{
    if (s_pMain)
        PostMessage((HWND)s_pMain, nMsg, wParam, lParam);
}

static LPARAM plat_MouseLParam(int x, int y) { return (LPARAM)((WORD)x | ((DWORD)(WORD)y << 16)); }

static WPARAM plat_MouseKeys()
{
    WPARAM k = 0;
    if (s_nButtons & SDL_BUTTON_LMASK)
        k |= MK_LBUTTON;
    if (s_nButtons & SDL_BUTTON_RMASK)
        k |= MK_RBUTTON;
    if (s_nButtons & SDL_BUTTON_MMASK)
        k |= MK_MBUTTON;
    SDL_Keymod mod = SDL_GetModState();
    if (mod & KMOD_SHIFT)
        k |= MK_SHIFT;
    if (mod & KMOD_CTRL)
        k |= MK_CONTROL;
    return k;
}

void plat_FingerMouse(int wx, int wy, int nButton)
{
    int x, y;
    plat_ToDraw(wx, wy, &x, &y);
    s_LastMouse.x = x;
    s_LastMouse.y = y;
    if (nButton)
        s_nButtons = nButton > 0 ? SDL_BUTTON_LMASK : 0;
    plat_Post(WM_MOUSEMOVE, plat_MouseKeys(), plat_MouseLParam(x, y));
    if (nButton)
        plat_Post(nButton > 0 ? WM_LBUTTONDOWN : WM_LBUTTONUP, plat_MouseKeys(), plat_MouseLParam(x, y));
}

// One SDL event as the messages Windows would have sent.
static void plat_Translate(const SDL_Event& e)
{
    if (plat_MouseIsFinger() && e.type >= SDL_MOUSEMOTION && e.type <= SDL_MOUSEWHEEL)
        return;
    switch (e.type)
    {
    case SDL_QUIT:
        plat_Post(WM_CLOSE, 0, 0);
        break;

    case SDL_WINDOWEVENT:
        switch (e.window.event)
        {
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            plat_Post(WM_ACTIVATEAPP, TRUE, 0);
            break;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            // NOLF_KEEPFOCUS=1 keeps the game running in the background
            // (handy with a debugger); the engine otherwise drops its
            // renderer on losing focus, as on Windows
            if (!getenv("NOLF_KEEPFOCUS"))
                plat_Post(WM_ACTIVATEAPP, FALSE, 0);
            break;
        case SDL_WINDOWEVENT_CLOSE:
            plat_Post(WM_CLOSE, 0, 0);
            break;
        default:
            break;
        }
        break;

    case SDL_KEYDOWN:
    case SDL_KEYUP:
    {
        int vk = plat_SDLToVK(e.key.keysym.scancode, e.key.keysym.sym);
        if (!vk)
            break;
        int dik = plat_SDLToDIK(e.key.keysym.scancode);
        bool bDown = e.type == SDL_KEYDOWN;
        bool bAlt = (e.key.keysym.mod & KMOD_ALT) != 0;
        LPARAM lp = 1 | ((LPARAM)(dik & 0xff) << 16) | ((dik & 0x80) ? (1 << 24) : 0);
        if (bAlt)
            lp |= 1 << 29;
        if (bDown && e.key.repeat)
            lp |= 1 << 30;
        if (!bDown)
            lp |= (1 << 30) | (1u << 31);
        plat_Post(bAlt && vk != VK_MENU ? (bDown ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (bDown ? WM_KEYDOWN : WM_KEYUP),
                  (WPARAM)vk, lp);
        // the control characters TranslateMessage makes of these keys
        if (bDown && !bAlt)
        {
            int c = 0;
            switch (e.key.keysym.sym)
            {
            case SDLK_RETURN: case SDLK_KP_ENTER: c = '\r'; break;
            case SDLK_BACKSPACE: c = '\b'; break;
            case SDLK_TAB: c = '\t'; break;
            case SDLK_ESCAPE: c = 27; break;
            default:
                if ((e.key.keysym.mod & KMOD_CTRL) && e.key.keysym.sym >= 'a' && e.key.keysym.sym <= 'z')
                    c = e.key.keysym.sym - 'a' + 1;
                break;
            }
            if (c)
                plat_Post(WM_CHAR, (WPARAM)c, lp & 0xffff);
        }
        break;
    }

    case SDL_TEXTINPUT:
    {
        // UTF-8 to the game's single-byte text: Latin-1, '?' beyond
        const unsigned char* p = (const unsigned char*)e.text.text;
        while (*p)
        {
            unsigned c = *p++;
            if (c >= 0xC0 && c < 0xE0 && *p)
                c = ((c & 0x1F) << 6) | (*p++ & 0x3F);
            else if (c >= 0xE0)
            {
                while (*p && (*p & 0xC0) == 0x80)
                    p++;
                c = '?';
            }
            plat_Post(WM_CHAR, (WPARAM)(c < 256 ? c : '?'), 1);
        }
        break;
    }

    case SDL_MOUSEMOTION:
    {
        int x, y;
        plat_ToDraw(e.motion.x, e.motion.y, &x, &y);
        s_LastMouse.x = x;
        s_LastMouse.y = y;
        s_nButtons = e.motion.state;
        plat_Post(WM_MOUSEMOVE, plat_MouseKeys(), plat_MouseLParam(x, y));
        break;
    }

    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    {
        int x, y;
        plat_ToDraw(e.button.x, e.button.y, &x, &y);
        s_LastMouse.x = x;
        s_LastMouse.y = y;
        s_nButtons = SDL_GetMouseState(NULL, NULL);
        bool bDown = e.type == SDL_MOUSEBUTTONDOWN;
        bool bDouble = bDown && e.button.clicks == 2;
        UINT msg = 0;
        if (e.button.button == SDL_BUTTON_LEFT)
            msg = bDown ? (bDouble ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN) : WM_LBUTTONUP;
        else if (e.button.button == SDL_BUTTON_RIGHT)
            msg = bDown ? (bDouble ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN) : WM_RBUTTONUP;
        else if (e.button.button == SDL_BUTTON_MIDDLE)
            msg = bDown ? WM_MBUTTONDOWN : WM_MBUTTONUP;
        if (msg)
            plat_Post(msg, plat_MouseKeys(), plat_MouseLParam(x, y));
        break;
    }

    case SDL_MOUSEWHEEL:
        plat_Post(WM_MOUSEWHEEL, (WPARAM)((DWORD)(WORD)(short)(e.wheel.y * 120) << 16) | plat_MouseKeys(),
                  plat_MouseLParam(s_LastMouse.x, s_LastMouse.y));
        break;

    default:
        break;
    }
}

void plat_PumpEvents()
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        for (size_t i = 0; i < s_Hooks.size(); i++)
            s_Hooks[i](&e);
        plat_Translate(e);
    }
}

BOOL PeekMessage(MSG* pMsg, HWND, UINT, UINT, UINT nRemove)
{
    if (s_Queue.empty())
        plat_PumpEvents();
    if (s_Queue.empty() && s_bQuitPosted)
    {
        memset(pMsg, 0, sizeof(*pMsg));
        pMsg->message = WM_QUIT;
        pMsg->wParam = (WPARAM)s_nQuitCode;
        if (nRemove & PM_REMOVE)
            s_bQuitPosted = false;
        return TRUE;
    }
    if (s_Queue.empty())
        return FALSE;
    *pMsg = s_Queue.front();
    if (nRemove & PM_REMOVE)
        s_Queue.pop_front();
    return TRUE;
}

BOOL GetMessage(MSG* pMsg, HWND hWnd, UINT nMin, UINT nMax)
{
    while (!PeekMessage(pMsg, hWnd, nMin, nMax, PM_REMOVE))
        SDL_WaitEventTimeout(NULL, 10);
    return pMsg->message != WM_QUIT;
}

// WM_CHAR comes from SDL's text events already (plat_Translate).
BOOL TranslateMessage(const MSG*) { return TRUE; }

LRESULT DispatchMessage(const MSG* pMsg)
{
    PlatWindow* pw = (PlatWindow*)(HWND)pMsg->hwnd;
    if (!pw || (HWND)pw == DESKTOP_HWND)
        return 0;
    return CallWindowProc(pw->pProc, pMsg->hwnd, pMsg->message, pMsg->wParam, pMsg->lParam);
}

HDC  BeginPaint(HWND, PAINTSTRUCT* p) { memset(p, 0, sizeof(*p)); return NULL; }
BOOL EndPaint(HWND, const PAINTSTRUCT*) { return TRUE; }

// ---- the keyboard ---------------------------------------------------------------------------

// Windows' virtual keys from SDL's: letters and digits are their own
// characters; the rest from a table.
int plat_SDLToVK(int sc, int key)
{
    if (key >= 'a' && key <= 'z')
        return key - 'a' + 'A';
    if (key >= '0' && key <= '9')
        return key;
    switch (sc)
    {
    case SDL_SCANCODE_BACKSPACE: return VK_BACK;
    case SDL_SCANCODE_TAB: return VK_TAB;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return VK_RETURN;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return VK_SHIFT;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return VK_CONTROL;
    case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return VK_MENU;
    case SDL_SCANCODE_PAUSE: return VK_PAUSE;
    case SDL_SCANCODE_CAPSLOCK: return VK_CAPITAL;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: return VK_ESCAPE;   // Android's Back
    case SDL_SCANCODE_SPACE: return VK_SPACE;
    case SDL_SCANCODE_PAGEUP: return VK_PRIOR;
    case SDL_SCANCODE_PAGEDOWN: return VK_NEXT;
    case SDL_SCANCODE_END: return VK_END;
    case SDL_SCANCODE_HOME: return VK_HOME;
    case SDL_SCANCODE_LEFT: return VK_LEFT;
    case SDL_SCANCODE_UP: return VK_UP;
    case SDL_SCANCODE_RIGHT: return VK_RIGHT;
    case SDL_SCANCODE_DOWN: return VK_DOWN;
    case SDL_SCANCODE_PRINTSCREEN: return VK_SNAPSHOT;
    case SDL_SCANCODE_INSERT: return VK_INSERT;
    case SDL_SCANCODE_DELETE: return VK_DELETE;
    case SDL_SCANCODE_LGUI: return VK_LWIN;
    case SDL_SCANCODE_RGUI: return VK_RWIN;
    case SDL_SCANCODE_APPLICATION: return VK_APPS;
    case SDL_SCANCODE_KP_0: return VK_NUMPAD0;
    case SDL_SCANCODE_KP_1: return VK_NUMPAD1;
    case SDL_SCANCODE_KP_2: return VK_NUMPAD2;
    case SDL_SCANCODE_KP_3: return VK_NUMPAD3;
    case SDL_SCANCODE_KP_4: return VK_NUMPAD4;
    case SDL_SCANCODE_KP_5: return VK_NUMPAD5;
    case SDL_SCANCODE_KP_6: return VK_NUMPAD6;
    case SDL_SCANCODE_KP_7: return VK_NUMPAD7;
    case SDL_SCANCODE_KP_8: return VK_NUMPAD8;
    case SDL_SCANCODE_KP_9: return VK_NUMPAD9;
    case SDL_SCANCODE_KP_MULTIPLY: return VK_MULTIPLY;
    case SDL_SCANCODE_KP_PLUS: return VK_ADD;
    case SDL_SCANCODE_KP_MINUS: return VK_SUBTRACT;
    case SDL_SCANCODE_KP_PERIOD: return VK_DECIMAL;
    case SDL_SCANCODE_KP_DIVIDE: return VK_DIVIDE;
    case SDL_SCANCODE_NUMLOCKCLEAR: return VK_NUMLOCK;
    case SDL_SCANCODE_SCROLLLOCK: return VK_SCROLL;
    case SDL_SCANCODE_SEMICOLON: return 0xBA;
    case SDL_SCANCODE_EQUALS: return 0xBB;
    case SDL_SCANCODE_COMMA: return 0xBC;
    case SDL_SCANCODE_MINUS: return 0xBD;
    case SDL_SCANCODE_PERIOD: return 0xBE;
    case SDL_SCANCODE_SLASH: return 0xBF;
    case SDL_SCANCODE_GRAVE: return 0xC0;
    case SDL_SCANCODE_LEFTBRACKET: return 0xDB;
    case SDL_SCANCODE_BACKSLASH: return 0xDC;
    case SDL_SCANCODE_RIGHTBRACKET: return 0xDD;
    case SDL_SCANCODE_APOSTROPHE: return 0xDE;
    default:
        if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12)
            return VK_F1 + (sc - SDL_SCANCODE_F1);
        return 0;
    }
}

// DirectInput's numbers (the PC keyboard's set 1 scan codes, 0x80 for the
// extended ones), from SDL's (USB HID usages).
int plat_SDLToDIK(int sc)
{
    static const unsigned char s_Map[SDL_NUM_SCANCODES < 256 ? SDL_NUM_SCANCODES : 256] = {
        /*  0 */ 0, 0, 0, 0,
        /*  4 a..z */ 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19,
        0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
        /* 30 1..0 */ 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        /* 40 */ 0x1C, 0x01, 0x0E, 0x0F, 0x39, 0x0C, 0x0D, 0x1A, 0x1B, 0x2B, 0x2B, 0x27, 0x28, 0x29, 0x33, 0x34,
        /* 56 */ 0x35, 0x3A,
        /* 58 F1..F12 */ 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58,
        /* 70 */ 0xB7, 0x46, 0xC5, 0xD2, 0xC7, 0xC9, 0xD3, 0xCF, 0xD1, 0xCD, 0xCB, 0xD0, 0xC8,
        /* 83 */ 0x45, 0xB5, 0x37, 0x4A, 0x4E, 0x9C, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x52,
        0x53, 0x56, 0xDD,
    };
    if (sc >= SDL_SCANCODE_LCTRL && sc <= SDL_SCANCODE_RGUI)
    {
        static const unsigned char mods[] = { 0x1D, 0x2A, 0x38, 0xDB, 0x9D, 0x36, 0xB8, 0xDC };
        return mods[sc - SDL_SCANCODE_LCTRL];
    }
    if (sc >= SDL_SCANCODE_F13 && sc <= SDL_SCANCODE_F15)
        return 0x64 + (sc - SDL_SCANCODE_F13);
    return sc >= 0 && sc < (int)sizeof(s_Map) ? s_Map[sc] : 0;
}

static int plat_VKToSDL(int vk)
{
    for (int sc = 0; sc < SDL_NUM_SCANCODES; sc++)
    {
        int key = SDL_GetKeyFromScancode((SDL_Scancode)sc);
        if (key && plat_SDLToVK(sc, key) == vk)
            return sc;
    }
    return -1;
}

SHORT GetAsyncKeyState(int vk)
{
    plat_InitSDL();
    Uint32 buttons = SDL_GetMouseState(NULL, NULL);
    bool bDown = false;
    switch (vk)
    {
    case VK_LBUTTON: bDown = (buttons & SDL_BUTTON_LMASK) != 0; break;
    case VK_RBUTTON: bDown = (buttons & SDL_BUTTON_RMASK) != 0; break;
    case VK_MBUTTON: bDown = (buttons & SDL_BUTTON_MMASK) != 0; break;
    case VK_SHIFT:   bDown = (SDL_GetModState() & KMOD_SHIFT) != 0; break;
    case VK_CONTROL: bDown = (SDL_GetModState() & KMOD_CTRL) != 0; break;
    case VK_MENU:    bDown = (SDL_GetModState() & KMOD_ALT) != 0; break;
    default:
    {
        static int s_Cache[256];
        static bool s_bCached;
        if (!s_bCached)
        {
            for (int i = 0; i < 256; i++)
                s_Cache[i] = plat_VKToSDL(i);
            s_bCached = true;
        }
        int sc = vk >= 0 && vk < 256 ? s_Cache[vk] : -1;
        const Uint8* keys = SDL_GetKeyboardState(NULL);
        bDown = sc >= 0 && keys[sc];
        break;
    }
    }
    return bDown ? (SHORT)0x8000 : 0;
}

SHORT GetKeyState(int vk) { return GetAsyncKeyState(vk); }

BOOL GetKeyboardState(BYTE* pKeys)
{
    for (int i = 0; i < 256; i++)
        pKeys[i] = (GetAsyncKeyState(i) & 0x8000) ? 0x80 : 0;
    return TRUE;
}

UINT MapVirtualKey(UINT nCode, UINT nType)
{
    if (nType == MAPVK_VK_TO_VSC)
    {
        int sc = plat_VKToSDL((int)nCode);
        return sc >= 0 ? (UINT)plat_SDLToDIK(sc) & 0x7F : 0;
    }
    if (nType == MAPVK_VSC_TO_VK)
    {
        for (int sc = 0; sc < SDL_NUM_SCANCODES; sc++)
            if ((plat_SDLToDIK(sc) & 0x7F) == (int)nCode)
                return (UINT)plat_SDLToVK(sc, SDL_GetKeyFromScancode((SDL_Scancode)sc));
        return 0;
    }
    if (nType == MAPVK_VK_TO_CHAR)
    {
        if ((nCode >= 'A' && nCode <= 'Z') || (nCode >= '0' && nCode <= '9') || nCode == ' ')
            return nCode;
        switch (nCode)
        {
        case 0xBA: return ';';
        case 0xBB: return '=';
        case 0xBC: return ',';
        case 0xBD: return '-';
        case 0xBE: return '.';
        case 0xBF: return '/';
        case 0xC0: return '`';
        case 0xDB: return '[';
        case 0xDC: return '\\';
        case 0xDD: return ']';
        case 0xDE: return '\'';
        default:   return 0;
        }
    }
    return 0;
}

UINT MapVirtualKeyEx(UINT nCode, UINT nType, HKL) { return MapVirtualKey(nCode, nType); }
HKL  GetKeyboardLayout(DWORD) { return (HKL)(uintptr_t)0x04090409; }

int ToAscii(UINT vk, UINT, const BYTE* pKeys, WORD* pChar, UINT)
{
    UINT c = MapVirtualKey(vk, MAPVK_VK_TO_CHAR);
    if (!c)
        return 0;
    bool bShift = pKeys && (pKeys[VK_SHIFT] & 0x80);
    if (c >= 'A' && c <= 'Z' && !bShift)
        c += 'a' - 'A';
    *pChar = (WORD)c;
    return 1;
}

// ---- the cursor and the screen ------------------------------------------------------------------

int ShowCursor(BOOL bShow)
{
    s_nShowCursor += bShow ? 1 : -1;
    SDL_ShowCursor(s_nShowCursor >= 0 ? SDL_ENABLE : SDL_DISABLE);
    return s_nShowCursor;
}

// A cursor handle is an SDL_Cursor, or STOCK_CURSOR for the system's arrow.
#define STOCK_CURSOR ((HCURSOR)(uintptr_t)1)
static HCURSOR s_hCursor = STOCK_CURSOR;

HCURSOR SetCursor(HCURSOR h)
{
    HCURSOR hOld = s_hCursor;
    s_hCursor = h;
    if (h)
        SDL_SetCursor(h == STOCK_CURSOR ? SDL_GetDefaultCursor() : (SDL_Cursor*)h);
    return hOld;
}

HCURSOR LoadCursor(HINSTANCE, LPCSTR) { return STOCK_CURSOR; }
HICON   LoadIcon(HINSTANCE, LPCSTR) { return (HICON)(uintptr_t)1; }

// A cursor resource: a group that names its pictures, and each picture a
// hot spot and a bottom-up DIB, colours over a one-bit transparency mask.
static SDL_Cursor* plat_LoadCursorResource(HINSTANCE hInst, LPCSTR pName)
{
    const int nGroupType = 12, nCursorType = 1;
    HRSRC hGroup = FindResource((HMODULE)hInst, pName, (const char*)(uintptr_t)nGroupType);
    const BYTE* g = hGroup ? (const BYTE*)LockResource(LoadResource((HMODULE)hInst, hGroup)) : NULL;
    if (!g || SizeofResource((HMODULE)hInst, hGroup) < 20)
        return NULL;
    WORD nID;
    memcpy(&nID, g + 6 + 12, 2);
    HRSRC hRes = FindResource((HMODULE)hInst, (const char*)(uintptr_t)nID, (const char*)(uintptr_t)nCursorType);
    const BYTE* d = hRes ? (const BYTE*)LockResource(LoadResource((HMODULE)hInst, hRes)) : NULL;
    size_t nSize = hRes ? SizeofResource((HMODULE)hInst, hRes) : 0;
    if (!d || nSize < 4 + 40)
        return NULL;

    WORD hot[2];
    memcpy(hot, d, 4);
    d += 4;
    nSize -= 4;
    DWORD nHeader, nUsed;
    LONG w, h;
    WORD nBits;
    memcpy(&nHeader, d, 4);
    memcpy(&w, d + 4, 4);
    memcpy(&h, d + 8, 4);
    memcpy(&nBits, d + 14, 2);
    memcpy(&nUsed, d + 32, 4);
    h /= 2;                                  // the colours and the mask
    if (w <= 0 || h <= 0 || w > 256 || h > 256 || nHeader < 40 || nHeader > nSize)
        return NULL;
    size_t nColors = nBits <= 8 ? (nUsed && nUsed <= 256 ? nUsed : (size_t)1 << nBits) : 0;
    size_t nPitch = (w * nBits + 31) / 32 * 4, nMaskPitch = (w + 31) / 32 * 4;
    if (nHeader + nColors * 4 + (nPitch + nMaskPitch) * h > nSize)
        return NULL;
    const BYTE* pPal = d + nHeader;
    const BYTE* pXor = pPal + nColors * 4;
    const BYTE* pAnd = pXor + nPitch * h;

    std::vector<uint32_t> px(w * h);
    bool bAlpha = false;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const BYTE* r = pXor + (h - 1 - y) * nPitch;
            const BYTE* m = pAnd + (h - 1 - y) * nMaskPitch;
            uint32_t c = 0;                  // 0xAARRGGBB
            switch (nBits)
            {
            case 1: case 4: case 8:
            {
                unsigned i = (r[x * nBits / 8] >> (8 - nBits - x * nBits % 8)) & ((1u << nBits) - 1);
                if (i < nColors)
                    memcpy(&c, pPal + i * 4, 4);
                c &= 0xffffff;
                break;
            }
            case 24: c = r[x * 3] | r[x * 3 + 1] << 8 | r[x * 3 + 2] << 16; break;
            case 32: memcpy(&c, r + x * 4, 4); bAlpha |= (c >> 24) != 0; break;
            }
            bool bClear = (m[x / 8] >> (7 - x % 8)) & 1;
            if (nBits == 32)
                px[y * w + x] = c;
            else if (!bClear)
                px[y * w + x] = c | 0xff000000u;
            else
                px[y * w + x] = c ? 0xff000000u : 0;   // "invert the screen" has no equal: black
        }
    if (nBits == 32 && !bAlpha)
        for (int i = 0; i < w * h; i++)
        {
            const BYTE* m = pAnd + (h - 1 - i / w) * nMaskPitch;
            if (!((m[i % w / 8] >> (7 - i % w % 8)) & 1))
                px[i] |= 0xff000000u;
        }
    SDL_Surface* pSurf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_ARGB8888);
    SDL_Cursor* pCur = pSurf ? SDL_CreateColorCursor(pSurf, hot[0], hot[1]) : NULL;
    SDL_FreeSurface(pSurf);
    return pCur;
}

HANDLE LoadImage(HINSTANCE hInst, LPCSTR pName, UINT nType, int, int, UINT)
{
    if (nType != IMAGE_CURSOR)
        return NULL;
    // A display with no cursors (a phone) is no reason for the game to stop.
    SDL_Cursor* p = plat_LoadCursorResource(hInst, pName);
    return p ? (HANDLE)p : (HANDLE)STOCK_CURSOR;
}

HCURSOR CreateCursor(HINSTANCE, int, int, int, int, const void*, const void*) { return STOCK_CURSOR; }

BOOL DestroyCursor(HCURSOR h)
{
    if (h && h != STOCK_CURSOR)
    {
        if (h == s_hCursor)
            SetCursor(STOCK_CURSOR);
        SDL_FreeCursor((SDL_Cursor*)h);
    }
    return TRUE;
}

BOOL GetCursorPos(POINT* p)
{
    *p = s_LastMouse;
    return TRUE;
}

// In the game's coordinates, scaled back to the window's.
BOOL SetCursorPos(int x, int y)
{
    s_LastMouse.x = x;
    s_LastMouse.y = y;
    if (plat_MouseIsFinger())
        return TRUE;
    if (!s_pMain || !s_pMain->pSDL || !(SDL_GetWindowFlags(s_pMain->pSDL) & SDL_WINDOW_INPUT_FOCUS))
        return TRUE;
    int ww, wh;
    SDL_GetWindowSize(s_pMain->pSDL, &ww, &wh);
    int w = ww, h = (int)((long long)ww * s_nDrawH / s_nDrawW);
    if (h > wh)
    {
        h = wh;
        w = (int)((long long)wh * s_nDrawW / s_nDrawH);
    }
    SDL_WarpMouseInWindow(s_pMain->pSDL, (ww - w) / 2 + x * w / s_nDrawW, (wh - h) / 2 + y * h / s_nDrawH);
    return TRUE;
}

// Keeping the cursor in the window: SDL's grab.
BOOL ClipCursor(const RECT* pRect)
{
    if (s_pMain && s_pMain->pSDL)
        SDL_SetWindowGrab(s_pMain->pSDL, pRect ? SDL_TRUE : SDL_FALSE);
    return TRUE;
}

int GetSystemMetrics(int nIndex)
{
    RECT r;
    plat_DisplayRect(&r);
    switch (nIndex)
    {
    case SM_CXSCREEN: return r.right - r.left;
    case SM_CYSCREEN: return r.bottom - r.top;
    default:          return 0;
    }
}

BOOL SystemParametersInfo(UINT nAction, UINT, void* pParam, UINT)
{
    if (nAction == SPI_GETWORKAREA && pParam)
    {
        plat_DisplayRect((RECT*)pParam);
        return TRUE;
    }
    return FALSE;
}

BOOL EnumDisplaySettings(const char*, DWORD nMode, DEVMODE* pMode)
{
    plat_InitSDL();
    SDL_DisplayMode m;
    int r = nMode == ENUM_CURRENT_SETTINGS || nMode == ENUM_REGISTRY_SETTINGS ? SDL_GetDesktopDisplayMode(0, &m)
                                                                             : SDL_GetDisplayMode(0, (int)nMode, &m);
    if (r)
        return FALSE;
    memset(pMode, 0, sizeof(*pMode));
    pMode->dmSize = sizeof(*pMode);
    pMode->dmPelsWidth = (DWORD)m.w;
    pMode->dmPelsHeight = (DWORD)m.h;
    pMode->dmBitsPerPel = SDL_BITSPERPIXEL(m.format) > 16 ? 32 : 16;
    pMode->dmDisplayFrequency = (DWORD)m.refresh_rate;
    return TRUE;
}

LONG ChangeDisplaySettings(DEVMODE*, DWORD) { return DISP_CHANGE_SUCCESSFUL; }

BOOL SetRect(RECT* p, int l, int t, int r, int b)
{
    p->left = l;
    p->top = t;
    p->right = r;
    p->bottom = b;
    return TRUE;
}
BOOL SetRectEmpty(RECT* p) { return SetRect(p, 0, 0, 0, 0); }
BOOL PtInRect(const RECT* p, POINT pt) { return pt.x >= p->left && pt.x < p->right && pt.y >= p->top && pt.y < p->bottom; }
BOOL OffsetRect(RECT* p, int dx, int dy)
{
    p->left += dx;
    p->right += dx;
    p->top += dy;
    p->bottom += dy;
    return TRUE;
}
BOOL IntersectRect(RECT* o, const RECT* a, const RECT* b)
{
    o->left = a->left > b->left ? a->left : b->left;
    o->top = a->top > b->top ? a->top : b->top;
    o->right = a->right < b->right ? a->right : b->right;
    o->bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    if (o->left >= o->right || o->top >= o->bottom)
    {
        SetRectEmpty(o);
        return FALSE;
    }
    return TRUE;
}

// ---- GDI -----------------------------------------------------------------------------------------
//
// The engine draws its system fonts (ILTClient::CreateFont) with GDI:
// TextOut into a DIB section, then reads the pixels. Here the DIB section is
// real memory and text is measured, but not yet drawn (a font rasterizer is
// still to come), so system-font text comes out blank.

struct PlatGdiObj {
    enum Kind { DC, BITMAP, FONT, BRUSH, PEN } eKind;
    // DC
    struct PlatGdiObj* pBitmap;
    struct PlatGdiObj* pFont;
    COLORREF cText, cBk;
    int nBkMode, nExtra;
    // BITMAP
    void* pBits;
    int w, h, bpp;
    // FONT
    int nHeight, nWidth, nWeight;
    std::string sFace;
    explicit PlatGdiObj(Kind k) : eKind(k), pBitmap(NULL), pFont(NULL), cText(0), cBk(0xffffff), nBkMode(OPAQUE),
                                  nExtra(0), pBits(NULL), w(0), h(0), bpp(0), nHeight(12), nWidth(0), nWeight(400) {}
};

static PlatGdiObj s_StockBrush(PlatGdiObj::BRUSH);

// The objects there are: Windows takes a handle that is no longer one (the
// loading screen deletes its font twice) and does nothing with it.
static std::set<void*> s_GdiObjs;
static std::mutex s_GdiLock;

static PlatGdiObj* plat_NewGdi(PlatGdiObj::Kind k)
{
    PlatGdiObj* o = new PlatGdiObj(k);
    std::lock_guard<std::mutex> lock(s_GdiLock);
    s_GdiObjs.insert(o);
    return o;
}

static bool plat_DeleteGdi(void* h)
{
    {
        std::lock_guard<std::mutex> lock(s_GdiLock);
        if (!s_GdiObjs.erase(h))
            return false;
    }
    PlatGdiObj* o = (PlatGdiObj*)h;
    if (o->eKind == PlatGdiObj::BITMAP)
        plat_Free(o->pBits);
    delete o;
    return true;
}

HDC  GetDC(HWND) { return (HDC) plat_NewGdi(PlatGdiObj::DC); }
int  ReleaseDC(HWND, HDC h) { return plat_DeleteGdi(h); }
HDC  CreateCompatibleDC(HDC) { return (HDC) plat_NewGdi(PlatGdiObj::DC); }
BOOL DeleteDC(HDC h) { return plat_DeleteGdi(h); }
HGDIOBJ GetStockObject(int) { return &s_StockBrush; }

HGDIOBJ SelectObject(HDC hDC, HGDIOBJ hObj)
{
    PlatGdiObj* dc = (PlatGdiObj*)hDC;
    PlatGdiObj* o = (PlatGdiObj*)hObj;
    if (!dc || !o)
        return NULL;
    PlatGdiObj* old = NULL;
    if (o->eKind == PlatGdiObj::BITMAP)
    {
        old = dc->pBitmap;
        dc->pBitmap = o;
    }
    else if (o->eKind == PlatGdiObj::FONT)
    {
        old = dc->pFont;
        dc->pFont = o;
    }
    return old ? (HGDIOBJ)old : (HGDIOBJ)&s_StockBrush;
}

BOOL DeleteObject(HGDIOBJ h)
{
    return h == &s_StockBrush || plat_DeleteGdi(h);
}

HBITMAP CreateDIBSection(HDC, const BITMAPINFO* pInfo, UINT, void** ppBits, HANDLE, DWORD)
{
    PlatGdiObj* b = plat_NewGdi(PlatGdiObj::BITMAP);
    b->w = pInfo->bmiHeader.biWidth;
    b->h = pInfo->bmiHeader.biHeight < 0 ? -pInfo->bmiHeader.biHeight : pInfo->bmiHeader.biHeight;
    b->bpp = pInfo->bmiHeader.biBitCount;
    size_t pitch = ((size_t)b->w * b->bpp / 8 + 3) & ~(size_t)3;
    b->pBits = plat_Calloc(1, pitch * (size_t)b->h);
    if (ppBits)
        *ppBits = b->pBits;
    return (HBITMAP)b;
}

HFONT CreateFont(int nHeight, int nWidth, int, int, int nWeight, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD,
                 LPCSTR pFace)
{
    PlatGdiObj* f = plat_NewGdi(PlatGdiObj::FONT);
    f->nHeight = nHeight < 0 ? -nHeight : nHeight ? nHeight : 12;
    f->nWidth = nWidth;
    f->nWeight = nWeight;
    f->sFace = pFace ? pFace : "";
    return (HFONT)f;
}

HBRUSH CreateSolidBrush(COLORREF) { return (HBRUSH) plat_NewGdi(PlatGdiObj::BRUSH); }
HPEN   CreatePen(int, int, COLORREF) { return (HPEN) plat_NewGdi(PlatGdiObj::PEN); }

COLORREF SetTextColor(HDC h, COLORREF c)
{
    PlatGdiObj* dc = (PlatGdiObj*)h;
    COLORREF old = dc ? dc->cText : 0;
    if (dc)
        dc->cText = c;
    return old;
}

COLORREF SetBkColor(HDC h, COLORREF c)
{
    PlatGdiObj* dc = (PlatGdiObj*)h;
    COLORREF old = dc ? dc->cBk : 0;
    if (dc)
        dc->cBk = c;
    return old;
}

int SetBkMode(HDC h, int nMode)
{
    PlatGdiObj* dc = (PlatGdiObj*)h;
    int old = dc ? dc->nBkMode : 0;
    if (dc)
        dc->nBkMode = nMode;
    return old;
}

int SetTextCharacterExtra(HDC h, int n)
{
    PlatGdiObj* dc = (PlatGdiObj*)h;
    int old = dc ? dc->nExtra : 0;
    if (dc)
        dc->nExtra = n;
    return old;
}
int GetTextCharacterExtra(HDC h) { return h ? ((PlatGdiObj*)h)->nExtra : 0; }

// A cell of about half the font's height per character, the height tall.
static void plat_Measure(PlatGdiObj* dc, int nLen, SIZE* pSize)
{
    int h = dc && dc->pFont ? dc->pFont->nHeight : 12;
    int w = dc && dc->pFont && dc->pFont->nWidth ? dc->pFont->nWidth : (h + 1) / 2;
    pSize->cx = nLen * (w + (dc ? dc->nExtra : 0));
    pSize->cy = h;
}

BOOL GetTextExtentPoint32(HDC h, LPCSTR, int nLen, SIZE* pSize)
{
    plat_Measure((PlatGdiObj*)h, nLen, pSize);
    return TRUE;
}

BOOL GetTextMetrics(HDC h, TEXTMETRIC* p)
{
    SIZE s;
    plat_Measure((PlatGdiObj*)h, 1, &s);
    memset(p, 0, sizeof(*p));
    p->tmHeight = s.cy;
    p->tmAscent = s.cy * 4 / 5;
    p->tmDescent = s.cy - p->tmAscent;
    p->tmAveCharWidth = s.cx;
    p->tmMaxCharWidth = s.cx;
    p->tmWeight = h && ((PlatGdiObj*)h)->pFont ? ((PlatGdiObj*)h)->pFont->nWeight : 400;
    p->tmFirstChar = 32;
    p->tmLastChar = 255;
    p->tmDefaultChar = '?';
    p->tmBreakChar = ' ';
    return TRUE;
}

BOOL GetCharWidth32(HDC h, UINT nFirst, UINT nLast, INT* pWidths)
{
    SIZE s;
    plat_Measure((PlatGdiObj*)h, 1, &s);
    for (UINT c = nFirst; c <= nLast; c++)
        pWidths[c - nFirst] = s.cx;
    return TRUE;
}

BOOL GetCharABCWidths(HDC h, UINT nFirst, UINT nLast, ABC* pABC)
{
    SIZE s;
    plat_Measure((PlatGdiObj*)h, 1, &s);
    for (UINT c = nFirst; c <= nLast; c++)
    {
        pABC[c - nFirst].abcA = 0;
        pABC[c - nFirst].abcB = (UINT)s.cx;
        pABC[c - nFirst].abcC = 0;
    }
    return TRUE;
}

BOOL TextOut(HDC, int, int, LPCSTR, int) { return TRUE; }
BOOL ExtTextOut(HDC, int, int, UINT, const RECT*, LPCSTR, UINT, const INT*) { return TRUE; }

int DrawText(HDC h, LPCSTR pText, int nLen, RECT* pRect, UINT nFormat)
{
    SIZE s;
    plat_Measure((PlatGdiObj*)h, nLen < 0 ? (int)strlen(pText) : nLen, &s);
    if ((nFormat & DT_CALCRECT) && pRect)
    {
        pRect->right = pRect->left + s.cx;
        pRect->bottom = pRect->top + s.cy;
    }
    return s.cy;
}

int  FillRect(HDC, const RECT*, HBRUSH) { return 1; }
BOOL PatBlt(HDC, int, int, int, int, DWORD) { return TRUE; }
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD) { return TRUE; }
BOOL Rectangle(HDC, int, int, int, int) { return TRUE; }
int  GetDeviceCaps(HDC, int nIndex) { return nIndex == LOGPIXELSX || nIndex == LOGPIXELSY ? 96 : 0; }
BOOL GdiFlush(void) { return TRUE; }

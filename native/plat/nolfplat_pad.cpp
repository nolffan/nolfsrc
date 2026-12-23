// nolfplat_pad.cpp -- the controller and the touch screen.
//
// The game has controller support of its own (src/modern/engine/p7_*,
// src/modern/cshell/p7_*), which reads the pad through XInput: this is an
// xinput1_4.dll with SDL's controllers behind it.
//
// The touch controls are that pad's as well: a stick under the left thumb
// and buttons under the right, laid over the picture, press what the pad's
// would, whatever the player has those bound to. Dragging elsewhere on the
// right looks around, as the mouse does. In the menus a finger is the
// mouse. They show once the screen is touched, and go when a controller is
// used. (NOLF_TOUCH=1 has them on a PC, with the mouse for a finger.)

#include "nolfplat.h"
#include "nolfplat_pad.h"

#include <SDL.h>
#include <math.h>
#include <mutex>
#include <vector>

struct XPad {                       // XINPUT_GAMEPAD
    WORD  wButtons;
    BYTE  bLT, bRT;
    SHORT lx, ly, rx, ry;
};
struct XState { DWORD nPacket; XPad pad; };

enum {
    X_UP = 1, X_DOWN = 2, X_LEFT = 4, X_RIGHT = 8, X_START = 0x10, X_BACK = 0x20, X_LS = 0x40, X_RS = 0x80,
    X_LB = 0x100, X_RB = 0x200, X_A = 0x1000, X_B = 0x2000, X_X = 0x4000, X_Y = 0x8000,
    T_LT = 0x10000, T_RT = 0x20000          // the triggers, for the touch buttons
};

static std::vector<SDL_GameController*> s_Pads;    // every one there is: they press together
static bool s_bInPlay;                      // a level, not a menu (the game says)
static bool s_bTouch;                       // the touch controls show

#ifdef __ANDROID__
// The sticks and triggers as Android gives them, from NolfActivity: SDL
// goes by the axes' order, which is wrong where a controller has more of
// them than it knows what to do with. -1..1 (down positive), 0..1.
#include <jni.h>
static std::mutex s_AxesLock;
static float s_Axes[6];             // lx, ly, rx, ry, lt, rt
static int   s_nAxesFrom;           // events so far
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeSticks(JNIEnv*, jclass, jfloat lx, jfloat ly,
    jfloat rx, jfloat ry, jfloat lt, jfloat rt)
{
    std::lock_guard<std::mutex> lock(s_AxesLock);
    const float v[6] = { lx, ly, rx, ry, lt, rt };
    memcpy(s_Axes, v, sizeof(v));
    s_nAxesFrom++;
}
extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativeLog(JNIEnv* env, jclass, jstring s)
{
    const char* p = env->GetStringUTFChars(s, NULL);
    plat_Log("nolf: %s", p);
    env->ReleaseStringUTFChars(s, p);
}
#endif

// ---- the controller -------------------------------------------------------------------------------

static void OpenPads()
{
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i))
        {
            SDL_GameController* p = SDL_GameControllerOpen(i);  // (the same one again, if it is open)
            if (!p)
                continue;
            bool bNew = true;
            for (SDL_GameController* o : s_Pads)
                bNew &= o != p;
            if (!bNew)
            {
                SDL_GameControllerClose(p);
                continue;
            }
            s_Pads.push_back(p);
            plat_Log("nolf: controller: %s", SDL_GameControllerName(p));
        }
}

static bool ReadPad(XPad* p)
{
    static const struct { SDL_GameControllerButton b; WORD x; } s_Map[] = {
        { SDL_CONTROLLER_BUTTON_A, X_A }, { SDL_CONTROLLER_BUTTON_B, X_B }, { SDL_CONTROLLER_BUTTON_X, X_X },
        { SDL_CONTROLLER_BUTTON_Y, X_Y }, { SDL_CONTROLLER_BUTTON_BACK, X_BACK },
        { SDL_CONTROLLER_BUTTON_START, X_START }, { SDL_CONTROLLER_BUTTON_LEFTSTICK, X_LS },
        { SDL_CONTROLLER_BUTTON_RIGHTSTICK, X_RS }, { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, X_LB },
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, X_RB }, { SDL_CONTROLLER_BUTTON_DPAD_UP, X_UP },
        { SDL_CONTROLLER_BUTTON_DPAD_DOWN, X_DOWN }, { SDL_CONTROLLER_BUTTON_DPAD_LEFT, X_LEFT },
        { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, X_RIGHT },
    };
    memset(p, 0, sizeof(*p));
    if (s_Pads.empty())
        return false;
    for (const auto& m : s_Map)
        for (SDL_GameController* o : s_Pads)
            if (SDL_GameControllerGetButton(o, m.b))
                p->wButtons |= m.x;
    auto Axis = [](SDL_GameControllerAxis a) {      // the one pushed farthest
        int v = 0;
        for (SDL_GameController* o : s_Pads)
        {
            int n = SDL_GameControllerGetAxis(o, a);
            if (abs(n) > abs(v))
                v = n;
        }
        return v;
    };
    // XInput's up is positive, SDL's negative
    auto Flip = [](int v) { return (SHORT)(v == -32768 ? 32767 : -v); };
    p->lx = (SHORT)Axis(SDL_CONTROLLER_AXIS_LEFTX);
    p->ly = Flip(Axis(SDL_CONTROLLER_AXIS_LEFTY));
    p->rx = (SHORT)Axis(SDL_CONTROLLER_AXIS_RIGHTX);
    p->ry = Flip(Axis(SDL_CONTROLLER_AXIS_RIGHTY));
    p->bLT = (BYTE)(Axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) >> 7);
    p->bRT = (BYTE)(Axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >> 7);
#ifdef __ANDROID__
    {
        std::lock_guard<std::mutex> lock(s_AxesLock);
        auto S = [](float f) { return (SHORT)((f < -1 ? -1 : f > 1 ? 1 : f) * 32767); };
        auto T = [](float f) { return (BYTE)((f < 0 ? 0 : f > 1 ? 1 : f) * 255); };
        p->lx = S(s_Axes[0]), p->ly = S(-s_Axes[1]), p->rx = S(s_Axes[2]), p->ry = S(-s_Axes[3]);
        // a pad with no trigger axes has them as buttons, which SDL reads
        bool bButtonL = false, bButtonR = false;
        for (SDL_GameController* o : s_Pads)
        {
            SDL_Joystick* j = SDL_GameControllerGetJoystick(o);
            bButtonL |= SDL_JoystickGetButton(j, 15) != 0;      // KEYCODE_BUTTON_L2, R2 (SDL_sysjoystick.c)
            bButtonR |= SDL_JoystickGetButton(j, 16) != 0;
        }
        p->bLT = bButtonL ? 255 : T(s_Axes[4]);
        p->bRT = bButtonR ? 255 : T(s_Axes[5]);
    }
#endif
    return true;
}

// ---- the touch controls -----------------------------------------------------------------------------

// Places and sizes in tenths of the screen's height, from the right edge
// and the bottom (negative y: from the top).
struct TouchButton {
    const char* pLabel;
    float x, y, r;
    int   nPad;
    bool  bLatch;                   // stays down until pressed again
};
static const TouchButton s_Buttons[] = {
    { "FIRE", 1.7f, 3.1f, 1.05f, T_RT, false },   { "JUMP", 3.8f, 1.3f, 0.80f, X_A, false },
    { "DUCK", 1.5f, 1.1f, 0.70f, X_B, true },     { "USE", 4.0f, 3.3f, 0.75f, X_X, false },
    { "LOAD", 3.0f, 5.0f, 0.65f, X_Y, false },    { "ZOOM", 1.2f, 5.2f, 0.65f, T_LT, false },
    { "WPN+", 1.0f, 6.8f, 0.55f, X_RB, false },   { "WPN-", 2.4f, 6.8f, 0.55f, X_LB, false },
    { "MENU", 0.9f, -0.8f, 0.55f, X_START, false }, { "GOALS", 2.3f, -0.8f, 0.55f, X_BACK, false },
    { "LIGHT", 3.7f, -0.8f, 0.55f, X_LEFT, false }, { "AMMO", 5.1f, -0.8f, 0.55f, X_UP, false },
};
static const int NUM_BUTTONS = sizeof(s_Buttons) / sizeof(s_Buttons[0]);
static const float STICK_X = 2.3f, STICK_Y = 3.2f, STICK_R = 1.5f;

enum { F_STICK = -1, F_LOOK = -2, F_MENU = -3 };
struct Finger {
    SDL_FingerID id;
    int   nWhat;                    // a button, or the above
    float x, y, x0, y0;             // tenths of the height, from the top left
};
static std::vector<Finger> s_Fingers;
static int   s_nLatched;            // bits of s_Buttons
static DWORD s_nTapped[NUM_BUTTONS]; // until when a tap counts: it may be shorter than a frame
static float s_fStickX, s_fStickY;  // -1..1, y down
static float s_fRestX, s_fRestY;    // what is left of a pixel, looking around

static void WindowSize(int* w, int* h)
{
    *w = 1280, *h = 720;
    if (plat_SDLWindow())
        SDL_GetWindowSize(plat_SDLWindow(), w, h);
    if (*h < 1)
        *h = 1;
}

static void Place(const TouchButton& b, float fWide, float* x, float* y)
{
    *x = fWide - b.x;
    *y = b.y < 0 ? -b.y : 10 - b.y;
}

static void Release()
{
    s_Fingers.clear();
    s_nLatched = 0;
    memset(s_nTapped, 0, sizeof(s_nTapped));
    s_fStickX = s_fStickY = 0;
}

static void ReadTouch(XPad* p)
{
    int n = 0;
    for (const Finger& f : s_Fingers)
        if (f.nWhat >= 0 && !s_Buttons[f.nWhat].bLatch)
            n |= s_Buttons[f.nWhat].nPad;
    for (int i = 0; i < NUM_BUTTONS; i++)
        if (s_nLatched & 1 << i || (!s_Buttons[i].bLatch && (int)(s_nTapped[i] - GetTickCount()) > 0))
            n |= s_Buttons[i].nPad;
    p->wButtons |= (WORD)n;
    if (n & T_LT)
        p->bLT = 255;
    if (n & T_RT)
        p->bRT = 255;
    if (s_fStickX || s_fStickY)
    {
        p->lx = (SHORT)(s_fStickX * 32767);
        p->ly = (SHORT)(-s_fStickY * 32767);
    }
}

static void Touch(const SDL_TouchFingerEvent& t)
{
    int w, h;
    WindowSize(&w, &h);
    float fWide = 10.0f * w / h, x = t.x * fWide, y = t.y * 10;
    size_t i = 0;
    while (i < s_Fingers.size() && s_Fingers[i].id != t.fingerId)
        i++;
    if (t.type == SDL_FINGERDOWN)
    {
        Finger f = { t.fingerId, F_LOOK, x, y, x, y };
        if (!s_bInPlay)
        {
            if (!s_Fingers.empty())
                return;
            f.nWhat = F_MENU;
            plat_FingerMouse((int)(t.x * w), (int)(t.y * h), 1);
        }
        else if (!s_bTouch)
            s_bTouch = true;        // the first touch only brings them up
        else
        {
            float fBest = 1.25f;    // of its radius: a finger is wide
            for (int b = 0; b < NUM_BUTTONS; b++)
            {
                float bx, by;
                Place(s_Buttons[b], fWide, &bx, &by);
                float d = hypotf(x - bx, y - by) / s_Buttons[b].r;
                if (d < fBest)
                {
                    fBest = d;
                    f.nWhat = b;
                }
            }
            if (f.nWhat >= 0)
                s_nTapped[f.nWhat] = GetTickCount() + 80;
            if (f.nWhat >= 0 && s_Buttons[f.nWhat].bLatch)
                s_nLatched ^= 1 << f.nWhat;
            else if (f.nWhat == F_LOOK && x < fWide * 0.4f && y > 3)
            {
                f.nWhat = F_STICK;
                for (const Finger& o : s_Fingers)
                    if (o.nWhat == F_STICK)
                        f.nWhat = F_LOOK;
            }
        }
        if (i == s_Fingers.size())
            s_Fingers.push_back(f);
        else
            s_Fingers[i] = f;
        return;
    }
    if (i == s_Fingers.size())
        return;
    Finger& f = s_Fingers[i];
    if (f.nWhat == F_MENU)
        plat_FingerMouse((int)(t.x * w), (int)(t.y * h), t.type == SDL_FINGERUP ? -1 : 0);
    else if (f.nWhat == F_STICK)
    {
        // from where the thumb came down; the whole way is the stick's radius
        float dx = (x - f.x0) / STICK_R, dy = (y - f.y0) / STICK_R, d = hypotf(dx, dy);
        if (d > 1)
            dx /= d, dy /= d;
        s_fStickX = dx;
        s_fStickY = dy;
    }
    else                            // looking; a held button's finger can as well
    {
        s_fRestX += (x - f.x) * 95;
        s_fRestY += (y - f.y) * 95;
        int dx = (int)s_fRestX, dy = (int)s_fRestY;
        s_fRestX -= dx;
        s_fRestY -= dy;
        plat_MouseLook(dx, dy);
    }
    f.x = x;
    f.y = y;
    if (t.type == SDL_FINGERUP)
    {
        if (f.nWhat == F_STICK)
            s_fStickX = s_fStickY = 0;
        s_Fingers.erase(s_Fingers.begin() + i);
    }
}

// ---- drawing them -------------------------------------------------------------------------------------

// The letters the labels use, five wide and seven high, a row a byte.
static const struct { char c; BYTE rows[7]; } s_Font[] = {
    { 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'C', { 14, 17, 16, 16, 16, 17, 14 } },
    { 'D', { 30, 17, 17, 17, 17, 17, 30 } }, { 'E', { 31, 16, 16, 30, 16, 16, 31 } },
    { 'F', { 31, 16, 16, 30, 16, 16, 16 } }, { 'G', { 14, 17, 16, 23, 17, 17, 15 } },
    { 'H', { 17, 17, 17, 31, 17, 17, 17 } }, { 'I', { 14, 4, 4, 4, 4, 4, 14 } },
    { 'J', { 7, 2, 2, 2, 2, 18, 12 } },      { 'K', { 17, 18, 20, 24, 20, 18, 17 } },
    { 'L', { 16, 16, 16, 16, 16, 16, 31 } }, { 'M', { 17, 27, 21, 21, 17, 17, 17 } },
    { 'N', { 17, 25, 21, 19, 17, 17, 17 } }, { 'O', { 14, 17, 17, 17, 17, 17, 14 } },
    { 'P', { 30, 17, 17, 30, 16, 16, 16 } }, { 'R', { 30, 17, 17, 30, 20, 18, 17 } },
    { 'S', { 15, 16, 16, 14, 1, 1, 30 } },   { 'T', { 31, 4, 4, 4, 4, 4, 4 } },
    { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'W', { 17, 17, 17, 21, 21, 27, 17 } },
    { 'Z', { 31, 1, 2, 4, 8, 16, 31 } },     { '+', { 0, 4, 4, 31, 4, 4, 0 } },
    { '-', { 0, 0, 0, 31, 0, 0, 0 } },
};

static std::vector<PlatOverlayVertex> s_Verts;
static float s_fScaleX, s_fScaleY;

static void Vertex(float x, float y, float a)
{
    PlatOverlayVertex v = { x * s_fScaleX - 1, 1 - y * s_fScaleY, a };
    s_Verts.push_back(v);
}
static void Ring(float x, float y, float r0, float r1, float a)
{
    const int N = 40;
    for (int i = 0; i < N; i++)
    {
        float c0 = cosf(6.2831853f * i / N), s0 = sinf(6.2831853f * i / N);
        float c1 = cosf(6.2831853f * (i + 1) / N), s1 = sinf(6.2831853f * (i + 1) / N);
        Vertex(x + c0 * r0, y + s0 * r0, a), Vertex(x + c0 * r1, y + s0 * r1, a), Vertex(x + c1 * r1, y + s1 * r1, a);
        Vertex(x + c0 * r0, y + s0 * r0, a), Vertex(x + c1 * r1, y + s1 * r1, a), Vertex(x + c1 * r0, y + s1 * r0, a);
    }
}
static void Label(const char* p, float x, float y, float fWidth)
{
    int n = (int)strlen(p);
    float s = fWidth / (n * 6 - 1);
    if (s > 0.075f)
        s = 0.075f;
    x -= (n * 6 - 1) * s / 2;
    y -= 3.5f * s;
    for (; *p; p++, x += 6 * s)
        for (const auto& g : s_Font)
            if (g.c == *p)
                for (int r = 0; r < 7; r++)
                    for (int c = 0; c < 5; c++)
                        if (g.rows[r] & 16 >> c)
                        {
                            float l = x + c * s, t = y + r * s;
                            Vertex(l, t, .8f), Vertex(l + s, t, .8f), Vertex(l + s, t + s, .8f);
                            Vertex(l, t, .8f), Vertex(l + s, t + s, .8f), Vertex(l, t + s, .8f);
                        }
}

int plat_TouchOverlay(int w, int h, const PlatOverlayVertex** ppVerts)
{
    if (!s_bTouch || !s_bInPlay || w <= 0 || h <= 0)
        return 0;
    float fWide = 10.0f * w / h;
    s_fScaleX = 2 / fWide;
    s_fScaleY = 0.2f;
    s_Verts.clear();
    float x = STICK_X, y = 10 - STICK_Y;
    int nDown = s_nLatched;
    for (const Finger& f : s_Fingers)
        if (f.nWhat == F_STICK)
            x = f.x0, y = f.y0;
        else if (f.nWhat >= 0)
            nDown |= 1 << f.nWhat;
    Ring(x, y, STICK_R - 0.06f, STICK_R, .35f);
    Ring(x + s_fStickX * STICK_R, y + s_fStickY * STICK_R, 0, 0.6f, .3f);
    for (int i = 0; i < NUM_BUTTONS; i++)
    {
        const TouchButton& b = s_Buttons[i];
        Place(b, fWide, &x, &y);
        Ring(x, y, 0, b.r, nDown & 1 << i ? .45f : .12f);
        Ring(x, y, b.r - 0.05f, b.r, .45f);
        Label(b.pLabel, x, y, b.r * 1.5f);
    }
    *ppVerts = s_Verts.data();
    return (int)s_Verts.size();
}

// ---- the events, and what the game asks -----------------------------------------------------------------

static void OnEvent(const void* p)
{
    const SDL_Event& e = *(const SDL_Event*)p;
    switch (e.type)
    {
    case SDL_CONTROLLERDEVICEADDED:
        OpenPads();
        break;
    case SDL_CONTROLLERDEVICEREMOVED:
        for (size_t i = s_Pads.size(); i-- > 0;)
            if (!SDL_GameControllerGetAttached(s_Pads[i]))
            {
                SDL_GameControllerClose(s_Pads[i]);
                s_Pads.erase(s_Pads.begin() + i);
            }
        break;
    case SDL_CONTROLLERAXISMOTION:
        if (abs(e.caxis.value) < 12000)
            break;
        // fall through
    case SDL_CONTROLLERBUTTONDOWN:
        if (s_bTouch)
            Release();
        s_bTouch = false;
        break;
    case SDL_FINGERDOWN:
    case SDL_FINGERMOTION:
    case SDL_FINGERUP:
        Touch(e.tfinger);
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    case SDL_MOUSEMOTION:
        if (plat_MouseIsFinger())
        {
            int w, h;
            WindowSize(&w, &h);
            SDL_TouchFingerEvent t;
            memset(&t, 0, sizeof(t));
            bool bMove = e.type == SDL_MOUSEMOTION;
            t.type = bMove ? SDL_FINGERMOTION : e.type == SDL_MOUSEBUTTONDOWN ? SDL_FINGERDOWN : SDL_FINGERUP;
            t.x = (float)(bMove ? e.motion.x : e.button.x) / w;
            t.y = (float)(bMove ? e.motion.y : e.button.y) / h;
            Touch(t);
        }
        break;
    case SDL_WINDOWEVENT:
        if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            Release();
        break;
    default:
        break;
    }
}

extern "C" void plat_SetInPlay(int bInPlay)
{
    if (s_bInPlay != (bInPlay != 0))
        Release();
    s_bInPlay = bInPlay != 0;
}

extern "C" DWORD plat_XInputGetState(DWORD nUser, void* pState)
{
    static DWORD s_nPacket;
    XState* s = (XState*)pState;
    XPad pad;
    if (nUser)
        return 1167;                    // ERROR_DEVICE_NOT_CONNECTED
    if (!ReadPad(&pad) && !s_bTouch)
        return 1167;
    if (s_bTouch && s_bInPlay)
        ReadTouch(&pad);
    s->nPacket = ++s_nPacket;
    s->pad = pad;
    return 0;
}

bool plat_MouseIsFinger()
{
    static const bool s_b = getenv("NOLF_TOUCH") != NULL;
    return s_b;
}

void plat_InitPad()
{
    plat_AddEventHook(OnEvent);
    s_bTouch = plat_MouseIsFinger();
    // more controllers than SDL knows, where a list is given
    if (const char* p = getenv("NOLF_PADMAP"))
        SDL_GameControllerAddMappingsFromFile(p);
    OpenPads();
#ifdef __ANDROID__
    if (s_Pads.empty())
        s_bTouch = true;
#endif
}

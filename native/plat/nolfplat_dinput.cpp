// nolfplat_dinput.cpp -- DirectInput 5 (include/dinput.h) over SDL: the
// system keyboard and mouse, the two devices clientinput.cpp creates (the
// gamepad is the modern build's ##gamepad, through XInput, not this).
//
// The engine finds objects the way DirectInput reports them, so the objects
// here are DirectInput's own: the keyboard's keys are GUID_Key push buttons
// whose instance and default offset are the DIK code ("##39"); the mouse
// has the X, Y and wheel axes (relative, instances 0..2, offsets 0, 4, 8)
// and four buttons (instances 0..3, offsets 12..15, "##Button 0"). Then
// the engine sets a data format of its own (one DWORD per object it
// tracks): each of its rows is matched to an object by GUID, type and
// instance, as DirectInput does, and state and buffered events are given
// at the row's offset.

#include "nolfplat.h"
#include <dinput.h>

#include <SDL.h>
#include <deque>
#include <string>
#include <vector>

// ---- GUIDs ----------------------------------------------------------------------------------

#define NOLF_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    extern "C" const GUID name = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }

NOLF_GUID(GUID_XAxis,   0xA36D02E0, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_YAxis,   0xA36D02E1, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_ZAxis,   0xA36D02E2, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_RxAxis,  0xA36D02F4, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_RyAxis,  0xA36D02F5, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_RzAxis,  0xA36D02E3, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_Slider,  0xA36D02E4, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_Button,  0xA36D02F0, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_Key,     0x55728220, 0xD33C, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_POV,     0xA36D02F2, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_Unknown, 0xA36D02F3, 0xC9F3, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_SysMouse,    0x6F1D2B60, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_SysKeyboard, 0x6F1D2B61, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(GUID_Joystick,    0x6F1D2B70, 0xD5A0, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(IID_IDirectInputA,        0x89521360, 0xAA8A, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(IID_IDirectInputDeviceA,  0x5944E680, 0xC92E, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);
NOLF_GUID(IID_IDirectInputDevice2A, 0x5944E682, 0xC92E, 0x11CF, 0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00);

// ---- the standard data formats ------------------------------------------------------------------

static DIOBJECTDATAFORMAT s_KeyboardRows[256];
static DIOBJECTDATAFORMAT s_MouseRows[7] = {
    { &GUID_XAxis, 0, DIDFT_AXIS | DIDFT_ANYINSTANCE, 0 },
    { &GUID_YAxis, 4, DIDFT_AXIS | DIDFT_ANYINSTANCE, 0 },
    { &GUID_ZAxis, 8, DIDFT_AXIS | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0 },
    { NULL, 12, DIDFT_BUTTON | DIDFT_ANYINSTANCE, 0 },
    { NULL, 13, DIDFT_BUTTON | DIDFT_ANYINSTANCE, 0 },
    { NULL, 14, DIDFT_BUTTON | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0 },
    { NULL, 15, DIDFT_BUTTON | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0 },
};
static DIOBJECTDATAFORMAT s_JoystickRows[1] = {
    { &GUID_XAxis, 0, DIDFT_AXIS | DIDFT_ANYINSTANCE | DIDFT_OPTIONAL, 0 },
};

static struct PlatKeyboardRowsInit {
    PlatKeyboardRowsInit()
    {
        for (int i = 0; i < 256; i++)
        {
            s_KeyboardRows[i].pguid = &GUID_Key;
            s_KeyboardRows[i].dwOfs = (DWORD)i;
            s_KeyboardRows[i].dwType = DIDFT_BUTTON | DIDFT_MAKEINSTANCE(i) | DIDFT_OPTIONAL;
            s_KeyboardRows[i].dwFlags = 0;
        }
    }
} s_KeyboardRowsInit;

extern "C" const DIDATAFORMAT c_dfDIKeyboard = { sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_RELAXIS,
                                                 256, 256, s_KeyboardRows };
extern "C" const DIDATAFORMAT c_dfDIMouse = { sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_RELAXIS,
                                              sizeof(DIMOUSESTATE), 7, s_MouseRows };
extern "C" const DIDATAFORMAT c_dfDIJoystick = { sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), DIDF_ABSAXIS,
                                                 sizeof(DIJOYSTATE), 1, s_JoystickRows };

// ---- the devices --------------------------------------------------------------------------------

struct PlatDIObject {
    GUID        guidType;
    DWORD       dwOfs;          // in the device's own (standard) format
    DWORD       dwType;
    std::string sName;
    int         nAppOfs;        // in the data format set, -1 when it has no row
};

static const char* plat_KeyName(int dik, char* buf, size_t n);

struct PlatDIDevice;
static std::vector<PlatDIDevice*> s_Devices;     // live ones, for the event hook
static DWORD s_nSequence;

struct PlatDIDevice : public IDirectInputDevice2A {
    LONG                            nRef;
    bool                            bMouse;
    bool                            bAcquired, bFormat, bExclusive;
    std::vector<PlatDIObject>       Objects;
    DWORD                           nDataSize;
    DWORD                           nBufferSize;
    bool                            bOverflow;
    std::deque<DIDEVICEOBJECTDATA>  Events;
    // the state: keys and buttons down, the mouse's motion since the last read
    BYTE                            Down[256];
    LONG                            Axis[3];

    explicit PlatDIDevice(bool mouse)
        : nRef(1), bMouse(mouse), bAcquired(false), bFormat(false), bExclusive(false), nDataSize(0),
          nBufferSize(0), bOverflow(false)
    {
        memset(Down, 0, sizeof(Down));
        memset(Axis, 0, sizeof(Axis));
        if (mouse)
        {
            static const char* s_Axes[3] = { "X-axis", "Y-axis", "Wheel" };
            const GUID* g[3] = { &GUID_XAxis, &GUID_YAxis, &GUID_ZAxis };
            for (int i = 0; i < 3; i++)
                Objects.push_back({ *g[i], (DWORD)(i * 4), (DWORD)(DIDFT_RELAXIS | DIDFT_MAKEINSTANCE(i)),
                                    s_Axes[i], -1 });
            for (int i = 0; i < 4; i++)
            {
                char name[16];
                snprintf(name, sizeof(name), "Button %d", i);
                Objects.push_back({ GUID_Button, (DWORD)(12 + i), (DWORD)(DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(i)),
                                    name, -1 });
            }
        }
        else
        {
            for (int dik = 1; dik < 256; dik++)
            {
                char name[64];
                if (plat_KeyName(dik, name, sizeof(name)))
                    Objects.push_back({ GUID_Key, (DWORD)dik, (DWORD)(DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(dik)),
                                        name, -1 });
            }
        }
        s_Devices.push_back(this);
    }

    ~PlatDIDevice()
    {
        for (size_t i = 0; i < s_Devices.size(); i++)
            if (s_Devices[i] == this)
            {
                s_Devices.erase(s_Devices.begin() + i);
                break;
            }
    }

    PlatDIObject* ByOfs(DWORD ofs)
    {
        for (size_t i = 0; i < Objects.size(); i++)
            if (Objects[i].dwOfs == ofs)
                return &Objects[i];
        return NULL;
    }

    // An input: the state, and an event when the object has a row and
    // there is a buffer to put it in.
    void Input(DWORD ofs, DWORD data, bool bAxis)
    {
        PlatDIObject* o = ByOfs(ofs);
        if (!o)
            return;
        if (bAxis)
            Axis[ofs / 4] += (LONG)data;
        else
            Down[ofs] = (BYTE)data;
        if (!bAcquired || o->nAppOfs < 0 || !nBufferSize)
            return;
        if (Events.size() >= nBufferSize)
        {
            bOverflow = true;
            Events.pop_front();
        }
        DIDEVICEOBJECTDATA d;
        d.dwOfs = (DWORD)o->nAppOfs;
        d.dwData = data;
        d.dwTimeStamp = GetTickCount();
        d.dwSequence = ++s_nSequence;
        Events.push_back(d);
    }

    // IUnknown
    HRESULT QueryInterface(REFIID riid, void** ppv)
    {
        if (riid == IID_IUnknown || riid == IID_IDirectInputDeviceA || riid == IID_IDirectInputDevice2A)
        {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    ULONG AddRef() { return (ULONG)++nRef; }
    ULONG Release()
    {
        LONG n = --nRef;
        if (n <= 0)
        {
            if (bAcquired)
                Unacquire();
            delete this;
            return 0;
        }
        return (ULONG)n;
    }

    // IDirectInputDeviceA
    HRESULT GetCapabilities(LPDIDEVCAPS p)
    {
        if (!p)
            return DIERR_INVALIDPARAM;
        DWORD size = p->dwSize;
        memset(p, 0, size < sizeof(*p) ? size : sizeof(*p));
        p->dwSize = size;
        p->dwFlags = DIDC_ATTACHED;
        p->dwDevType = bMouse ? (DIDEVTYPE_MOUSE | (DIDEVTYPEMOUSE_TRADITIONAL << 8))
                              : (DIDEVTYPE_KEYBOARD | (DIDEVTYPEKEYBOARD_PCENH << 8));
        p->dwAxes = bMouse ? 3 : 0;
        p->dwButtons = bMouse ? 4 : (DWORD)Objects.size();
        return DI_OK;
    }

    HRESULT EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA cb, LPVOID ref, DWORD dwFlags)
    {
        DWORD kinds = dwFlags & 0xFF;
        for (size_t i = 0; i < Objects.size(); i++)
        {
            const PlatDIObject& o = Objects[i];
            if (kinds && !(o.dwType & kinds))
                continue;
            DIDEVICEOBJECTINSTANCEA inst;
            Describe(o, &inst);
            if (cb(&inst, ref) == DIENUM_STOP)
                break;
        }
        return DI_OK;
    }

    void Describe(const PlatDIObject& o, DIDEVICEOBJECTINSTANCEA* p)
    {
        memset(p, 0, sizeof(*p));
        p->dwSize = sizeof(*p);
        p->guidType = o.guidType;
        // DirectInput gives the offset in the data format in use
        p->dwOfs = bFormat && o.nAppOfs >= 0 ? (DWORD)o.nAppOfs : o.dwOfs;
        p->dwType = o.dwType;
        snprintf(p->tszName, sizeof(p->tszName), "%s", o.sName.c_str());
    }

    PlatDIObject* Find(LPCDIPROPHEADER ph)
    {
        for (size_t i = 0; i < Objects.size(); i++)
        {
            PlatDIObject& o = Objects[i];
            if (ph->dwHow == DIPH_BYID && (o.dwType & 0x00FFFFFF) == (ph->dwObj & 0x00FFFFFF))
                return &o;
            if (ph->dwHow == DIPH_BYOFFSET && (bFormat ? (DWORD)o.nAppOfs : o.dwOfs) == ph->dwObj)
                return &o;
        }
        return NULL;
    }

    HRESULT GetProperty(REFGUID rguid, LPDIPROPHEADER ph)
    {
        uintptr_t id = NOLF_DIPROP_ID(rguid);
        if (id == NOLF_DIPROP_ID(DIPROP_BUFFERSIZE))
        {
            ((LPDIPROPDWORD)ph)->dwData = nBufferSize;
            return DI_OK;
        }
        if (id == NOLF_DIPROP_ID(DIPROP_RANGE))
        {
            PlatDIObject* o = ph->dwHow == DIPH_DEVICE ? NULL : Find(ph);
            if (!o || !(o->dwType & DIDFT_AXIS))
                return DIERR_OBJECTNOTFOUND;
            ((LPDIPROPRANGE)ph)->lMin = DIPROPRANGE_NOMIN;      // a relative axis: unbounded
            ((LPDIPROPRANGE)ph)->lMax = DIPROPRANGE_NOMAX;
            return DI_OK;
        }
        if (id == NOLF_DIPROP_ID(DIPROP_GRANULARITY))
        {
            PlatDIObject* o = ph->dwHow == DIPH_DEVICE ? NULL : Find(ph);
            ((LPDIPROPDWORD)ph)->dwData = o && o->guidType == GUID_ZAxis ? 120 : 1;
            return DI_OK;
        }
        if (id == NOLF_DIPROP_ID(DIPROP_AXISMODE))
        {
            ((LPDIPROPDWORD)ph)->dwData = DIPROPAXISMODE_REL;
            return DI_OK;
        }
        return DIERR_UNSUPPORTED;
    }

    HRESULT SetProperty(REFGUID rguid, LPCDIPROPHEADER ph)
    {
        uintptr_t id = NOLF_DIPROP_ID(rguid);
        if (id == NOLF_DIPROP_ID(DIPROP_BUFFERSIZE))
        {
            if (bAcquired)
                return DIERR_ACQUIRED;
            nBufferSize = ((LPCDIPROPDWORD)ph)->dwData;
            if (nBufferSize > 1024)
                nBufferSize = 1024;
            Events.clear();
            return DI_OK;
        }
        return DI_PROPNOEFFECT;
    }

    HRESULT Acquire()
    {
        if (!bFormat)
            return DIERR_INVALIDPARAM;
        if (bAcquired)
            return S_FALSE;
        bAcquired = true;
        // the game's mouse look: the cursor held in the window, motion only
        if (bMouse && bExclusive)
            SDL_SetRelativeMouseMode(SDL_TRUE);
        return DI_OK;
    }

    HRESULT Unacquire()
    {
        if (!bAcquired)
            return DI_NOEFFECT;
        bAcquired = false;
        Events.clear();
        bOverflow = false;
        memset(Axis, 0, sizeof(Axis));
        if (bMouse && bExclusive)
            SDL_SetRelativeMouseMode(SDL_FALSE);
        return DI_OK;
    }

    HRESULT GetDeviceState(DWORD cb, LPVOID pData)
    {
        if (!bAcquired)
            return DIERR_NOTACQUIRED;
        plat_PumpEvents();
        memset(pData, 0, cb);
        for (size_t i = 0; i < Objects.size(); i++)
        {
            const PlatDIObject& o = Objects[i];
            if (o.nAppOfs < 0)
                continue;
            if (o.dwType & DIDFT_AXIS)
            {
                if ((DWORD)o.nAppOfs + 4 <= cb)
                    memcpy((BYTE*)pData + o.nAppOfs, &Axis[o.dwOfs / 4], 4);
            }
            else if ((DWORD)o.nAppOfs < cb)
                ((BYTE*)pData)[o.nAppOfs] = Down[o.dwOfs];
        }
        memset(Axis, 0, sizeof(Axis));      // relative: the motion since the last read
        return DI_OK;
    }

    HRESULT GetDeviceData(DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod, LPDWORD pdwInOut, DWORD dwFlags)
    {
        if (!bAcquired)
            return DIERR_NOTACQUIRED;
        if (!nBufferSize)
            return DIERR_NOTINITIALIZED;
        plat_PumpEvents();
        DWORD n = *pdwInOut, i = 0;
        if (!rgdod)
        {
            // a flush (n is INFINITE) or a count
            DWORD c = n < Events.size() ? n : (DWORD)Events.size();
            if (!(dwFlags & DIGDD_PEEK))
                Events.erase(Events.begin(), Events.begin() + c);
            *pdwInOut = c;
        }
        else
        {
            for (; i < n && i < Events.size(); i++)
                memcpy((BYTE*)rgdod + i * cbObjectData, &Events[i],
                       cbObjectData < sizeof(DIDEVICEOBJECTDATA) ? cbObjectData : sizeof(DIDEVICEOBJECTDATA));
            if (!(dwFlags & DIGDD_PEEK))
                Events.erase(Events.begin(), Events.begin() + i);
            *pdwInOut = i;
        }
        HRESULT r = bOverflow ? DI_BUFFEROVERFLOW : DI_OK;
        bOverflow = false;
        return r;
    }

    // Each row of the format takes the first object not yet taken that it
    // describes: its GUID when it names one, its type, its instance when it
    // names one.
    HRESULT SetDataFormat(LPCDIDATAFORMAT df)
    {
        if (bAcquired)
            return DIERR_ACQUIRED;
        // (the engine first sets a format of no objects, which is allowed)
        if (!df || (df->dwNumObjs && !df->rgodf))
            return DIERR_INVALIDPARAM;
        for (size_t i = 0; i < Objects.size(); i++)
            Objects[i].nAppOfs = -1;
        for (DWORD r = 0; r < df->dwNumObjs; r++)
        {
            const DIOBJECTDATAFORMAT& row = *(const DIOBJECTDATAFORMAT*)((const BYTE*)df->rgodf + r * df->dwObjSize);
            DWORD kinds = row.dwType & 0xFF;
            DWORD inst = row.dwType & DIDFT_INSTANCEMASK;
            for (size_t i = 0; i < Objects.size(); i++)
            {
                PlatDIObject& o = Objects[i];
                if (o.nAppOfs >= 0)
                    continue;
                if (row.pguid && !(*row.pguid == o.guidType))
                    continue;
                if (kinds && !(o.dwType & kinds))
                    continue;
                if (inst != DIDFT_ANYINSTANCE && inst != (o.dwType & DIDFT_INSTANCEMASK))
                    continue;
                o.nAppOfs = (int)row.dwOfs;
                break;
            }
        }
        nDataSize = df->dwDataSize;
        bFormat = true;
        return DI_OK;
    }

    HRESULT SetEventNotification(HANDLE) { return DI_OK; }

    HRESULT SetCooperativeLevel(HWND, DWORD dwFlags)
    {
        bExclusive = (dwFlags & DISCL_EXCLUSIVE) != 0;
        return DI_OK;
    }

    HRESULT GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA p, DWORD dwObj, DWORD dwHow)
    {
        DIPROPHEADER ph = { sizeof(DIPROPHEADER), sizeof(DIPROPHEADER), dwObj, dwHow };
        PlatDIObject* o = Find(&ph);
        if (!o)
            return DIERR_OBJECTNOTFOUND;
        Describe(*o, p);
        return DI_OK;
    }

    HRESULT GetDeviceInfo(LPDIDEVICEINSTANCEA p)
    {
        DWORD size = p->dwSize;
        memset(p, 0, size < sizeof(*p) ? size : sizeof(*p));
        p->dwSize = size;
        p->guidInstance = bMouse ? GUID_SysMouse : GUID_SysKeyboard;
        p->guidProduct = p->guidInstance;
        p->dwDevType = bMouse ? (DIDEVTYPE_MOUSE | (DIDEVTYPEMOUSE_TRADITIONAL << 8))
                              : (DIDEVTYPE_KEYBOARD | (DIDEVTYPEKEYBOARD_PCENH << 8));
        snprintf(p->tszInstanceName, sizeof(p->tszInstanceName), "%s", bMouse ? "Mouse" : "Keyboard");
        snprintf(p->tszProductName, sizeof(p->tszProductName), "%s", bMouse ? "Mouse" : "Keyboard");
        return DI_OK;
    }

    HRESULT RunControlPanel(HWND, DWORD) { return DI_OK; }
    HRESULT Initialize(HINSTANCE, DWORD, REFGUID) { return DI_OK; }

    // IDirectInputDevice2A: no force feedback; Poll has nothing to do
    HRESULT CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT* pp, LPUNKNOWN)
    {
        if (pp)
            *pp = NULL;
        return DIERR_UNSUPPORTED;
    }
    HRESULT EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) { return DI_OK; }
    HRESULT GetEffectInfo(LPDIEFFECTINFOA, REFGUID) { return DIERR_UNSUPPORTED; }
    HRESULT GetForceFeedbackState(LPDWORD) { return DIERR_UNSUPPORTED; }
    HRESULT SendForceFeedbackCommand(DWORD) { return DIERR_UNSUPPORTED; }
    HRESULT EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) { return DI_OK; }
    HRESULT Escape(LPDIEFFESCAPE) { return DIERR_UNSUPPORTED; }
    HRESULT Poll() { return DI_NOEFFECT; }
    HRESULT SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return DIERR_UNSUPPORTED; }
};

// A key's name, as the controls menu shows it; NULL for codes no key has.
static const char* plat_KeyName(int dik, char* buf, size_t n)
{
    for (int sc = 0; sc < SDL_NUM_SCANCODES; sc++)
        if (plat_SDLToDIK(sc) == dik)
        {
            const char* name = SDL_GetScancodeName((SDL_Scancode)sc);
            if (!name || !*name)
                return NULL;
            snprintf(buf, n, "%s", name);
            return buf;
        }
    return NULL;
}

// SDL's events, to the devices
static void plat_DIEvent(const void* p)
{
    const SDL_Event& e = *(const SDL_Event*)p;
    for (size_t i = 0; i < s_Devices.size(); i++)
    {
        PlatDIDevice* d = s_Devices[i];
        if (!d->bMouse && (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP))
        {
            if (e.key.repeat)
                continue;
            int dik = plat_SDLToDIK(e.key.keysym.scancode);
            if (dik > 0 && dik < 256)
                d->Input((DWORD)dik, e.type == SDL_KEYDOWN ? 0x80 : 0, false);
        }
        else if (d->bMouse && e.type == SDL_MOUSEMOTION)
        {
            if (e.motion.xrel)
                d->Input(0, (DWORD)e.motion.xrel, true);
            if (e.motion.yrel)
                d->Input(4, (DWORD)e.motion.yrel, true);
        }
        else if (d->bMouse && e.type == SDL_MOUSEWHEEL && e.wheel.y)
            d->Input(8, (DWORD)(LONG)(e.wheel.y * 120), true);
        else if (d->bMouse && (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP))
        {
            int b = -1;
            switch (e.button.button)
            {
            case SDL_BUTTON_LEFT:   b = 0; break;
            case SDL_BUTTON_RIGHT:  b = 1; break;
            case SDL_BUTTON_MIDDLE: b = 2; break;
            case SDL_BUTTON_X1:     b = 3; break;
            default: break;
            }
            if (b >= 0)
                d->Input((DWORD)(12 + b), e.type == SDL_MOUSEBUTTONDOWN ? 0x80 : 0, false);
        }
        else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        {
            // nothing stays held while the window is away
            for (size_t k = 0; k < d->Objects.size(); k++)
            {
                PlatDIObject& o = d->Objects[k];
                if (!(o.dwType & DIDFT_AXIS) && d->Down[o.dwOfs])
                    d->Input(o.dwOfs, 0, false);
            }
        }
    }
}

// ---- IDirectInputA --------------------------------------------------------------------------

struct PlatDirectInput : public IDirectInputA {
    LONG nRef;
    PlatDirectInput() : nRef(1) {}

    HRESULT QueryInterface(REFIID riid, void** ppv)
    {
        if (riid == IID_IUnknown || riid == IID_IDirectInputA)
        {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    ULONG AddRef() { return (ULONG)++nRef; }
    ULONG Release()
    {
        LONG n = --nRef;
        if (n <= 0)
        {
            delete this;
            return 0;
        }
        return (ULONG)n;
    }

    HRESULT CreateDevice(REFGUID rguid, LPDIRECTINPUTDEVICEA* pp, LPUNKNOWN)
    {
        if (!pp)
            return DIERR_INVALIDPARAM;
        *pp = NULL;
        if (rguid == GUID_SysKeyboard)
            *pp = new PlatDIDevice(false);
        else if (rguid == GUID_SysMouse)
            *pp = new PlatDIDevice(true);
        else
            return DIERR_DEVICENOTREG;
        return DI_OK;
    }

    HRESULT EnumDevices(DWORD dwDevType, LPDIENUMDEVICESCALLBACKA cb, LPVOID ref, DWORD)
    {
        const GUID* g[2] = { &GUID_SysKeyboard, &GUID_SysMouse };
        for (int i = 0; i < 2; i++)
        {
            PlatDIDevice d(i == 1);
            DIDEVICEINSTANCEA inst;
            inst.dwSize = sizeof(inst);
            d.GetDeviceInfo(&inst);
            (void)g;
            if (dwDevType && (inst.dwDevType & 0xFF) != (dwDevType & 0xFF))
                continue;
            if (cb(&inst, ref) == DIENUM_STOP)
                break;
        }
        return DI_OK;
    }

    HRESULT GetDeviceStatus(REFGUID rguid)
    {
        return rguid == GUID_SysKeyboard || rguid == GUID_SysMouse ? DI_OK : DI_NOTATTACHED;
    }
    HRESULT RunControlPanel(HWND, DWORD) { return DI_OK; }
    HRESULT Initialize(HINSTANCE, DWORD) { return DI_OK; }
};

extern "C" HRESULT DirectInputCreateA(HINSTANCE, DWORD, LPDIRECTINPUTA* ppDI, LPUNKNOWN)
{
    static bool s_bHooked;
    if (!s_bHooked)
    {
        plat_AddEventHook(plat_DIEvent);
        s_bHooked = true;
    }
    if (!ppDI)
        return DIERR_INVALIDPARAM;
    *ppDI = new PlatDirectInput;
    return DI_OK;
}

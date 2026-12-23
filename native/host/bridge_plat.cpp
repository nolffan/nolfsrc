// bridge_plat.cpp -- the platform layer (native/plat) for the game's code in
// the 64-bit builds (bridge.h): Windows' functions, and DirectInput's
// interfaces as objects the game can call.

#include "bridge.h"
#include "../plat/nolfplat.h"
#include <dinput.h>

#include <mutex>
#include <unordered_map>

// ---- interfaces -----------------------------------------------------------------------------------
//
// The game calls an object's methods through a table of 32-bit addresses.
// It is given a stand-in with such a table, whose functions pass the call on.

struct ComProxy {
    uint32_t  pTable, pad;
    IUnknown* pReal;
};
static std::mutex s_ComLock;
static std::unordered_map<IUnknown*, ComProxy*> s_Proxies;

template<class T> static uint32_t com_Table();
template<class T> static uint32_t com_To(T* p)
{
    if (!p)
        return 0;
    std::lock_guard<std::mutex> lock(s_ComLock);
    ComProxy*& x = s_Proxies[p];
    if (!x)
    {
        x = (ComProxy*)low_calloc(1, sizeof(ComProxy));
        x->pTable = com_Table<T>();
        x->pReal = p;
    }
    return (uint32_t)(uintptr_t)x;
}

template<class T> struct Pointer<T, std::enable_if_t<std::is_base_of_v<IUnknown, T>>> {
    static uint32_t To(T* p) { return com_To(p); }
    static T* From(uint32_t n) { return n ? (T*)((ComProxy*)(uintptr_t)n)->pReal : NULL; }
};

template<auto M, class T = decltype(M)> struct Method;
template<auto M, class R, class C, class... A> struct Method<M, R (C::*)(A...)> {
    static auto Call(uint32_t self, typename Arg<A>::In... in)
    {
        return Return<R>([&]() -> R { return (Pointer<C>::From(self)->*M)(Arg<A>(in).Get()...); });
    }
};

// Every interface an object here has is the same object.
static uint64_t com_QueryInterface(uint32_t self, uint32_t riid, uint32_t ppv)
{
    void* p = NULL;
    HRESULT r = Pointer<IUnknown>::From(self)->QueryInterface(*(const GUID*)(uintptr_t)riid, &p);
    *(uint32_t*)(uintptr_t)ppv = p ? self : 0;
    return (uint32_t)r;
}
static uint64_t com_Release(uint32_t self)
{
    ComProxy* x = (ComProxy*)(uintptr_t)self;
    IUnknown* p = x->pReal;
    ULONG n = p->Release();
    if (!n)
    {
        std::lock_guard<std::mutex> lock(s_ComLock);
        s_Proxies.erase(p);
        low_free(x);
    }
    return n;
}

static uint32_t com_Make(void* const* p, int n)
{
    uint32_t* t = (uint32_t*)low_malloc((3 + n) * 4);
    t[0] = image_LowFunction((void*)com_QueryInterface);
    t[1] = image_LowFunction((void*)Method<&IUnknown::AddRef>::Call);
    t[2] = image_LowFunction((void*)com_Release);
    for (int i = 0; i < n; i++)
        t[3 + i] = image_LowFunction(p[i]);
    return (uint32_t)(uintptr_t)t;
}
#define METHOD(iface, name) (void*)Method<&iface::name>::Call

template<> uint32_t com_Table<IUnknown>() { static uint32_t s = com_Make(NULL, 0); return s; }
template<> uint32_t com_Table<IDirectInputEffect>() { return com_Table<IUnknown>(); }     // (there are none)
template<> uint32_t com_Table<IDirectInputA>()
{
    static void* const p[] = {
        METHOD(IDirectInputA, CreateDevice), METHOD(IDirectInputA, EnumDevices), METHOD(IDirectInputA, GetDeviceStatus),
        METHOD(IDirectInputA, RunControlPanel), METHOD(IDirectInputA, Initialize),
    };
    static uint32_t s = com_Make(p, sizeof(p) / sizeof(p[0]));
    return s;
}
// (each device has the second interface's methods, whichever it is asked for as)
template<> uint32_t com_Table<IDirectInputDevice2A>()
{
    static void* const p[] = {
        METHOD(IDirectInputDevice2A, GetCapabilities), METHOD(IDirectInputDevice2A, EnumObjects),
        METHOD(IDirectInputDevice2A, GetProperty), METHOD(IDirectInputDevice2A, SetProperty),
        METHOD(IDirectInputDevice2A, Acquire), METHOD(IDirectInputDevice2A, Unacquire),
        METHOD(IDirectInputDevice2A, GetDeviceState), METHOD(IDirectInputDevice2A, GetDeviceData),
        METHOD(IDirectInputDevice2A, SetDataFormat), METHOD(IDirectInputDevice2A, SetEventNotification),
        METHOD(IDirectInputDevice2A, SetCooperativeLevel), METHOD(IDirectInputDevice2A, GetObjectInfo),
        METHOD(IDirectInputDevice2A, GetDeviceInfo), METHOD(IDirectInputDevice2A, RunControlPanel),
        METHOD(IDirectInputDevice2A, Initialize),
        METHOD(IDirectInputDevice2A, CreateEffect), METHOD(IDirectInputDevice2A, EnumEffects),
        METHOD(IDirectInputDevice2A, GetEffectInfo), METHOD(IDirectInputDevice2A, GetForceFeedbackState),
        METHOD(IDirectInputDevice2A, SendForceFeedbackCommand), METHOD(IDirectInputDevice2A, EnumCreatedEffectObjects),
        METHOD(IDirectInputDevice2A, Escape), METHOD(IDirectInputDevice2A, Poll),
        METHOD(IDirectInputDevice2A, SendDeviceData),
    };
    static uint32_t s = com_Make(p, sizeof(p) / sizeof(p[0]));
    return s;
}
template<> uint32_t com_Table<IDirectInputDeviceA>() { return com_Table<IDirectInputDevice2A>(); }

// ---- by hand ---------------------------------------------------------------------------------------

static uint64_t g_WaitForMultipleObjects(uint32_t n, uint32_t pHandles, uint32_t bAll, uint32_t nMs)
{
    HANDLE h[64];
    if (n > 64)
        return WAIT_FAILED;
    for (uint32_t i = 0; i < n; i++)
        h[i] = low_From(((const uint32_t*)(uintptr_t)pHandles)[i]);
    return WaitForMultipleObjects(n, h, (BOOL)bAll, nMs);
}
static uint64_t g_findfirst(uint32_t pSpec, uint32_t pData)
{
    return low_To((void*)_findfirst((const char*)(uintptr_t)pSpec, (struct _finddata_t*)(uintptr_t)pData));
}
static uint64_t g_findnext(uint32_t h, uint32_t pData)
{
    return (uint32_t)_findnext((intptr_t)low_From(h), (struct _finddata_t*)(uintptr_t)pData);
}
static uint64_t g_findclose(uint32_t h) { return (uint32_t)_findclose((intptr_t)low_From(h)); }
extern "C" uintptr_t _beginthread(void (*pStart)(void*), unsigned nStack, void* pParam);
static uint64_t g_beginthread(uint32_t pStart, uint32_t nStack, uint32_t pParam)
{
    return low_To((void*)_beginthread((void (*)(void*))(uintptr_t)pStart, nStack, (void*)(uintptr_t)pParam));
}

// declared where they are defined
struct PlatOSVersionInfo { DWORD n; };       // (only passed on)
extern "C" {
HANDLE CreateEventA(void* s, BOOL m, BOOL i, const char* n);
HANDLE CreateFileA(const char* pName, DWORD nAccess, DWORD, void*, DWORD nCreation, DWORD, HANDLE);
DWORD  SetFilePointer(HANDLE h, LONG nDist, LONG* pHigh, DWORD nMethod);
BOOL   GetVersionExA(PlatOSVersionInfo* p);
HANDLE GetProcessHeap(void);
UINT   HeapCompact(HANDLE, DWORD);
BOOL   IsBadReadPtr(const void* p, UINT_PTR);
int    MultiByteToWideChar(unsigned int, unsigned int, const char* pIn, int nIn, unsigned short* pOut, int nOut);
void   _endthread(void);
int    nolf_purecall(void);
void   nolf_unresolved(const char* pName);
#undef LoadStringA
#undef FormatMessageA
int    LoadStringA(HINSTANCE h, UINT nID, char* pBuf, int nMax);
DWORD  FormatMessageA(DWORD nFlags, LPCVOID pSource, DWORD nId, DWORD nLang, char* pBuf, DWORD nSize, va_list* pArgs);
}

extern "C" DWORD plat_XInputGetState(DWORD nUser, void* pState);
extern "C" void  plat_SetInPlay(int bInPlay);
extern "C" void  plat_TakeMouseMotion(int* pX, int* pY);
#include "../plat/nolfplat_music.h"
uint32_t bridge_XInput() { return image_LowFunction((void*)Thunk<&plat_XInputGetState>::Call); }

static const Import s_List[] = {
    IMPORT(plat_SetInPlay), IMPORT(plat_TakeMouseMotion),
    IMPORT(mus_Load), IMPORT(mus_StyleBand), IMPORT(mus_StyleMotif), IMPORT(mus_BandSegment), IMPORT(mus_Free), IMPORT(mus_Play),
    IMPORT(mus_Stop), IMPORT(mus_IsPlaying), IMPORT(mus_Notification), IMPORT(mus_SetVolume), IMPORT(mus_SetReverb),
    IMPORT(AdjustWindowRect), IMPORT(BeginPaint), IMPORT(ClipCursor), IMPORT(CloseHandle), IMPORT(CoCreateInstance),
    IMPORT(CoInitialize), IMPORT(CoUninitialize), IMPORT(CreateCompatibleDC), IMPORT(CreateDIBSection),
    IMPORT(CreateDirectory), IMPORT(CreateEvent), IMPORT(CreateEventA), IMPORT(CreateFileA), IMPORT(CreateFont),
    IMPORT(CreateThread), IMPORT(CreateWindowEx), IMPORT(DebugBreak), IMPORT(DefWindowProc),
    IMPORT(DeleteCriticalSection), IMPORT(DeleteDC), IMPORT(DeleteObject), IMPORT(DestroyWindow),
    IMPORT(DirectInputCreateA), IMPORT(DispatchMessage), IMPORT(EndPaint), IMPORT(EnterCriticalSection),
    IMPORT(EnumDisplaySettings), IMPORT(FindResource), IMPORT(FindWindow), IMPORT(FormatMessage),
    IMPORT(FormatMessageA), IMPORT(FreeLibrary), IMPORT(GetAsyncKeyState), IMPORT(GetClassLong),
    IMPORT(GetClientRect), IMPORT(GetCurrentProcess), IMPORT(GetCursorPos), IMPORT(GetDC), IMPORT(GetDesktopWindow),
    IMPORT(GetDriveType), IMPORT(GetEnvironmentVariable), IMPORT(GetFocus), IMPORT(GetForegroundWindow),
    IMPORT(GetKeyState), IMPORT(GetKeyboardLayout), IMPORT(GetKeyboardState), IMPORT(GetLastError),
    IMPORT(GetLocalTime), IMPORT(GetModuleFileName), IMPORT(GetModuleHandle), IMPORT(GetParent),
    IMPORT(GetPrivateProfileString), IMPORT(GetProcAddress), IMPORT(GetProcessHeap), IMPORT(GetStockObject),
    IMPORT(GetSystemMetrics), IMPORT(GetTempFileName), IMPORT(GetTempPath), IMPORT(GetTextCharacterExtra),
    IMPORT(GetTextExtentPoint32), IMPORT(GetTickCount), IMPORT(GetVersionExA), IMPORT(GetWindowLong),
    IMPORT(GetWindowRect), IMPORT(GetWindowText), IMPORT(HeapCompact), IMPORT(InitializeCriticalSection),
    IMPORT(InterlockedDecrement), IMPORT(InterlockedExchange), IMPORT(InterlockedIncrement), IMPORT(InvalidateRect),
    IMPORT(IsBadReadPtr), IMPORT(IsIconic), IMPORT(LeaveCriticalSection), IMPORT(LoadCursor), IMPORT(LoadIcon),
    IMPORT(LoadImage), IMPORT(LoadLibrary), IMPORT(LoadLibraryA), IMPORT(LoadResource), IMPORT(LoadString),
    IMPORT(LoadStringA), IMPORT(LocalFree), IMPORT(LockResource), IMPORT(MapVirtualKey), IMPORT(MapVirtualKeyEx),
    IMPORT(MapWindowPoints), IMPORT(MessageBox), IMPORT(MessageBoxA), IMPORT(MulDiv), IMPORT(MultiByteToWideChar),
    IMPORT(OpenFile), IMPORT(OutputDebugString), IMPORT(OutputDebugStringA), IMPORT(PeekMessage),
    IMPORT(PostQuitMessage), IMPORT(PulseEvent), IMPORT(QueryPerformanceCounter), IMPORT(QueryPerformanceFrequency),
    IMPORT(Rectangle), IMPORT(RegCloseKey), IMPORT(RegCreateKeyEx), IMPORT(RegDeleteKey), IMPORT(RegDeleteValue),
    IMPORT(RegQueryValueEx), IMPORT(RegSetValueEx), IMPORT(RegisterClass), IMPORT(ReleaseDC), IMPORT(ResetEvent),
    IMPORT(ResumeThread), IMPORT(SelectObject), IMPORT(SendMessage), IMPORT(SetBkColor), IMPORT(SetBkMode),
    IMPORT(SetCurrentDirectory), IMPORT(SetCursor), IMPORT(SetCursorPos), IMPORT(SetEnvironmentVariable),
    IMPORT(SetErrorMode), IMPORT(SetEvent), IMPORT(SetFilePointer), IMPORT(SetFocus), IMPORT(SetPriorityClass),
    IMPORT(SetRect), IMPORT(SetTextCharacterExtra), IMPORT(SetTextColor), IMPORT(SetThreadPriority),
    IMPORT(SetWindowLong), IMPORT(SetWindowPos), IMPORT(SetWindowText), IMPORT(ShowCursor), IMPORT(ShowWindow),
    IMPORT(SizeofResource), IMPORT(Sleep), IMPORT(SystemParametersInfo), IMPORT(TextOut), IMPORT(ToAscii),
    IMPORT(TranslateMessage), IMPORT(UpdateWindow), IMPORT(WaitForSingleObject), IMPORT(WritePrivateProfileString),
    IMPORT(_endthread), IMPORT(_set_new_handler), IMPORT(_splitpath), IMPORT(_strlwr), IMPORT(_strupr),
    IMPORT(nolf_purecall), IMPORT(nolf_unresolved), IMPORT(remove),
    IMPORT(strupr), IMPORT(timeBeginPeriod), IMPORT(timeGetTime),
    IMPORT_RAW(WaitForMultipleObjects, g_WaitForMultipleObjects), IMPORT_RAW(_findfirst, g_findfirst),
    IMPORT_RAW(_findnext, g_findnext), IMPORT_RAW(_findclose, g_findclose), IMPORT_RAW(_beginthread, g_beginthread),
    { "CallWindowProc", (void*)Thunk<(LRESULT (*)(FARPROC, HWND, UINT, WPARAM, LPARAM))&CallWindowProc>::Call },
    IMPORT_AS(_purecall, nolf_purecall),
    { NULL, NULL }
};

void bridge_Plat() { image_AddImports(s_List); }

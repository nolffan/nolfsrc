// nolfplat_thread.cpp -- threads, events and critical sections (nolfwin.h)
// on pthreads: the engine's loader thread and sound updates, the game's
// loading-screen thread.

#include "nolfplat.h"

#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <setjmp.h>
#include <thread>

// ---- critical sections: recursive, as Windows' are --------------------------------------

void InitializeCriticalSection(CRITICAL_SECTION* p)
{
    p->pImpl = new std::recursive_mutex;
}

void DeleteCriticalSection(CRITICAL_SECTION* p)
{
    delete (std::recursive_mutex*)(void*)p->pImpl;
    p->pImpl = NULL;
}

void EnterCriticalSection(CRITICAL_SECTION* p)
{
    if (!p->pImpl)                  // used before Initialize (a static the game zeroed)
        p->pImpl = new std::recursive_mutex;
    ((std::recursive_mutex*)(void*)p->pImpl)->lock();
}

void LeaveCriticalSection(CRITICAL_SECTION* p)
{
    if (p->pImpl)
        ((std::recursive_mutex*)(void*)p->pImpl)->unlock();
}

LONG InterlockedIncrement(LONG volatile* p)   { return __sync_add_and_fetch(p, 1); }
LONG InterlockedDecrement(LONG volatile* p)   { return __sync_sub_and_fetch(p, 1); }
LONG InterlockedExchange(LONG volatile* p, LONG v) { return __sync_lock_test_and_set(p, v); }

// ---- events ---------------------------------------------------------------------------------

struct PlatEvent : PlatHandle {
    std::mutex              m;
    std::condition_variable cv;
    bool                    bManual, bSet;
    PlatEvent(bool manual, bool set) : PlatHandle(EVENT), bManual(manual), bSet(set) {}
};

HANDLE CreateEvent(void*, BOOL bManualReset, BOOL bInitialState, const char*)
{
    return new PlatEvent(bManualReset != 0, bInitialState != 0);
}
extern "C" HANDLE CreateEventA(void* s, BOOL m, BOOL i, const char* n) { return CreateEvent(s, m, i, n); }

BOOL SetEvent(HANDLE h)
{
    PlatEvent* e = (PlatEvent*)h;
    if (!e || e->eKind != PlatHandle::EVENT)
        return FALSE;
    std::lock_guard<std::mutex> lock(e->m);
    e->bSet = true;
    if (e->bManual)
        e->cv.notify_all();
    else
        e->cv.notify_one();
    return TRUE;
}

BOOL ResetEvent(HANDLE h)
{
    PlatEvent* e = (PlatEvent*)h;
    if (!e || e->eKind != PlatHandle::EVENT)
        return FALSE;
    std::lock_guard<std::mutex> lock(e->m);
    e->bSet = false;
    return TRUE;
}

// Wakes whoever waits now, then leaves the event reset.
BOOL PulseEvent(HANDLE h)
{
    PlatEvent* e = (PlatEvent*)h;
    if (!e || e->eKind != PlatHandle::EVENT)
        return FALSE;
    std::lock_guard<std::mutex> lock(e->m);
    if (e->bManual)
        e->cv.notify_all();
    else
        e->cv.notify_one();
    e->bSet = false;
    return TRUE;
}

// ---- threads --------------------------------------------------------------------------------

struct PlatThread : PlatHandle {
    std::mutex              m;
    std::condition_variable cv;
    pthread_t               thread;
    LPTHREAD_START_ROUTINE  pStart;
    void*                   pParam;
    bool                    bDone, bSuspended, bJoined;
    DWORD                   nExit;
    PlatThread() : PlatHandle(THREAD), pStart(NULL), pParam(NULL), bDone(false), bSuspended(false), bJoined(false),
                   nExit(STILL_ACTIVE) {}
};

static thread_local DWORD s_nThreadId;
static DWORD s_nNextThreadId = 1;

// where _endthread goes: pthread_exit would look for the way out through the
// game's frames, which have nothing to tell it
static thread_local jmp_buf s_EndThread;

static void* plat_ThreadMain(void* p)
{
    PlatThread* t = (PlatThread*)p;
    {
        std::unique_lock<std::mutex> lock(t->m);
        t->cv.wait(lock, [t] { return !t->bSuspended; });
    }
    s_nThreadId = __sync_add_and_fetch(&s_nNextThreadId, 1);
    DWORD r = 0;
    if (!setjmp(s_EndThread))
        r = NOLF_CALL(t->pStart, t->pParam);
    std::lock_guard<std::mutex> lock(t->m);
    t->nExit = r;
    t->bDone = true;
    t->cv.notify_all();
    return NULL;
}

HANDLE CreateThread(void*, size_t nStack, LPTHREAD_START_ROUTINE pStart, LPVOID pParam, DWORD nFlags, LPDWORD pId)
{
    PlatThread* t = new PlatThread;
    t->pStart = pStart;
    t->pParam = pParam;
    t->bSuspended = (nFlags & CREATE_SUSPENDED) != 0;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    // Windows' default stack is 1 MB; the loaders recurse
    if (nStack < 0x100000)
        nStack = 0x100000;
#ifdef __LP64__
    // the game's pointers reach its stack too (kept: threads are few)
    if (void* pStack = low_Map(nStack))
        pthread_attr_setstack(&attr, pStack, nStack);
#else
    pthread_attr_setstacksize(&attr, nStack);
#endif
    if (pthread_create(&t->thread, &attr, plat_ThreadMain, t))
    {
        pthread_attr_destroy(&attr);
        delete t;
        return NULL;
    }
    pthread_attr_destroy(&attr);
    if (pId)
        *pId = (DWORD)(uintptr_t)t;
    return t;
}

DWORD ResumeThread(HANDLE h)
{
    PlatThread* t = (PlatThread*)h;
    if (!t || t->eKind != PlatHandle::THREAD)
        return (DWORD)-1;
    std::lock_guard<std::mutex> lock(t->m);
    DWORD was = t->bSuspended ? 1 : 0;
    t->bSuspended = false;
    t->cv.notify_all();
    return was;
}

DWORD  SuspendThread(HANDLE) { return 0; }         // only ever asked of a thread's own start
BOOL   SetThreadPriority(HANDLE, int) { return TRUE; }
BOOL   TerminateThread(HANDLE, DWORD) { plat_Log("nolf: TerminateThread is not supported"); return FALSE; }
HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }
DWORD  GetCurrentThreadId(void)
{
    if (!s_nThreadId)
        s_nThreadId = 1;            // the main thread
    return s_nThreadId;
}

BOOL GetExitCodeThread(HANDLE h, LPDWORD pExit)
{
    PlatThread* t = (PlatThread*)h;
    if (!t || t->eKind != PlatHandle::THREAD)
        return FALSE;
    std::lock_guard<std::mutex> lock(t->m);
    *pExit = t->bDone ? t->nExit : STILL_ACTIVE;
    return TRUE;
}

// The C runtime's threads: _beginthread's function returns nothing.
struct PlatBeginThread {
    void (*pStart)(void*);
    void* pParam;
};

static DWORD plat_BeginThreadMain(void* p)
{
    PlatBeginThread b = *(PlatBeginThread*)p;
    delete (PlatBeginThread*)p;
    NOLF_CALL(b.pStart, b.pParam);
    return 0;
}

extern "C" uintptr_t _beginthread(void (*pStart)(void*), unsigned nStack, void* pParam)
{
    PlatBeginThread* b = new PlatBeginThread;
    b->pStart = pStart;
    b->pParam = pParam;
    HANDLE h = CreateThread(NULL, nStack, plat_BeginThreadMain, b, 0, NULL);
    return h ? (uintptr_t)h : (uintptr_t)-1;
}

extern "C" void _endthread(void) { longjmp(s_EndThread, 1); }

// ---- waiting and closing ----------------------------------------------------------------------

static bool plat_WaitOne(PlatHandle* h, DWORD nMs)
{
    std::chrono::milliseconds d(nMs);
    if (h->eKind == PlatHandle::EVENT)
    {
        PlatEvent* e = (PlatEvent*)h;
        std::unique_lock<std::mutex> lock(e->m);
        bool ok = nMs == INFINITE ? (e->cv.wait(lock, [e] { return e->bSet; }), true)
                                  : e->cv.wait_for(lock, d, [e] { return e->bSet; });
        if (ok && !e->bManual)
            e->bSet = false;
        return ok;
    }
    if (h->eKind == PlatHandle::THREAD)
    {
        PlatThread* t = (PlatThread*)h;
        std::unique_lock<std::mutex> lock(t->m);
        return nMs == INFINITE ? (t->cv.wait(lock, [t] { return t->bDone; }), true)
                               : t->cv.wait_for(lock, d, [t] { return t->bDone; });
    }
    return true;
}

DWORD WaitForSingleObject(HANDLE h, DWORD nMs)
{
    if (!h || h == INVALID_HANDLE_VALUE)
        return WAIT_FAILED;
    return plat_WaitOne((PlatHandle*)h, nMs) ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

// Any of several: polled, a millisecond apart (the engine waits on two
// events at most).
DWORD WaitForMultipleObjects(DWORD n, const HANDLE* p, BOOL bAll, DWORD nMs)
{
    DWORD nStart = GetTickCount();
    for (;;)
    {
        DWORD nSignalled = 0, nFirst = (DWORD)-1;
        for (DWORD i = 0; i < n; i++)
            if (plat_WaitOne((PlatHandle*)p[i], 0))
            {
                nSignalled++;
                if (nFirst == (DWORD)-1)
                    nFirst = i;
                if (!bAll)
                    return WAIT_OBJECT_0 + i;
            }
        if (bAll && nSignalled == n)
            return WAIT_OBJECT_0;
        if (nMs != INFINITE && GetTickCount() - nStart >= nMs)
            return WAIT_TIMEOUT;
        Sleep(1);
    }
}

BOOL CloseHandle(HANDLE h)
{
    if (!h || h == INVALID_HANDLE_VALUE || (intptr_t)h == -2)
        return FALSE;
    PlatHandle* ph = (PlatHandle*)h;
    if (ph->eKind == PlatHandle::THREAD)
    {
        // a thread's handle closes without ending it: let it run on
        PlatThread* t = (PlatThread*)ph;
        bool bDone;
        {
            std::lock_guard<std::mutex> lock(t->m);
            bDone = t->bDone;
        }
        if (bDone)
        {
            pthread_join(t->thread, NULL);
            delete t;
        }
        else
            pthread_detach(t->thread);      // leaked deliberately: it still runs
        return TRUE;
    }
    delete ph;
    return TRUE;
}

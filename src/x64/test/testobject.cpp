// The object.lto that the test's server loads. It hands every call to the
// real one, which the variable TEST_OBJECT names, and keeps the server's
// interface, which the engine gives to object.lto only, for host.cpp.
#include <windows.h>
#include <stdio.h>

static void* g_pServer;

static HMODULE g_hReal;

static HMODULE RealModule()
{
	char path[MAX_PATH];
	if (!g_hReal && GetEnvironmentVariableA("TEST_OBJECT", path, sizeof(path)))
	{
		g_hReal = LoadLibraryA(path);
		if (!g_hReal) printf("cannot load %s: error %lu\n", path, GetLastError());
	}
	return g_hReal;
}

// The engine unloads object.lto before the server is gone, and the
// destructors of the game's static objects count on that: they call it.
BOOL WINAPI DllMain(HINSTANCE, DWORD dwReason, LPVOID pExiting)
{
	if (dwReason == DLL_PROCESS_DETACH && !pExiting && g_hReal) FreeLibrary(g_hReal);
	return TRUE;
}

static FARPROC Real(const char* name) { return RealModule() ? GetProcAddress(RealModule(), name) : NULL; }

#define EXPORT extern "C" __declspec(dllexport)

EXPORT void* ObjectDLLSetup(int* pCount, void* pServer, int* pVersion)
{
	g_pServer = pServer;
	return ((void* (*)(int*, void*, int*))Real("ObjectDLLSetup"))(pCount, pServer, pVersion);
}

EXPORT void GetServerShellFunctions(void* pCreate, void* pDelete)
{
	((void (*)(void*, void*))Real("GetServerShellFunctions"))(pCreate, pDelete);
}

EXPORT int GetServerShellVersion()
{
	return ((int (*)())Real("GetServerShellVersion"))();
}

EXPORT void SetInstanceHandle(void*)
{
	FARPROC f = Real("SetInstanceHandle");
	if (f) ((void (*)(void*))f)(RealModule());
}

EXPORT void* TestServer() { return g_pServer; }
EXPORT void* TestRealModule() { return RealModule(); }

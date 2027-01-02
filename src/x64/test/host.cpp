// The 64-bit build's test: host a level with server.dll and object.lto, and
// let clients join it over UDP and play (client.h). build/x64test.py runs it.
//
//     host.exe <world> <frames> <single|deathmatch|assault> <players> <resource>...
//
// It exits with 0 if the level ran for that many frames and every player got
// into it: at the start, and in a single player game also after a save and a
// load. 3 is a crash, and the output then has the stack.
#include <winsock2.h>
#include <windows.h>
#include <dbghelp.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>

#include "ltbasedefs.h"
#include "server_interface.h"
#include "iltserver.h"
#include "iltphysics.h"
#include "iltmessage.h"

ILTServer* g_pLTServer;

#include "client.h"

static void PrintStack(CONTEXT c)
{
	HANDLE process = GetCurrentProcess(), thread = GetCurrentThread();
	SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
	SymInitialize(process, 0, TRUE);
	if (!c.Rip)   // a call through a null pointer: start from the caller
	{
		c.Rip = *(DWORD64*)c.Rsp;
		c.Rsp += 8;
	}
	STACKFRAME64 f = {};
	f.AddrPC.Offset = c.Rip;
	f.AddrStack.Offset = c.Rsp;
	f.AddrFrame.Offset = c.Rbp;
	f.AddrPC.Mode = f.AddrStack.Mode = f.AddrFrame.Mode = AddrModeFlat;
	for (int i = 0; i < 24; i++)
	{
		if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &f, &c, 0, SymFunctionTableAccess64, SymGetModuleBase64, 0) || !f.AddrPC.Offset)
			break;
		char buffer[sizeof(SYMBOL_INFO) + 400] = {};
		SYMBOL_INFO* symbol = (SYMBOL_INFO*)buffer;
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = 399;
		DWORD64 address = f.AddrPC.Offset - (i ? 1 : 0), offset = 0;
		DWORD column = 0;
		IMAGEHLP_LINE64 line = { sizeof(line) };
		BOOL named = SymFromAddr(process, address, &offset, symbol), lined = SymGetLineFromAddr64(process, address, &column, &line);
		printf("  #%d %016llx %s+0x%llx %s:%lu\n", i, address, named ? symbol->Name : "?", offset, lined ? line.FileName : "", lined ? line.LineNumber : 0);
	}
}

static LONG WINAPI OnException(EXCEPTION_POINTERS* e)
{
	DWORD code = e->ExceptionRecord->ExceptionCode;
	if (code < 0xC0000000 && code != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
	printf("CRASH %08lx at %p\n", code, e->ExceptionRecord->ExceptionAddress);
	PrintStack(*e->ContextRecord);
	TerminateProcess(GetCurrentProcess(), 3);
	return 0;
}

// The modules under test read the time from here. So a run does not wait for
// the real clock, and two runs see the same times.
static DWORD g_nTime = 100000;
static DWORD WINAPI TestTime() { return g_nTime; }
static BOOL WINAPI TestCounter(LARGE_INTEGER* p) { p->QuadPart = (LONGLONG)g_nTime * 1000; return TRUE; }
static BOOL WINAPI TestFrequency(LARGE_INTEGER* p) { p->QuadPart = 1000000; return TRUE; }

static void UseTestClock(HMODULE module)
{
	struct { const char* dll; const char* name; void* ours; } calls[] = {
		{ "winmm", "timeGetTime", (void*)TestTime },
		{ "kernel32", "QueryPerformanceCounter", (void*)TestCounter },
		{ "kernel32", "QueryPerformanceFrequency", (void*)TestFrequency },
	};
	BYTE* base = (BYTE*)module;
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
	IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
	for (; d->Name; d++)
		for (void** import = (void**)(base + d->FirstThunk); *import; import++)
			for (auto& call : calls)
				if (*import == (void*)GetProcAddress(LoadLibraryA(call.dll), call.name))
				{
					DWORD old;
					VirtualProtect(import, sizeof(*import), PAGE_READWRITE, &old);
					*import = call.ours;
					VirtualProtect(import, sizeof(*import), old, &old);
					break;
				}
}

// What testobject.cpp keeps. The engine loads it from a copy with another name.
static void* FromTestObject(const char* name)
{
	HMODULE modules[256];
	DWORD size = 0;
	K32EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &size);
	for (DWORD i = 0; i < size / sizeof(HMODULE) && i < 256; i++)
		if (FARPROC f = GetProcAddress(modules[i], name)) return ((void* (*)())f)();
	return 0;
}

class App : public ServerAppHandler
{
public:
	virtual LTRESULT ShellMessageFn(char*, uint32) { return LT_OK; }
	virtual LTRESULT ConsoleOutputFn(char* s) { printf("| %s\n", s); return LT_OK; }
	virtual LTRESULT OutOfMemory() { printf("out of memory\n"); return LT_OK; }
};

static int Fail(ServerInterface* pServer, const char* what)
{
	char error[500] = "";
	pServer->GetErrorString(error, sizeof(error));
	printf("FAILED: %s: error %d: %s\n", what, pServer->GetErrorCode(), error);
	return 1;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, 0, _IONBF, 0);
	if (argc < 6) { printf("usage: host <world> <frames> <single|deathmatch|assault> <players> <resource>...\n"); return 2; }
	char* world = argv[1];
	int frames = atoi(argv[2]), players = atoi(argv[4]);
	if (players > 16) players = 16;
	int type = !strcmp(argv[3], "assault") ? 1 : !strcmp(argv[3], "deathmatch") ? 2 : 0;

	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
	AddVectoredExceptionHandler(1, OnException);
	UseTestClock(GetModuleHandleA("server.dll"));

	static App app;
	LTGUID guid = {};
	ServerInterface* pServer = 0;
	int status = CreateServer(SI_VERSION, guid, &pServer);
	if (status) { printf("FAILED: CreateServer: %d\n", status); return 1; }
	pServer->SetAppHandler(&app);
	if (!pServer->AddResources(argv + 5, argc - 5)) return Fail(pServer, "AddResources");
	if (!pServer->InitNetworking(0, 0)) return Fail(pServer, "InitNetworking");
	if (type)
	{
		// NetDefs.h's NetGame, packed: a name and a type, then the list of levels
		static BYTE info[(25 + 2 + 50 * 128 + 1 + 20 * 4 + 4 + 16 + 3) & ~3];
		info[25] = (BYTE)type;
		info[26] = 1;
		strcpy((char*)info + 27, world);
		pServer->SetGameInfo(info, sizeof(info));
	}
	if (!pServer->LoadBinaries()) return Fail(pServer, "LoadBinaries");
	g_pLTServer = (ILTServer*)FromTestObject("TestServer");
	HMODULE object = (HMODULE)FromTestObject("TestRealModule");
	if (!g_pLTServer || !object) { printf("FAILED: the test's object.lto was not loaded\n"); return 1; }
	UseTestClock(object);
	if (g_pLTServer->LoadWorld(world, LOADWORLD_LOADWORLDOBJECTS) != LT_OK) return Fail(pServer, "LoadWorld");
	if (g_pLTServer->RunWorld() != LT_OK) return Fail(pServer, "RunWorld");

	NetService* pService = 0;
	pServer->GetServiceList(pService);
	if (!pService || !pServer->SelectService(pService->m_handle)) return Fail(pServer, "SelectService");
	pServer->FreeServiceList(pService);
	static NetHost host;
	host.m_dwMaxPlayers = 16;
	strcpy(host.m_sName, "test");
	int port = 20000 + GetCurrentProcessId() * 7 % 30000;   // levels are tested side by side
	for (; port < 60000; port++)
	{
		host.m_Port = port;
		if (pServer->HostGame(host)) break;
	}
	if (port == 60000) return Fail(pServer, "HostGame");

	static Player player[16];
	for (int i = 0; i < players; i++) player[i].Join(port, i, guid, type != 0, world, frames);
	for (int frame = 0; frame < frames; frame++)
	{
		g_nTime += 47;   // not 50: the clients' update rate would then fall on the edge
		if (!pServer->Update(0)) return Fail(pServer, "Update");
		for (int i = 0; i < players; i++) player[i].Update();
	}
	bool good = true;
	for (int i = 0; i < players; i++) good &= player[i].Leave();
	g_nTime += 47;
	if (!pServer->Update(0)) return Fail(pServer, "Update");
	DeleteServer();
	printf("%s\n", good ? "PASSED" : "FAILED");
	return good ? 0 : 1;
}

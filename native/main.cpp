// main.cpp -- the native program's entry: lithtech.exe's WinMain, with the
// command line put back together from the arguments.
//
//   nolf [arguments]         run in the game directory (or NOLF_DIR=<dir>)
//
// With no arguments it runs with those in nolfcmds.txt, as the launcher
// does, when the game directory has that file: the Windows build's game
// directory (with its .rez archives, nolfcmds.txt, autoexec.cfg and the
// custom/ folder) is the one this runs from.
//
// A folder nolfdata beside the program (native/tools/setupdata.py makes it)
// is loaded after the game's own archives. NOLF_ARGS=<arguments> adds to
// what nolfcmds.txt says.

#include <windows.h>

#include <stdio.h>
#ifdef __ANDROID__
#include <SDL.h>
#include <algorithm>
#endif
#include <stdlib.h>
#include <string>
#include <unistd.h>

#ifdef __LP64__
#include "host/image.h"
#include "host/low.h"
void bridge_Crt();
void bridge_Plat();
void bridge_Miles();
void bridge_Render();
#endif

// (clang gives WinMain Windows' convention in this target, whatever it says)
extern "C" __attribute__((stdcall)) int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* pCmdLine, int nShowCmd);

// the platform layer's (native/plat): a game-directory path in any case
std::string plat_Path(const char* pWin);
std::string plat_ExeDir();                      // the program's

// nolfcmds.txt as one line, without the program's name it may start with.
static std::string ReadCmdFile()
{
    std::string s;
    if (FILE* f = fopen(plat_Path("nolfcmds.txt").c_str(), "rb"))
    {
        int c;
        while ((c = fgetc(f)) != EOF)
            s += c == '\r' || c == '\n' || c == '\t' ? ' ' : (char)c;
        fclose(f);
    }
    size_t b = s.find_first_not_of(' ');
    if (b == std::string::npos)
        return "";
    if (s[b] != '-' && s[b] != '+')
    {
        b = s.find(' ', b);
        if (b == std::string::npos)
            return "";
    }
    return s.substr(b);
}

// The engine writes autoexec.cfg when it ends, and the game directory may be
// the Windows game's: keep the file as it was before the first run here.
static void KeepSettings()
{
    std::string keep = plat_Path("autoexec.cfg.before-native");
    FILE* in = access(keep.c_str(), F_OK) == 0 ? NULL : fopen(plat_Path("autoexec.cfg").c_str(), "rb");
    if (!in)
        return;
    if (FILE* out = fopen(keep.c_str(), "wb"))
    {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        fclose(out);
    }
    fclose(in);
}

static std::string DataDir()
{
    std::string beside = plat_Path("nolfdata");         // in the game directory, or
    if (access(beside.c_str(), R_OK) == 0)
        return beside;
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n <= 0)
        return "";
    exe[n] = 0;
    std::string d = exe;
    d = d.substr(0, d.rfind('/')) + "/nolfdata";
    return access(d.c_str(), R_OK) == 0 ? d : "";
}

// The game, on its own thread in the 64-bit builds: they keep 32-bit
// pointers in it (native/tools/ir32.py), to its stack as well.
#ifdef __LP64__
static int RunGame(void* pCmd)
{
    std::string exe = plat_ExeDir() + "/libnolf_engine.so";
    Image* pEngine = image_Open(exe.c_str());
    if (!pEngine)
        return 1;
    int (*pWinMain)(uint64_t, uint64_t, uint64_t, uint64_t) =
        (int (*)(uint64_t, uint64_t, uint64_t, uint64_t))image_Symbol(pEngine, "WinMain");
    return pWinMain(low_To(GetModuleHandle(NULL)), 0, (uintptr_t)low_strdup((const char*)pCmd), SW_SHOWNORMAL);
}
static int Run(const char* pCmd)
{
    image_CatchCrashes();
    bridge_Crt();
    bridge_Plat();
    bridge_Miles();
    bridge_Render();
    return image_RunLow(RunGame, (void*)pCmd);
}
#else
static int Run(const char* pCmd) { return WinMain(GetModuleHandle(NULL), NULL, (char*)pCmd, SW_SHOWNORMAL); }
#endif

#ifdef __ANDROID__
// NolfActivity starts this on SDL's thread, with NOLF_DIR set.
static std::string ScreenArgs()
{
    SDL_DisplayMode dm;
    int w = 1920, h = 1080;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0 && SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0)
        w = std::max(dm.w, dm.h), h = std::min(dm.w, dm.h);
    char b[200];
    snprintf(b, sizeof(b), " ++windowed 0 ++screenwidth %d ++screenheight %d ++bitdepth 32", w, h);
    return b;
}
extern "C" int SDL_main(int argc, char** argv)
#else
static std::string ScreenArgs() { return ""; }
int main(int argc, char** argv)
#endif
{
    if (const char* dir = getenv("NOLF_DIR"))
        if (chdir(dir) != 0)
        {
            fprintf(stderr, "nolf: cannot enter NOLF_DIR %s\n", dir);
            return 1;
        }

    std::string cmd;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (!cmd.empty())
            cmd += ' ';
        if (a.find(' ') != std::string::npos)
            cmd += '"' + a + '"';
        else
            cmd += a;
    }
    if (argc < 2)
        cmd = ReadCmdFile();
    if (cmd.empty())
    {
        fprintf(stderr,
                "nolf: run it in the game directory (or set NOLF_DIR), which needs nolfcmds.txt,\n"
                "      or give the engine's arguments, as nolfcmds.txt has them:\n"
                "      -rez nolf.rez -rez nolf2.rez -rez nolfu003.rez -rez nolfgoty.rez -rez custom ...\n");
        return 1;
    }
    KeepSettings();
    std::string data = DataDir();
    if (!data.empty())
        cmd += " -rez \"" + data + "\"";
    cmd += ScreenArgs();
    if (const char* more = getenv("NOLF_ARGS"))
        cmd += std::string(" ") + more;
    int r = Run(cmd.c_str());
#ifdef __ANDROID__
    fflush(NULL);
    _exit(0);                           // the next start is to be a new one
#endif
    return r;
}

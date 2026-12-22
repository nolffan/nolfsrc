// main.cpp -- the native program's entry: lithtech.exe's WinMain, with the
// command line put back together from the arguments.
//
//   nolf [arguments]         run in the game directory (or NOLF_DIR=<dir>)
//
// With no arguments it runs as the launcher does, "-cmdfile nolfcmds.txt",
// when the game directory has that file: the Windows build's game
// directory (with its .rez archives, nolfcmds.txt, autoexec.cfg and the
// custom/ folder) is the one this runs from.

#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

// (clang gives WinMain Windows' convention in this target, whatever it says)
extern "C" __attribute__((stdcall)) int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* pCmdLine, int nShowCmd);

// the platform layer's (native/plat): a game-directory path in any case
std::string plat_Path(const char* pWin);

int main(int argc, char** argv)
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
    if (argc < 2 && access(plat_Path("nolfcmds.txt").c_str(), R_OK) == 0)
        cmd = "-cmdfile nolfcmds.txt";
    if (cmd.empty())
    {
        fprintf(stderr,
                "nolf: run it in the game directory (or set NOLF_DIR), which needs nolfcmds.txt,\n"
                "      or give the engine's arguments, as nolfcmds.txt has them:\n"
                "      -rez nolf.rez -rez nolf2.rez -rez nolfu003.rez -rez nolfgoty.rez -rez custom ...\n");
        return 1;
    }
    return WinMain(GetModuleHandle(NULL), NULL, (char*)cmd.c_str(), SW_SHOWNORMAL);
}

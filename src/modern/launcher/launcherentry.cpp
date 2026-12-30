#include "entry.h"

// M-P1-40: the "not installed" message (p1_notinstalled.h), and the log
// that it also goes to.
#include "../cshell/p2_log_body.h"
#include "p1_notinstalled_body.h"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    return ModernLauncherMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow, FALSE);
}

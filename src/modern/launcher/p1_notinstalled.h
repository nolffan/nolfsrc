// ----------------------------------------------------------------------- //
//
// MODULE  : p1_notinstalled.h
//
// PURPOSE : M-P1-40, "the game's data is not installed" (issue #102).
//           Modern build only (NOLFSRC_MODERN).
//
// ----------------------------------------------------------------------- //
//
// nolfsrc does not include the game's data: the install scripts copy it
// from the player's own discs. Without it, the launcher asked for a disc
// and the game stopped on an error about a missing attribute file, or
// exited without a word when started bare. Under Steam's game mode the
// launcher's message box is often not seen at all, so the player only saw
// the game end. Now each of them says what is wrong, in a message box and
// in nolfsrc.log:
//
//   * NOLF.exe, NOLFLauncher.exe: no nolf.rez in the game directory and no
//     disc with it (cdcheck.cpp, CheckCd).
//   * lithtech.exe: no -rez archive on its command line, or none of them
//     opens (clientmgr3.cpp, CClientMgr::Init).
//   * CShell.dll: a retail file that only the game's data has does not
//     open (GameClientShell.cpp, OnEngineInitialized). It uses the
//     engine's ShutdownWithMessage.
//
// P1_ReportStartError's body is p1_notinstalled_body.h, compiled into the
// launchers (gameentry.cpp, launcherentry.cpp) and lithtech.exe
// (engine/p2_log.cpp).

#ifndef __P1_NOTINSTALLED_H__
#define __P1_NOTINSTALLED_H__

#define P1_TEXT_NOT_INSTALLED \
	"The game's data is not installed in this folder.\n\n" \
	"nolfsrc does not include the data of No One Lives Forever. " \
	"Copy it from your own discs of the Game of the Year Edition: " \
	"in this folder, run linux-install.sh (Linux, Steam Deck), " \
	"windows-install.bat (Windows) or mac-install.command (macOS) " \
	"with your disc images. docs/INSTALL.md in nolfsrc tells how."

#define P1_TEXT_NO_ARCHIVES \
	"lithtech.exe got no game archives on its command line.\n\n" \
	"Start NOLF.exe, which gives them."

// A retail file that only the game's data has (nolf2.rez), not nolfsrc.rez.
#define P1_INSTALL_CHECK_FILE "Attributes\\ClientSnd.txt"

// Writes pText to nolfsrc.log and shows it in a message box (hWnd: the
// owner window, or NULL).
void P1_ReportStartError(void* hWnd, const char* pTitle, const char* pText);

#endif // __P1_NOTINSTALLED_H__

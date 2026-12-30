// ----------------------------------------------------------------------- //
//
// MODULE  : p2_log.h
//
// PURPOSE : M-P2-07, the modern build's own log file (NOLFSRC_MODERN only)
//
// ----------------------------------------------------------------------- //
//
// ModernLog() appends one line to nolfsrc.log in the game's working
// directory: the one log, which the debug build's NOLFSRC_LOG lines and
// crash backtraces also go to (src/nolfsrc/nolfsrc_logfile.h). The file is
// emptied by the first line written in each run of the game, whichever DLL
// writes it, and every line is flushed at once (the file is opened and
// closed per line), so nothing is lost if the game then crashes. CShell.dll,
// Object.lto, lithtech.exe and NolfServ.exe have it.
//
// Unlike NOLFSRC_LOG, which exists only in the debug build, this is always
// on in the modern build: the release build writes these lines only, the
// debug build these and more. Keep it for things worth knowing after the
// fact (a fix that had to step in, an address a tool needs), not per-frame
// chatter.

#ifndef __P2_LOG_H__
#define __P2_LOG_H__

// printf-style; a trailing newline is added.
void ModernLog(const char* pFormat, ...);

// M-P2-18: one startup timing line (issue #91), "Startup: <seconds since
// Windows started the process> (+<seconds since the line before>) <phase>".
// Call it from code that runs once per start. bLast marks the last phase:
// later calls write nothing, so a phase that runs again later (a sound
// restart from the options) is not logged then.
void ModernLogStartup(const char* pPhase, int bLast);

// The variable in which the modern launcher gives the game the time that
// it started, as 16 hex digits of a FILETIME (UTC).
#define MODERN_LOG_LAUNCHER_VAR "NOLFSRC_LAUNCHER_STARTED"

// The log's file name (for messages that point the player at it).
#define MODERN_LOG_FILE "nolfsrc.log"

#endif // __P2_LOG_H__

/*
 * nolfsrc_logfile.h -- opens nolfsrc.log, the one log of every build that
 * logs.
 *
 * Two writers use it:
 *
 *   - NOLFSRC_LOG and the crash backtraces (nolfsrc_debug.h,
 *     nolfsrc_crash.h): the debug builds only, legacy and modern.
 *   - ModernLog (src/modern/cshell/p2_log.h): the modern build, release
 *     and debug.
 *
 * Thus the modern release build writes only the ModernLog lines, and a
 * debug build writes more. The legacy release build writes nothing: it
 * must compile to the retail bytes, so nothing includes this header there.
 *
 * Each copy of a writer (each DLL and executable has its own) opens the
 * file for each line and closes it again, so a crash loses nothing. The
 * first line of a run empties the file and writes a heading. "The first
 * line of a run" is a process-wide flag, in an environment variable: the
 * copies share the process and nothing else. A child process inherits the
 * flag, so the modern launcher's lines and the game's go into one file.
 * Another process-wide variable, NOLFSRC_LOG, names another file: the
 * dedicated server sets it (M-P6-11), so that its log and the log of a game
 * on the same machine do not empty each other. A user can set it too.
 *
 * Plain C and C++, VC6 and Intel C/C++ 4.0, MFC or not: it declares the
 * Win32 functions it calls rather than including <windows.h>, which MFC
 * files must not see before their own headers.
 */
#ifndef NOLFSRC_LOGFILE_H
#define NOLFSRC_LOGFILE_H

#include <stdio.h>
#include <string.h>
#include <time.h>

#define NOLFSRC_LOG_FILE        "nolfsrc.log"
#define NOLFSRC_LOG_FILE_VAR    "NOLFSRC_LOG"           /* names another file */
#define NOLFSRC_LOG_STARTED_VAR "NOLFSRC_LOG_STARTED"   /* set by the first line */

#ifdef __cplusplus
extern "C" {
#endif
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableA(const char *lpName,
    char *lpBuffer, unsigned long nSize);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
    const char *lpValue);
#ifdef __cplusplus
}
#endif

/* The log, open to add a line (the first line of the run empties it), or
 * NULL. The caller writes its line and closes it. */
static FILE *NolfsrcLogOpen(void)
{
    char path[260];
    char flag[4];
    unsigned long n;
    int first;
    FILE *f;

    n = GetEnvironmentVariableA(NOLFSRC_LOG_FILE_VAR, path, sizeof(path));
    if (n == 0 || n >= sizeof(path))
        strcpy(path, NOLFSRC_LOG_FILE);

    first = (GetEnvironmentVariableA(NOLFSRC_LOG_STARTED_VAR, flag, sizeof(flag)) == 0);
    if (first)
        SetEnvironmentVariableA(NOLFSRC_LOG_STARTED_VAR, "1");

    f = fopen(path, first ? "w" : "a");
    if (f && first) {
        time_t now = time(NULL);
        fprintf(f, "nolfsrc log, %s", ctime(&now));
    }
    return f;
}

#endif /* NOLFSRC_LOGFILE_H */

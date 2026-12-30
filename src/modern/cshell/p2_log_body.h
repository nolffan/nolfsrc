// ----------------------------------------------------------------------- //
//
// MODULE  : p2_log_body.h
//
// PURPOSE : M-P2-07, the body of ModernLog() (see p2_log.h)
//
// ----------------------------------------------------------------------- //
//
// Compiled once into each game DLL, by cshell/p2_log.cpp and
// object/p2_log.cpp, and into the dedicated server, NolfServ.exe
// (nolfserv/p6_server.cpp), and lithtech.exe (engine/p2_log.cpp): the
// copies share nothing but the file and the process, so "first line of this run" is a process-wide flag kept in an
// environment variable all of them see. Another process-wide variable can
// name another file: the dedicated server sets it (M-P6-11), so that its
// log and that of a game on the same machine do not empty each other.

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
// Beside this file: the engine's include paths do not reach src/modern.
#include "p2_log.h"

#define MODERN_LOG_STARTED_VAR "NOLFSRC_MODERN_LOG_STARTED"
#define MODERN_LOG_FILE_VAR    "NOLFSRC_MODERN_LOG_FILE"

void ModernLog(const char* pFormat, ...)
{
	char    szLine[1024];
	char    szFlag[4];
	char    szFile[MAX_PATH];
	va_list ap;
	FILE*   pFile;
	int     nLen;
	BOOL    bFirst;

	if (!pFormat) return;

	va_start(ap, pFormat);
	nLen = _vsnprintf(szLine, sizeof(szLine) - 1, pFormat, ap);
	va_end(ap);

	if (nLen < 0 || nLen >= (int)sizeof(szLine) - 1)
		nLen = sizeof(szLine) - 1;
	szLine[nLen] = '\0';

	// Two threads writing at the same instant could interleave their lines;
	// for a log of rare events that is good enough.
	bFirst = (GetEnvironmentVariable(MODERN_LOG_STARTED_VAR, szFlag, sizeof(szFlag)) == 0);
	if (bFirst)
	{
		SetEnvironmentVariable(MODERN_LOG_STARTED_VAR, "1");
	}

	if (!GetEnvironmentVariable(MODERN_LOG_FILE_VAR, szFile, sizeof(szFile)) ||
	    strlen(szFile) >= sizeof(szFile))
	{
		strcpy(szFile, MODERN_LOG_FILE);
	}

	pFile = fopen(szFile, bFirst ? "w" : "a");
	if (!pFile) return;

	if (bFirst)
	{
		time_t now = time(NULL);
		fprintf(pFile, "NOLF modern build log, %s", ctime(&now));
	}

	fprintf(pFile, "%s\n", szLine);
	fclose(pFile);
}


// M-P2-18: the startup timings (issue #91). The process-wide clock is the
// time that Windows started the process, so all copies give the same
// times without shared data; the time of the line before and the "done"
// flag are process-wide variables, as above. The modern launcher gives
// the time it started in another variable, which the game inherits.

#define MODERN_LOG_STARTUP_LAST_VAR "NOLFSRC_STARTUP_LAST"
#define MODERN_LOG_STARTUP_DONE_VAR "NOLFSRC_STARTUP_DONE"

static unsigned __int64 ModernLog_FileTime(const FILETIME* pTime)
{
	return ((unsigned __int64)pTime->dwHighDateTime << 32) | pTime->dwLowDateTime;
}

void ModernLogStartup(const char* pPhase, int bLast)
{
	char             szVar[32];
	FILETIME         ftCreate, ftExit, ftKernel, ftUser, ftNow;
	unsigned __int64 nCreate;
	unsigned long    nNow, nLast;

	if (!pPhase) return;
	if (GetEnvironmentVariable(MODERN_LOG_STARTUP_DONE_VAR, szVar, sizeof(szVar)) != 0) return;
	if (!GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser)) return;

	GetSystemTimeAsFileTime(&ftNow);
	nCreate = ModernLog_FileTime(&ftCreate);
	nNow    = (unsigned long)((ModernLog_FileTime(&ftNow) - nCreate) / 10000);   // ms

	if (GetEnvironmentVariable(MODERN_LOG_STARTUP_LAST_VAR, szVar, sizeof(szVar)) == 0)
	{
		// The first line of this run.
		unsigned long nHigh, nLow;
		char          szHalf[9];

		ModernLog("Startup: the times are from when Windows started the process (seconds)");
		if (GetEnvironmentVariable(MODERN_LOG_LAUNCHER_VAR, szVar, sizeof(szVar)) == 16)
		{
			memcpy(szHalf, szVar, 8);
			szHalf[8] = '\0';
			nHigh = strtoul(szHalf, NULL, 16);
			nLow  = strtoul(szVar + 8, NULL, 16);
			unsigned __int64 nLauncher = ((unsigned __int64)nHigh << 32) | nLow;
			if (nLauncher <= nCreate)
			{
				unsigned long nMs = (unsigned long)((nCreate - nLauncher) / 10000);
				ModernLog("Startup: the launcher ran for %lu.%03lu s before it started the game",
				          nMs / 1000, nMs % 1000);
			}
		}
		nLast = 0;
	}
	else
	{
		nLast = strtoul(szVar, NULL, 10);
		if (nLast > nNow) nLast = nNow;
	}

	ModernLog("Startup: %3lu.%03lu (+%lu.%03lu) %s",
	          nNow / 1000, nNow % 1000, (nNow - nLast) / 1000, (nNow - nLast) % 1000, pPhase);

	sprintf(szVar, "%lu", nNow);
	SetEnvironmentVariable(MODERN_LOG_STARTUP_LAST_VAR, szVar);
	if (bLast)
		SetEnvironmentVariable(MODERN_LOG_STARTUP_DONE_VAR, "1");
}

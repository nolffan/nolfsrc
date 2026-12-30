// M-P1-40: the body of P1_ReportStartError (see p1_notinstalled.h). It
// needs ModernLog (cshell/p2_log_body.h) in the same program.

#include <windows.h>
#include "p1_notinstalled.h"
#include "../cshell/p2_log.h"

void P1_ReportStartError(void* hWnd, const char* pTitle, const char* pText)
{
	char        szLine[1024];
	const char* p;
	char*       q;

	// One line in the log: the paragraphs joined.
	for (p = pText, q = szLine; *p && q < szLine + sizeof(szLine) - 1; p++)
	{
		if (*p != '\n')
			*q++ = *p;
		else if (q > szLine && q[-1] != ' ')
			*q++ = ' ';
	}
	*q = '\0';
	ModernLog("Start error: %s", szLine);

	MessageBoxA((HWND)hWnd, pText, pTitle ? pTitle : "No One Lives Forever",
	            MB_OK | MB_ICONEXCLAMATION | MB_SETFOREGROUND);
}

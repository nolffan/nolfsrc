// printviews.cpp -- the 64-bit builds: dsi_ServerError under the names that
// give its arguments one by one. The engine's link has them as aliases of
// it, which is right where '...' takes its arguments as any function does:
// on x86, not here (tools/ir32.py).

typedef unsigned long uint32;

void dsi_ServerError(char* pFormat, ...);

void dsi_PrintAddr(char* p, uint32 a, uint32 b, uint32 c, uint32 d) { dsi_ServerError(p, a, b, c, d); }
void dsi_PrintClassRow(char* p, char* a, uint32 b, uint32 c, uint32 d, uint32 e, uint32 f)
{
	dsi_ServerError(p, a, b, c, d, e, f);
}
void dsi_PrintCount(char* p, int a, char* b) { dsi_ServerError(p, a, b); }
void dsi_PrintFrameTotals(char* p, int a, int b, int c) { dsi_ServerError(p, a, b, c); }
void dsi_PrintRemoveClient(char* p, int a, int b) { dsi_ServerError(p, a, b); }
void dsi_PrintString(char* p) { dsi_ServerError(p); }
void dsi_PrintFileName(char* p, char* a) { dsi_ServerError(p, a); }
void dsi_PrintStr(char* p, char* a) { dsi_ServerError(p, a); }
void dsi_PrintStat(char* p, int a) { dsi_ServerError(p, a); }

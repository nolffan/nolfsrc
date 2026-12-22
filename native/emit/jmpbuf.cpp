#include <setjmp.h>
// jmpbuf.cpp -- the engine's out-of-memory landing (cluglob.h): Windows'
// jmp_buf is 64 bytes, inside g_CluClientGlob; this system's is larger, so
// it lives outside and the structure keeps its offsets.
jmp_buf g_NativeMemoryJmp;

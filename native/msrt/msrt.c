/* msrt.c -- operator new and delete under Visual C++'s names (as
   tools/mklink.py spells them), and the C halves of msrt_x86.S. */
#include <stdlib.h>

extern void* nolf_new(size_t n);        /* the platform layer's: _set_new_handler's handler */

#define HIDDEN __attribute__((visibility("hidden")))
/* weak: the engine has its own (dalloc.cpp) */
__attribute__((weak)) void* nolf_ms_new(size_t n) __asm__("$$2.YAPAXI.Z");
__attribute__((weak)) void* nolf_ms_new(size_t n) { return nolf_new(n); }
__attribute__((weak)) void nolf_ms_delete(void* p) __asm__("$$3.YAXPAX.Z");
__attribute__((weak)) void nolf_ms_delete(void* p) { free(p); }
/* arrays: Visual C++ 6 has no operators of their own for them, and the
   code deletes one with the other */
HIDDEN void* nolf_ms_newa(size_t n) __asm__("$$_U.YAPAXI.Z");
HIDDEN void* nolf_ms_newa(size_t n) { return nolf_ms_new(n); }
HIDDEN void nolf_ms_deletea(void* p) __asm__("$$_V.YAXPAX.Z");
HIDDEN void nolf_ms_deletea(void* p) { nolf_ms_delete(p); }

HIDDEN long long nolf_ldiv(long long a, long long b) { return a / b; }
HIDDEN long long nolf_lrem(long long a, long long b) { return a % b; }
HIDDEN unsigned long long nolf_uldiv(unsigned long long a, unsigned long long b) { return a / b; }
HIDDEN unsigned long long nolf_ulrem(unsigned long long a, unsigned long long b) { return a % b; }

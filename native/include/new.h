/* new.h -- placement new, and Microsoft's new handler (nolfcrt.h). Without
   <new>: the system's C++ library is of another ABI than the game's code. */
#ifndef NOLF_NEW_H
#define NOLF_NEW_H
#include <stddef.h>
#if defined(__cplusplus) && !defined(_NEW)
inline void* operator new(size_t, void* p) { return p; }
inline void  operator delete(void*, void*) {}
#endif
#endif

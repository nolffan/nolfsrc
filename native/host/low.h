// low.h -- memory the game can point to. In the 64-bit builds the game keeps
// 32-bit pointers (native/tools/ir32.py), so its code, its heap, its stacks
// and what the platform layer gives it have to be below 4 GB.
#ifndef NOLF_LOW_H
#define NOLF_LOW_H

#include <stddef.h>
#include <stdint.h>
#include <type_traits>

// Pages below 4 GB (below 2 GB while there are any), or NULL.
void* low_Map(size_t nBytes, bool bExec = false, bool bUnder2GB = false);
// The game's heap: malloc and the rest, below 4 GB.
extern "C" {
void*  low_malloc(size_t n);
void*  low_calloc(size_t n, size_t nSize);
void*  low_realloc(void* p, size_t n);
void   low_free(void* p);
size_t low_size(void* p);
char*  low_strdup(const char* p);
}
// How much of it is in use, and the most that was
void low_Usage(size_t* pUsed, size_t* pPeak);

// Objects of the platform layer the game has a pointer to, but never looks
// into, need not be below 4 GB: it is given a number that stands for them.
uint32_t low_Token(const void* p);
void*    low_FromToken(uint32_t n);
extern uint32_t g_nTokenBase, g_nTokenEnd;
// The same text below 4 GB, kept for good
uint32_t low_String(const char* p);

static inline uint32_t low_To(const void* p)
{
    uintptr_t v = (uintptr_t)p;
    if (v <= 0xffffffffu || v >= 0xffffffffffff0000ull)      // low, or a small negative number
        return (uint32_t)v;
    return low_Token(p);
}
static inline void* low_From(uint32_t n)
{
    if (n - g_nTokenBase < g_nTokenEnd - g_nTokenBase)
        return low_FromToken(n);
    if (n >= 0xffff0000u)
        return (void*)(intptr_t)(int32_t)n;
    return (void*)(uintptr_t)n;
}

// A pointer in a structure the game shares: 32 bits.
template<class T> struct Ptr32 {
    uint32_t v;
    Ptr32() = default;
    Ptr32(T* p) : v(low_To((const void*)p)) {}
    operator T*() const { return (T*)low_From(v); }
    T* operator->() const { return (T*)low_From(v); }
};
template<> struct Ptr32<const char> {
    uint32_t v;
    Ptr32() = default;
    Ptr32(const char* p) : v((uintptr_t)p <= 0xffffffffu ? (uint32_t)(uintptr_t)p : low_String(p)) {}
    operator const char*() const { return (const char*)(uintptr_t)v; }
};

// Calling a function the game gave: what it is passed, as it takes it.
template<class T> static inline uint64_t low_Pass(T v)
{
    if constexpr (std::is_pointer_v<T>)
        return low_To((const void*)v);
    else
        return (uint32_t)v;
}
template<class R, class... A, class... B> static inline R low_Call(R (*pFn)(A...), B... args)
{
    if ((uintptr_t)pFn > 0xffffffffu)       // one of this side's own
        return pFn(args...);
    return ((R (*)(decltype(low_Pass((A)args))...))pFn)(low_Pass((A)args)...);
}

#endif

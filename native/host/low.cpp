// low.cpp -- memory below 4 GB (low.h).
//
// The heap is a two-level segregated fit allocator (TLSF): the engine makes
// and frees many small blocks, from more than one thread.

#include "low.h"

#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/mman.h>
#include <unordered_map>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

// ---- pages ------------------------------------------------------------------------------------

void* low_Map(size_t nBytes, bool bExec, bool bUnder2GB)
{
    static std::mutex s_Lock;
    static uintptr_t s_nNext = 0x10000000;
    std::lock_guard<std::mutex> lock(s_Lock);
    nBytes = (nBytes + 0xffff) & ~(size_t)0xffff;
    // upwards from the last place, then again from the start: under 2 GB,
    // then under 4 (Android's runtime keeps its own heap down here as well)
    static const uintptr_t s_Limits[] = { 0x80000000u, 0xfff00000u };
    for (uintptr_t nLimit : s_Limits)
    {
        if (bUnder2GB && nLimit > 0x80000000u)
            break;
        for (int nPass = 0; nPass < 2; nPass++)
            for (uintptr_t at = nPass ? 0x10000000 : s_nNext; at + nBytes <= nLimit; at += 0x400000)
            {
                void* p = mmap((void*)at, nBytes, PROT_READ | PROT_WRITE | (bExec ? PROT_EXEC : 0),
                               MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
                if (p == MAP_FAILED)
                    continue;
                if ((uintptr_t)p + nBytes > 0xfff00000u)     // (an old kernel took it as a hint)
                {
                    munmap(p, nBytes);
                    continue;
                }
                s_nNext = ((uintptr_t)p + nBytes + 0x3fffff) & ~(uintptr_t)0x3fffff;
                return p;
            }
    }
    return NULL;
}

// ---- the heap ---------------------------------------------------------------------------------
//
// A block: the size of the one before it (when that is free), and its own
// with two flags, then what the caller gets. Blocks are a multiple of 16
// long and start 8 before one, so the data is on a multiple of 16.

namespace {

struct Block {
    uint32_t nPrev;             // the block before: its size, when free
    uint32_t nSize;             // this one's, header and all; FREE, PREV_FREE
    uint32_t pNext, pBack;      // free blocks: the list
};
enum { FREE = 1, PREV_FREE = 2, HEAD = 8, SMALLEST = 32 };
enum { SL_BITS = 4, SL = 1 << SL_BITS, SMALL = 256, FL_SHIFT = 8, FL = 24 };

std::mutex s_Heap;
uint32_t   s_nFL, s_nSL[FL];
uint32_t   s_Lists[FL][SL];
size_t     s_nUsed, s_nPeak;

Block*   B(uint32_t n) { return (Block*)(uintptr_t)n; }
uint32_t U(const void* p) { return (uint32_t)(uintptr_t)p; }
uint32_t Size(const Block* b) { return b->nSize & ~15u; }
void*    Data(Block* b) { return (char*)b + HEAD; }
Block*   FromData(void* p) { return (Block*)((char*)p - HEAD); }
Block*   Next(Block* b) { return (Block*)((char*)b + Size(b)); }

void Index(uint32_t n, int* pf, int* ps)
{
    if (n < SMALL)
    {
        *pf = 0;
        *ps = n / (SMALL / SL);
        return;
    }
    int hi = 31 - __builtin_clz(n);
    *ps = (n >> (hi - SL_BITS)) ^ SL;
    *pf = hi - FL_SHIFT + 1;
}

void Insert(Block* b)
{
    int f, s;
    Index(Size(b), &f, &s);
    uint32_t nHead = s_Lists[f][s];
    b->pNext = nHead;
    b->pBack = 0;
    if (nHead)
        B(nHead)->pBack = U(b);
    s_Lists[f][s] = U(b);
    s_nFL |= 1u << f;
    s_nSL[f] |= 1u << s;
}

void Remove(Block* b)
{
    int f, s;
    Index(Size(b), &f, &s);
    if (b->pNext)
        B(b->pNext)->pBack = b->pBack;
    if (b->pBack)
        B(b->pBack)->pNext = b->pNext;
    else
    {
        s_Lists[f][s] = b->pNext;
        if (!b->pNext && !(s_nSL[f] &= ~(1u << s)))
            s_nFL &= ~(1u << f);
    }
}

Block* Find(uint32_t n)
{
    // rounded up, so that any block of the list found is big enough
    if (n >= SMALL)
        n += (1u << (31 - __builtin_clz(n) - SL_BITS)) - 1;
    int f, s;
    Index(n, &f, &s);
    if (f >= FL)
        return NULL;
    uint32_t m = s_nSL[f] & (~0u << s);
    if (!m)
    {
        uint32_t fm = s_nFL & (~0u << (f + 1));
        if (!fm)
            return NULL;
        f = __builtin_ctz(fm);
        m = s_nSL[f];
    }
    return B(s_Lists[f][__builtin_ctz(m)]);
}

// b becomes free: joined with free neighbours, and in a list
void Release(Block* b)
{
    if (b->nSize & PREV_FREE)
    {
        Block* p = (Block*)((char*)b - b->nPrev);
        Remove(p);
        p->nSize += Size(b);
        b = p;
    }
    Block* n = Next(b);
    if (n->nSize & FREE)
    {
        Remove(n);
        b->nSize += Size(n);
        n = Next(b);
    }
    b->nSize |= FREE;
    n->nPrev = Size(b);
    n->nSize |= PREV_FREE;
    Insert(b);
}

// b, in use, keeps nWant; the rest is released
void Trim(Block* b, uint32_t nWant)
{
    uint32_t nRest = Size(b) - nWant;
    if (nRest < SMALLEST)
        return;
    b->nSize = nWant | (b->nSize & 15);
    Block* r = Next(b);
    r->nSize = nRest;
    Release(r);
}

bool Grow(uint32_t nWant)
{
    static const size_t s_Sizes[] = { 512u << 20, 256u << 20, 128u << 20, 64u << 20, 16u << 20 };
    // smaller pieces under 2 GB before big ones above
    for (int nPass = 0; nPass < 2; nPass++)
    for (size_t n : s_Sizes)
    {
        if (n < (size_t)nWant + nWant / 16 + 65536)
            continue;
        char* p = (char*)low_Map(n, false, nPass == 0);
        if (!p)
            continue;
        Block* b = (Block*)(p + 8);
        b->nSize = (uint32_t)(n - 32);
        Next(b)->nSize = 0;                 // the end: in use, for good
        Release(b);
        return true;
    }
    return false;
}

uint32_t Round(size_t n)
{
    if (n > 0x7fff0000u)
        return 0;
    uint32_t t = (uint32_t)((n + HEAD + 15) & ~(size_t)15);
    return t < SMALLEST ? (uint32_t)SMALLEST : t;
}

void* Alloc(uint32_t n)
{
    Block* b = Find(n);
    if (!b)
        b = Grow(n) ? Find(n) : NULL;
    if (!b)
        return NULL;
    Remove(b);
    b->nSize &= ~(uint32_t)FREE;
    Next(b)->nSize &= ~(uint32_t)PREV_FREE;
    Trim(b, n);
    s_nUsed += Size(b);
    if (s_nUsed > s_nPeak)
        s_nPeak = s_nUsed;
    return Data(b);
}

} // namespace

extern "C" void* low_malloc(size_t nBytes)
{
    uint32_t n = Round(nBytes);
    std::lock_guard<std::mutex> lock(s_Heap);
    return n ? Alloc(n) : NULL;
}

extern "C" void low_free(void* p)
{
    if (!p)
        return;
    std::lock_guard<std::mutex> lock(s_Heap);
    Block* b = FromData(p);
    if (b->nSize & FREE)
        return;                             // freed twice: let it pass
    s_nUsed -= Size(b);
    Release(b);
}

extern "C" size_t low_size(void* p) { return p ? Size(FromData(p)) - HEAD : 0; }

extern "C" void* low_calloc(size_t n, size_t nSize)
{
    if (nSize && n > 0x7fff0000u / nSize)
        return NULL;
    void* p = low_malloc(n * nSize);
    if (p)
        memset(p, 0, n * nSize);
    return p;
}

extern "C" void* low_realloc(void* p, size_t nBytes)
{
    if (!p)
        return low_malloc(nBytes);
    if (!nBytes)
    {
        low_free(p);
        return NULL;
    }
    uint32_t n = Round(nBytes);
    if (n && n <= Size(FromData(p)) && n >= Size(FromData(p)) / 2)
        return p;
    void* q = low_malloc(nBytes);
    if (q)
    {
        size_t nOld = low_size(p);
        memcpy(q, p, nOld < nBytes ? nOld : nBytes);
        low_free(p);
    }
    return q;
}

extern "C" char* low_strdup(const char* p)
{
    size_t n = strlen(p) + 1;
    char* q = (char*)low_malloc(n);
    return q ? (char*)memcpy(q, p, n) : NULL;
}

void low_Usage(size_t* pUsed, size_t* pPeak)
{
    std::lock_guard<std::mutex> lock(s_Heap);
    *pUsed = s_nUsed;
    *pPeak = s_nPeak;
}

// ---- tokens and strings -------------------------------------------------------------------------

uint32_t g_nTokenBase, g_nTokenEnd;
static std::mutex s_TokenLock;
static std::unordered_map<const void*, uint32_t>& Tokens()
{
    static std::unordered_map<const void*, uint32_t> s;
    return s;
}
static uint32_t s_nTokenNext;

// (addresses in a page range that is taken but never touched by the game;
// what each stands for is written there)
uint32_t low_Token(const void* p)
{
    std::lock_guard<std::mutex> lock(s_TokenLock);
    std::unordered_map<const void*, uint32_t>::iterator it = Tokens().find(p);
    if (it != Tokens().end())
        return it->second;
    if (!g_nTokenBase)
    {
        const size_t nBytes = 16 << 20;
        s_nTokenNext = U(low_Map(nBytes));
        g_nTokenEnd = s_nTokenNext + (uint32_t)nBytes;
        g_nTokenBase = s_nTokenNext;
    }
    if (s_nTokenNext >= g_nTokenEnd)
    {
        fprintf(stderr, "nolf: out of handles\n");
        abort();
    }
    uint32_t n = s_nTokenNext;
    s_nTokenNext += 16;
    *(const void**)(uintptr_t)n = p;
    Tokens()[p] = n;
    return n;
}

void* low_FromToken(uint32_t n) { return *(void**)(uintptr_t)(n & ~15u); }

uint32_t low_String(const char* p)
{
    static std::unordered_map<std::string, uint32_t> s_Strings;
    std::lock_guard<std::mutex> lock(s_TokenLock);
    uint32_t& n = s_Strings[p];
    if (!n)
        n = U(low_strdup(p));
    return n;
}

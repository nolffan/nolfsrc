/* nolfplat_wchar16.c -- Windows' 16-bit wide-string functions under the
   plain C names the engine declares for itself (extern "C" wcscpy and
   the rest, renamed by nolfwchar16.h). nolfplat_crt.cpp has the C++ ones,
   for code that takes the declarations from nolfwchar16.h. */

#include <stddef.h>

typedef unsigned short wc16;

int nolf_wcscmp16(const wc16* a, const wc16* b)
{
    while (*a && *a == *b) { a++; b++; }
    return (int)*a - (int)*b;
}

wc16* nolf_wcscpy16(wc16* d, const wc16* s)
{
    wc16* r = d;
    while ((*d++ = *s++)) {}
    return r;
}

wc16* nolf_wcscat16(wc16* d, const wc16* s)
{
    wc16* r = d;
    while (*d) d++;
    while ((*d++ = *s++)) {}
    return r;
}

unsigned int nolf_wcslen16(const wc16* s)
{
    const wc16* p = s;
    while (*p) p++;
    return (unsigned int)(p - s);
}

wc16* nolf_wcsncpy16(wc16* d, const wc16* s, size_t n)
{
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}

/* Latin-1 out, '?' for anything beyond: the game's text is single-byte */
size_t nolf_wcstombs16(char* d, const wc16* s, size_t n)
{
    size_t i = 0;
    if (!d) { while (s[i]) i++; return i; }
    for (; i < n && s[i]; i++) d[i] = s[i] < 256 ? (char)s[i] : '?';
    if (i < n) d[i] = 0;
    return i;
}

size_t nolf_mbstowcs16(wc16* d, const char* s, size_t n)
{
    size_t i = 0;
    if (!d) { while (s[i]) i++; return i; }
    for (; i < n && s[i]; i++) d[i] = (unsigned char)s[i];
    if (i < n) d[i] = 0;
    return i;
}

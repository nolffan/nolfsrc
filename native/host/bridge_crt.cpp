// bridge_crt.cpp -- the C library for the game's code in the 64-bit builds
// (bridge.h): its functions as the game calls them, with a 32-bit `long`,
// time_t and size_t, and arguments to '...' laid out as on the x86 stack.

#include "bridge.h"
#include "../include/nolfwchar16.h"
#undef wcscmp
#undef wcscpy
#undef wcscat
#undef wcslen
#undef wcsncpy
#undef wcstombs
#undef mbstowcs

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

// ---- printf --------------------------------------------------------------------------------------

static int FormatV(std::string& out, const char* f, const uint32_t* a)
{
    char spec[64], buf[512];
    while (*f)
    {
        const char* p = strchr(f, '%');
        if (!p)
        {
            out += f;
            break;
        }
        out.append(f, p - f);
        f = p + 1;
        if (*f == '%')
        {
            out += '%';
            f++;
            continue;
        }
        size_t n = 0;
        spec[n++] = '%';
        while (*f && strchr("-+ #0123456789.*'", *f) && n < 40)
        {
            if (*f == '*')
                n += snprintf(spec + n, 12, "%d", (int)*a++);
            else
                spec[n++] = *f;
            f++;
        }
        bool b64 = false;
        int nShort = 0;
        for (;; f++)
        {
            if (f[0] == 'l' && f[1] == 'l')
                b64 = true, f++;
            else if (f[0] == 'I' && f[1] == '6' && f[2] == '4')
                b64 = true, f += 2;
            else if (*f == 'h')
                nShort++;
            else if (*f != 'l' && *f != 'z' && *f != 't' && *f != 'L')
                break;
        }
        char c = *f;
        if (!c)
            break;
        f++;
        int nLen = 0;
        std::vector<char> big;
        char* o = buf;
        auto Out = [&](auto v) {
            nLen = snprintf(buf, sizeof(buf), spec, v);
            if (nLen >= (int)sizeof(buf))
            {
                big.resize(nLen + 1);
                snprintf(o = big.data(), big.size(), spec, v);
            }
        };
        switch (c)
        {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o':
            if (b64)
            {
                uint64_t v;
                memcpy(&v, a, 8);
                a += 2;
                memcpy(spec + n, "ll", 2);
                spec[n + 2] = c, spec[n + 3] = 0;
                Out(v);
                break;
            }
            for (int i = 0; i < nShort && i < 2; i++)
                spec[n++] = 'h';
            spec[n] = c, spec[n + 1] = 0;
            Out(*a++);
            break;
        case 'c':
            spec[n] = c, spec[n + 1] = 0;
            Out((int)*a++);
            break;
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
        {
            double v;
            memcpy(&v, a, 8);
            a += 2;
            spec[n] = c, spec[n + 1] = 0;
            Out(v);
            break;
        }
        case 's':
        {
            const char* v = (const char*)(uintptr_t)*a++;
            spec[n] = c, spec[n + 1] = 0;
            Out(v ? v : "(null)");
            break;
        }
        case 'p':
            nLen = snprintf(buf, sizeof(buf), "0x%x", *a++);
            break;
        case 'n':
            *(uint32_t*)(uintptr_t)*a++ = (uint32_t)out.size();
            continue;
        default:                            // not one: as it is written
            spec[n] = c, spec[n + 1] = 0;
            out += spec;
            continue;
        }
        if (nLen > 0)
            out.append(o, nLen);
    }
    return (int)out.size();
}

int low_Format(char* pOut, size_t nOut, const char* pFormat, const uint32_t* pArgs)
{
    std::string s;
    int n = FormatV(s, pFormat, pArgs);
    if (nOut)
    {
        size_t k = std::min(nOut - 1, s.size());
        memcpy(pOut, s.data(), k);
        pOut[k] = 0;
    }
    return n;
}

typedef uint32_t P;                         // a pointer, as it comes
template<class T> static T* At(P n) { return (T*)(uintptr_t)n; }
static uint64_t N(int64_t n) { return (uint32_t)n; }

static uint64_t g_vsprintf(P pOut, P pFormat, P pArgs)
{
    std::string s;
    FormatV(s, At<char>(pFormat), At<uint32_t>(pArgs));
    memcpy(At<char>(pOut), s.c_str(), s.size() + 1);
    return N(s.size());
}
// Microsoft's: when it does not fit, what fits, no terminator, and -1
static uint64_t g_vsnprintf(P pOut, uint32_t nSize, P pFormat, P pArgs)
{
    if (!pOut || !nSize)
        return N(-1);
    std::string s;
    FormatV(s, At<char>(pFormat), At<uint32_t>(pArgs));
    if (s.size() > nSize)
    {
        memcpy(At<char>(pOut), s.data(), nSize);
        return N(-1);
    }
    memcpy(At<char>(pOut), s.c_str(), std::min<size_t>(s.size() + 1, nSize));
    return N(s.size());
}
// and the C library's
static uint64_t g_c99vsnprintf(P pOut, uint32_t nSize, P pFormat, P pArgs)
{
    return N(low_Format(At<char>(pOut), nSize, At<char>(pFormat), At<uint32_t>(pArgs)));
}
static uint64_t g_vfprintf(P f, P pFormat, P pArgs)
{
    std::string s;
    FormatV(s, At<char>(pFormat), At<uint32_t>(pArgs));
    return N(fwrite(s.data(), 1, s.size(), (FILE*)low_From(f)));
}
static uint64_t g_printf(P pFormat, P pArgs) { return g_vfprintf(low_To(stdout), pFormat, pArgs); }

// ---- scanf ----------------------------------------------------------------------------------------

// The same format with `long` as `int`, which is what it is over there.
static std::string ScanFormat(const char* f)
{
    std::string s;
    while (*f)
    {
        if (*f != '%')
        {
            s += *f++;
            continue;
        }
        s += *f++;
        if (*f == '%')
        {
            s += *f++;
            continue;
        }
        while (*f == '*' || (*f >= '0' && *f <= '9'))
            s += *f++;
        const char* m = f;
        while (*f && strchr("hlL", *f))
            f++;
        std::string mod(m, f - m);
        if (*f && strchr("diouxXn", *f) && mod == "l")
            mod.clear();
        s += mod;
        if (*f == '[')
        {
            s += *f++;
            if (*f == '^')
                s += *f++;
            if (*f == ']')
                s += *f++;
            while (*f && *f != ']')
                s += *f++;
        }
        if (*f)
            s += *f++;
    }
    return s;
}
#define SCAN_ARGS(a) At<void>(a[0]), At<void>(a[1]), At<void>(a[2]), At<void>(a[3]), At<void>(a[4]), At<void>(a[5]), \
                     At<void>(a[6]), At<void>(a[7]), At<void>(a[8]), At<void>(a[9]), At<void>(a[10]), At<void>(a[11]), \
                     At<void>(a[12]), At<void>(a[13]), At<void>(a[14]), At<void>(a[15])
struct ScanArgs {
    uint32_t a[16];
    ScanArgs(const char* f, P pArgs)
    {
        int n = 0;
        for (; *f; f++)
            if (*f == '%')
            {
                f++;
                n += *f != '%' && *f != '*';
                if (!*f)
                    break;
            }
        for (int i = 0; i < 16; i++)
            a[i] = i < n ? At<uint32_t>(pArgs)[i] : 0;
    }
};
#pragma GCC diagnostic ignored "-Wformat-security"
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
static uint64_t g_sscanf(P pIn, P pFormat, P pArgs)
{
    ScanArgs s(At<char>(pFormat), pArgs);
    return N(sscanf(At<char>(pIn), ScanFormat(At<char>(pFormat)).c_str(), SCAN_ARGS(s.a)));
}
static uint64_t g_fscanf(P f, P pFormat, P pArgs)
{
    ScanArgs s(At<char>(pFormat), pArgs);
    return N(fscanf((FILE*)low_From(f), ScanFormat(At<char>(pFormat)).c_str(), SCAN_ARGS(s.a)));
}

// ---- memory and strings ---------------------------------------------------------------------------

extern "C" int nolf_NewFailed(size_t n);    // nolfplat_crt.cpp: the game's handler; whether to try again
static uint64_t g_new(uint32_t n)
{
    for (;;)
    {
        if (void* p = low_malloc(n ? n : 1))
            return (uintptr_t)p;
        if (!nolf_NewFailed(n))
            return 0;
    }
}
static uint64_t g_memchr(P p, uint32_t c, uint32_t n) { return (uintptr_t)memchr(At<void>(p), (int)c, n); }
static uint64_t g_strchr(P p, uint32_t c) { return (uintptr_t)strchr(At<char>(p), (int)c); }
static uint64_t g_strrchr(P p, uint32_t c) { return (uintptr_t)strrchr(At<char>(p), (int)c); }
static uint64_t g_strstr(P p, P q) { return (uintptr_t)strstr(At<char>(p), At<char>(q)); }
static uint64_t g_strpbrk(P p, P q) { return (uintptr_t)strpbrk(At<char>(p), At<char>(q)); }

static uint64_t g_strtol(P p, P ppEnd, uint32_t nBase)
{
    char* e;
    long n = strtol(At<char>(p), &e, (int)nBase);
    if (ppEnd)
        *At<uint32_t>(ppEnd) = (uint32_t)(uintptr_t)e;
    return N(n > 0x7fffffffL ? 0x7fffffffL : n < -0x80000000L ? -0x80000000L : n);
}
static uint64_t g_strtoul(P p, P ppEnd, uint32_t nBase)
{
    char* e;
    unsigned long n = strtoul(At<char>(p), &e, (int)nBase);
    if (ppEnd)
        *At<uint32_t>(ppEnd) = (uint32_t)(uintptr_t)e;
    // (a minus sign gives the number's complement, in 32 bits as in 64)
    return n > 0xffffffffUL && n < 0xffffffff00000001UL ? 0xffffffffu : (uint32_t)n;
}

// The comparison is the game's, so what it is given has to stay where the
// game can see it: a merge sort, which keeps equals in order, as the 32-bit
// C library's does.
static uint64_t g_qsort(P pBase, uint32_t n, uint32_t nSize, P pCompare)
{
    if (n < 2 || !nSize)
        return 0;
    int (*fn)(void*, void*) = (int (*)(void*, void*))(uintptr_t)pCompare;
    char* a = At<char>(pBase);
    char* t = (char*)low_malloc((size_t)n * nSize);
    if (!t)
        return 0;
    char *pFrom = a, *pTo = t;
    for (uint32_t w = 1; w < n; w = w > n / 2 ? n : w * 2)
    {
        for (uint32_t i = 0; i < n; i += 2 * w)
        {
            uint32_t l = i, m = std::min(n, i + w), r = m, e = std::min<uint64_t>(n, (uint64_t)i + 2 * w);
            char* o = pTo + (size_t)i * nSize;
            for (; l < m || r < e; o += nSize)
            {
                bool bLeft = l < m && (r >= e || fn(pFrom + (size_t)l * nSize, pFrom + (size_t)r * nSize) <= 0);
                memcpy(o, pFrom + (size_t)(bLeft ? l++ : r++) * nSize, nSize);
            }
            if (e == n)
                break;
        }
        std::swap(pFrom, pTo);
    }
    if (pFrom != a)
        memcpy(a, t, (size_t)n * nSize);
    low_free(t);
    return 0;
}

// ---- errno, character classes ----------------------------------------------------------------------

static uint64_t g_errno()
{
    static thread_local int* s_p;
    if (!s_p)
        s_p = (int*)low_malloc(sizeof(int));
    *s_p = errno;
    return (uintptr_t)s_p;
}
template<class T> static uint32_t LowTable(const T* p)
{
    // 384 entries, from -128 on, and a pointer to entry 0
    T* t = (T*)low_malloc(384 * sizeof(T));
    memcpy(t, p - 128, 384 * sizeof(T));
    uint32_t* pp = (uint32_t*)low_malloc(4);
    *pp = (uint32_t)(uintptr_t)(t + 128);
    return (uint32_t)(uintptr_t)pp;
}
#ifdef __GLIBC__
static uint64_t g_ctype_b() { static uint32_t s = LowTable(*__ctype_b_loc()); return s; }
static uint64_t g_ctype_toupper() { static uint32_t s = LowTable(*__ctype_toupper_loc()); return s; }
static uint64_t g_ctype_tolower() { static uint32_t s = LowTable(*__ctype_tolower_loc()); return s; }
#else
// glibc's tables, which its headers have the game's code look in
static uint64_t g_ctype_b()
{
    static uint32_t s;
    if (!s)
    {
        unsigned short t[384] = {};
        for (int c = 0; c < 128; c++)
            t[c + 128] = (isupper(c) ? 1 << 8 : 0) | (islower(c) ? 1 << 9 : 0) | (isalpha(c) ? 1 << 10 : 0) |
                         (isdigit(c) ? 1 << 11 : 0) | (isxdigit(c) ? 1 << 12 : 0) | (isspace(c) ? 1 << 13 : 0) |
                         (isprint(c) ? 1 << 14 : 0) | (isgraph(c) ? 1 << 15 : 0) | (c == ' ' || c == '\t' ? 1 : 0) |
                         (iscntrl(c) ? 1 << 1 : 0) | (ispunct(c) ? 1 << 2 : 0) | (isalnum(c) ? 1 << 3 : 0);
        s = LowTable(t + 128);
    }
    return s;
}
static uint32_t CaseTable(bool bUp)
{
    int32_t t[384];
    for (int i = 0; i < 384; i++)
    {
        int c = i - 128;
        t[i] = c >= 0 && c < 128 ? (bUp ? toupper(c) : tolower(c)) : c;
    }
    return LowTable(t + 128);
}
static uint64_t g_ctype_toupper() { static uint32_t s = CaseTable(true); return s; }
static uint64_t g_ctype_tolower() { static uint32_t s = CaseTable(false); return s; }
#endif

// ---- time, files -------------------------------------------------------------------------------------

static uint64_t g_time(P p)
{
    int32_t t = (int32_t)time(NULL);
    if (p)
        *At<int32_t>(p) = t;
    return (uint32_t)t;
}
static uint64_t g_localtime(P p)
{
    static uint32_t s_Tm;
    if (!s_Tm)
        s_Tm = (uint32_t)(uintptr_t)low_calloc(1, 64);
    time_t t = *At<int32_t>(p);
    struct tm tm;
    if (!localtime_r(&t, &tm))
        return 0;
    memcpy(At<void>(s_Tm), &tm, 9 * sizeof(int));
    return s_Tm;
}
static uint64_t g_ctime(P p)
{
    static uint32_t s_Buf;
    if (!s_Buf)
        s_Buf = (uint32_t)(uintptr_t)low_malloc(64);
    time_t t = *At<int32_t>(p);
    char b[64];
    strcpy(At<char>(s_Buf), ctime_r(&t, b) ? b : "\n");
    return s_Buf;
}

std::string plat_Path(const char* pWin);
// The 32-bit C library's struct stat64
static uint64_t g_stat(P pName, P pOut)
{
    struct stat st;
    if (stat(plat_Path(At<char>(pName)).c_str(), &st))
        return N(-1);
    char* o = At<char>(pOut);
    memset(o, 0, 96);
    *(uint32_t*)(o + 16) = st.st_mode;
    *(uint32_t*)(o + 20) = (uint32_t)st.st_nlink;
    *(uint64_t*)(o + 44) = (uint64_t)st.st_size;
    *(int32_t*)(o + 64) = (int32_t)st.st_atime;
    *(int32_t*)(o + 72) = (int32_t)st.st_mtime;
    *(int32_t*)(o + 80) = (int32_t)st.st_ctime;
    return 0;
}

extern "C" FILE* nolf_fopen(const char* pName, const char* pMode);
extern "C" int   nolf_access(const char* pName, int nMode);
extern "C" int   nolf_chdir(const char* pDir);
extern "C" int   nolf_unlink(const char* pName);
extern "C" int   nolf_rename(const char* a, const char* b);

// ---- sockets -------------------------------------------------------------------------------------------

static uint64_t g_ioctl(uint32_t fd, uint32_t nRequest, P pArgs)
{
    return N(ioctl((int)fd, nRequest, At<void>(*At<uint32_t>(pArgs))));
}
static uint64_t g_select(uint32_t n, P r, P w, P e, P pTime)
{
    struct timeval tv;
    if (pTime)
    {
        tv.tv_sec = At<int32_t>(pTime)[0];
        tv.tv_usec = At<int32_t>(pTime)[1];
    }
    return N(select((int)n, At<fd_set>(r), At<fd_set>(w), At<fd_set>(e), pTime ? &tv : NULL));
}
static uint64_t g_gethostbyname(P pName)
{
    static uint32_t* s_p;               // the structure, its lists, addresses, the name
    struct hostent* h = gethostbyname(At<char>(pName));
    if (!h)
        return 0;
    if (!s_p)
        s_p = (uint32_t*)low_malloc(512);
    uint32_t b = (uint32_t)(uintptr_t)s_p;
    memset(s_p, 0, 512);
    snprintf((char*)s_p + 256, 256, "%s", h->h_name);
    s_p[0] = b + 256;
    s_p[1] = b + 20;                    // no aliases
    s_p[2] = (uint32_t)h->h_addrtype;
    s_p[3] = (uint32_t)h->h_length;
    s_p[4] = b + 24;
    for (int i = 0; i < 8 && h->h_addr_list[i] && h->h_length <= 16; i++)
    {
        s_p[6 + i] = b + 64 + i * 16;
        memcpy((char*)s_p + 64 + i * 16, h->h_addr_list[i], h->h_length);
    }
    return b;
}
static uint64_t g_inet_ntoa(uint32_t n)
{
    struct in_addr a;
    memcpy(&a, &n, 4);
    return low_String(inet_ntoa(a));
}

// ---- the list ---------------------------------------------------------------------------------------------

#define MATH1(name) { #name, (void*)(double (*)(double))name }
#define MATH2(name) { #name, (void*)(double (*)(double, double))name }
#define MATH1F(name) { #name, (void*)(float (*)(float))name }
static void g_sincos(double x, double* s, double* c) { *s = sin(x); *c = cos(x); }
static void g_sincosf(float x, float* s, float* c) { *s = sinf(x); *c = cosf(x); }

static const Import s_List[] = {
    // mathematics: called as they are (ir32.py's MATHS)
    MATH1(acos), MATH1(asin), MATH1(atan), MATH1(ceil), MATH1(cos), MATH1(cosh), MATH1(exp), MATH1(exp2),
    MATH1(fabs), MATH1(floor), MATH1(log), MATH1(log10), MATH1(sin), MATH1(sinh), MATH1(sqrt), MATH1(tan), MATH1(tanh),
    MATH2(atan2), MATH2(fmod), MATH2(pow),
    MATH1F(acosf), MATH1F(asinf), MATH1F(atanf), MATH1F(ceilf), MATH1F(cosf), MATH1F(expf), MATH1F(floorf),
    MATH1F(logf), MATH1F(log10f), MATH1F(sinf), MATH1F(sqrtf), MATH1F(tanf),
    { "atan2f", (void*)(float (*)(float, float))atan2f }, { "fmodf", (void*)(float (*)(float, float))fmodf },
    { "powf", (void*)(float (*)(float, float))powf }, { "modf", (void*)(double (*)(double, double*))modf },
    { "sincos", (void*)g_sincos }, { "sincosf", (void*)g_sincosf },

    IMPORT_RAW(printf, g_printf), IMPORT_RAW(fprintf, g_vfprintf), IMPORT_RAW(sprintf, g_vsprintf),
    IMPORT_RAW(snprintf, g_c99vsnprintf), IMPORT_RAW(vsnprintf, g_c99vsnprintf),
    IMPORT_RAW(vsprintf, g_vsprintf), IMPORT_RAW(vfprintf, g_vfprintf),
    IMPORT_RAW(nolf_snprintf, g_vsnprintf), IMPORT_RAW(nolf_vsnprintf, g_vsnprintf),
    IMPORT_RAW(sscanf, g_sscanf), IMPORT_RAW(fscanf, g_fscanf),
    IMPORT_RAW(__isoc99_sscanf, g_sscanf), IMPORT_RAW(__isoc99_fscanf, g_fscanf),
    IMPORT_RAW(__isoc23_sscanf, g_sscanf), IMPORT_RAW(__isoc23_fscanf, g_fscanf),

    IMPORT_AS(malloc, low_malloc), IMPORT_AS(calloc, low_calloc), IMPORT_AS(realloc, low_realloc),
    IMPORT_AS(free, low_free), IMPORT_AS(strdup, low_strdup), IMPORT_RAW(nolf_new, g_new),
    IMPORT(memcpy), IMPORT(memmove), IMPORT(memset), IMPORT(memcmp), IMPORT_AS(bcmp, memcmp), IMPORT_RAW(memchr, g_memchr),
    IMPORT(strcat), IMPORT(strcmp), IMPORT(strcpy), IMPORT(stpcpy), IMPORT(strlen), IMPORT(strncat), IMPORT(strncmp),
    IMPORT(strncpy), IMPORT(strspn), IMPORT(strcspn), IMPORT(strtok), IMPORT(strcasecmp), IMPORT(strncasecmp),
    IMPORT(strtod), IMPORT(atof), IMPORT(atoi),
    IMPORT_RAW(strchr, g_strchr), IMPORT_RAW(strrchr, g_strrchr), IMPORT_RAW(strstr, g_strstr),
    IMPORT_RAW(strpbrk, g_strpbrk), IMPORT_RAW(strtol, g_strtol), IMPORT_RAW(strtoul, g_strtoul),
    IMPORT_RAW(__isoc23_strtol, g_strtol), IMPORT_RAW(__isoc23_strtoul, g_strtoul), IMPORT_RAW(qsort, g_qsort),
    IMPORT_AS(nolf_wcscmp16, nolf_wcscmp16), IMPORT(nolf_wcscpy16), IMPORT(nolf_wcscat16), IMPORT(nolf_wcslen16),
    IMPORT(nolf_wcsncpy16), IMPORT(nolf_wcstombs16),

    IMPORT(isalnum), IMPORT(iscntrl), IMPORT(isalpha), IMPORT(isdigit), IMPORT(isspace), IMPORT(isupper),
    IMPORT(islower), IMPORT(isprint), IMPORT(ispunct), IMPORT(isxdigit), IMPORT(toupper), IMPORT(tolower),
    IMPORT_RAW(__ctype_b_loc, g_ctype_b), IMPORT_RAW(__ctype_toupper_loc, g_ctype_toupper),
    IMPORT_RAW(__ctype_tolower_loc, g_ctype_tolower), IMPORT_RAW(__errno_location, g_errno),

    IMPORT(rand), IMPORT(srand), { "exit", (void*)exit }, { "abort", (void*)abort }, IMPORT(getenv), IMPORT(getcwd),
    IMPORT_RAW(time, g_time), IMPORT_RAW(localtime, g_localtime), IMPORT_RAW(ctime, g_ctime),

    IMPORT(nolf_fopen), IMPORT(nolf_access), IMPORT(nolf_chdir), IMPORT(nolf_unlink), IMPORT(nolf_rename),
    IMPORT_RAW(nolf_stat, g_stat),
    IMPORT(fdopen), { "fopen64", (void*)Thunk<&fopen>::Call },
    IMPORT(fclose), IMPORT(feof), IMPORT(ferror), IMPORT(clearerr), IMPORT(fflush), IMPORT(fgetc), IMPORT(getc),
    IMPORT(fgets), IMPORT(fputc), IMPORT(putc), IMPORT(fputs), IMPORT(puts), IMPORT(putchar), IMPORT(fread),
    IMPORT(fwrite), IMPORT(fseek), IMPORT(ftell), IMPORT(rewind), IMPORT(ungetc), IMPORT(fileno), IMPORT(isatty),

    IMPORT(socket), IMPORT(close), IMPORT(recv), IMPORT(send), IMPORT(setsockopt), IMPORT(gethostname),
    { "bind", (void*)Thunk<&bind>::Call }, { "connect", (void*)Thunk<&connect>::Call },
    IMPORT(listen), IMPORT(accept), IMPORT(recvfrom), IMPORT(sendto), IMPORT(getsockname), IMPORT(shutdown),
    IMPORT_AS(inet_addr, inet_addr), IMPORT_RAW(inet_ntoa, g_inet_ntoa), IMPORT_RAW(ioctl, g_ioctl),
    IMPORT_RAW(select, g_select), IMPORT_RAW(gethostbyname, g_gethostbyname),
    { NULL, NULL }
};

void bridge_Crt() { image_AddImports(s_List); }

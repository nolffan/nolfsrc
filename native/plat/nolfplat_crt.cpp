// nolfplat_crt.cpp -- the Microsoft C runtime's own functions (nolfcrt.h):
// its string helpers, paths, _findfirst, the 16-bit wide strings the engine
// uses, and the new handler.

#include "nolfplat.h"

#include <algorithm>
#include <dirent.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <map>
#include <mutex>
#include <new>
#include <set>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <vector>

// ---- formatting ----------------------------------------------------------------------

// _snprintf: on truncation it writes nSize characters, no terminator, and
// returns -1 (C99's snprintf terminates and returns the length it wanted).
int nolf_vsnprintf(char* pBuf, size_t nSize, const char* pFormat, va_list args)
{
    if (!pBuf || !nSize)
        return -1;
    char* pTmp = (char*)alloca(nSize + 1);
    int n = vsnprintf(pTmp, nSize + 1, pFormat, args);
    if (n < 0)
        return -1;
    if ((size_t)n > nSize)
    {
        memcpy(pBuf, pTmp, nSize);
        return -1;
    }
    memcpy(pBuf, pTmp, (size_t)n + ((size_t)n < nSize ? 1 : 0));
    return n;
}

int nolf_snprintf(char* pBuf, size_t nSize, const char* pFormat, ...)
{
    va_list args;
    va_start(args, pFormat);
    int n = nolf_vsnprintf(pBuf, nSize, pFormat, args);
    va_end(args);
    return n;
}

// ---- strings -----------------------------------------------------------------------------

char* strupr(char* p)
{
    for (char* q = p; q && *q; q++)
        *q = (char)toupper((unsigned char)*q);
    return p;
}

char* strlwr(char* p)
{
    for (char* q = p; q && *q; q++)
        *q = (char)tolower((unsigned char)*q);
    return p;
}

char* _strupr(char* p) { return strupr(p); }
char* _strlwr(char* p) { return strlwr(p); }

static char* plat_ToRadix(unsigned long long v, bool bNeg, char* pBuf, int nRadix)
{
    char tmp[72];
    int n = 0;
    if (nRadix < 2 || nRadix > 36)
        nRadix = 10;
    do
    {
        int d = (int)(v % (unsigned)nRadix);
        tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        v /= (unsigned)nRadix;
    } while (v);
    char* p = pBuf;
    if (bNeg)
        *p++ = '-';
    while (n)
        *p++ = tmp[--n];
    *p = 0;
    return pBuf;
}

// Windows' itoa writes a negative number as two's complement in any radix
// but 10.
char* itoa(int v, char* pBuf, int nRadix)
{
    if (nRadix == 10 && v < 0)
        return plat_ToRadix((unsigned long long)(-(long long)v), true, pBuf, 10);
    return plat_ToRadix((unsigned int)v, false, pBuf, nRadix);
}
char* _itoa(int v, char* pBuf, int nRadix) { return itoa(v, pBuf, nRadix); }

char* ltoa(long v, char* pBuf, int nRadix)
{
    if (nRadix == 10 && v < 0)
        return plat_ToRadix((unsigned long long)(-(long long)v), true, pBuf, 10);
    return plat_ToRadix((unsigned long)v, false, pBuf, nRadix);
}
char* _ltoa(long v, char* pBuf, int nRadix) { return ltoa(v, pBuf, nRadix); }
char* ultoa(unsigned long v, char* pBuf, int nRadix) { return plat_ToRadix(v, false, pBuf, nRadix); }
char* _ultoa(unsigned long v, char* pBuf, int nRadix) { return plat_ToRadix(v, false, pBuf, nRadix); }

// ---- paths ---------------------------------------------------------------------------------

// Drive, directory (with its trailing separator), name and extension, as
// Windows splits a path; either separator.
void _splitpath(const char* pPath, char* pDrive, char* pDir, char* pName, char* pExt)
{
    const char* p = pPath ? pPath : "";
    if (pDrive)
        *pDrive = 0;
    if (p[0] && p[1] == ':')
    {
        if (pDrive)
        {
            pDrive[0] = p[0];
            pDrive[1] = ':';
            pDrive[2] = 0;
        }
        p += 2;
    }
    const char* pLastSep = NULL;
    for (const char* q = p; *q; q++)
        if (*q == '\\' || *q == '/')
            pLastSep = q;
    const char* pFile = pLastSep ? pLastSep + 1 : p;
    if (pDir)
    {
        size_t n = (size_t)(pFile - p);
        if (n >= _MAX_DIR)
            n = _MAX_DIR - 1;
        memcpy(pDir, p, n);
        pDir[n] = 0;
    }
    const char* pDot = strrchr(pFile, '.');
    if (!pDot)
        pDot = pFile + strlen(pFile);
    if (pName)
    {
        size_t n = (size_t)(pDot - pFile);
        if (n >= _MAX_FNAME)
            n = _MAX_FNAME - 1;
        memcpy(pName, pFile, n);
        pName[n] = 0;
    }
    if (pExt)
    {
        strncpy(pExt, pDot, _MAX_EXT - 1);
        pExt[_MAX_EXT - 1] = 0;
    }
}

void _makepath(char* pPath, const char* pDrive, const char* pDir, const char* pName, const char* pExt)
{
    pPath[0] = 0;
    if (pDrive && *pDrive)
    {
        strncat(pPath, pDrive, 2);
        if (pDrive[1] != ':')
            strcat(pPath, ":");
    }
    if (pDir && *pDir)
    {
        strcat(pPath, pDir);
        char c = pDir[strlen(pDir) - 1];
        if (c != '\\' && c != '/')
            strcat(pPath, "\\");
    }
    if (pName)
        strcat(pPath, pName);
    if (pExt && *pExt)
    {
        if (*pExt != '.')
            strcat(pPath, ".");
        strcat(pPath, pExt);
    }
}

char* _fullpath(char* pAbs, const char* pRel, size_t nMax)
{
    std::string s = plat_Path(pRel);
    if (s.empty() || s[0] != '/')
    {
        char cwd[1024];
        if (!getcwd(cwd, sizeof(cwd)))
            return NULL;
        s = std::string(cwd) + "/" + s;
    }
    if (!pAbs)
    {
        nMax = s.size() + 1;
        pAbs = (char*)plat_Malloc(nMax);
    }
    if (!pAbs || s.size() >= nMax)
        return NULL;
    strcpy(pAbs, s.c_str());
    return pAbs;
}

int _mkdir(const char* pDir) { return mkdir(plat_Path(pDir).c_str(), 0755); }
int mkdir_win(const char* pDir) { return _mkdir(pDir); }

long _filelength(int fd)
{
    struct stat st;
    return fstat(fd, &st) ? -1 : (long)st.st_size;
}
long filelength(int fd) { return _filelength(fd); }

// ---- _findfirst ------------------------------------------------------------------------------

struct PlatFind {
    DIR*        pDir;
    std::string sDir;           // this system's path of the directory
    std::string sPattern;       // the name pattern, matched without case
};

static bool plat_FindNextMatch(PlatFind* f, struct _finddata_t* pData)
{
    while (struct dirent* e = readdir(f->pDir))
    {
        const char* name = e->d_name;
        // "*.*" is everything on Windows, names without a dot too
        bool bMatch = f->sPattern == "*.*" || f->sPattern == "*" ||
                      fnmatch(f->sPattern.c_str(), name, FNM_CASEFOLD) == 0;
        if (!bMatch)
            continue;
        struct stat st;
        std::string full = f->sDir + "/" + name;
        if (stat(full.c_str(), &st))
            continue;
        memset(pData, 0, sizeof(*pData));
        pData->attrib = S_ISDIR(st.st_mode) ? _A_SUBDIR : _A_NORMAL;
        if (!(st.st_mode & S_IWUSR))
            pData->attrib |= _A_RDONLY;
        pData->time_create = st.st_ctime;
        pData->time_access = st.st_atime;
        pData->time_write = st.st_mtime;
        pData->size = (uint32_t)st.st_size;
        strncpy(pData->name, name, sizeof(pData->name) - 1);
        return true;
    }
    return false;
}

intptr_t _findfirst(const char* pSpec, struct _finddata_t* pData)
{
    std::string spec = pSpec ? pSpec : "";
    for (size_t i = 0; i < spec.size(); i++)
        if (spec[i] == '\\')
            spec[i] = '/';
    size_t slash = spec.rfind('/');
    std::string dir = slash == std::string::npos ? "." : spec.substr(0, slash);
    std::string pat = slash == std::string::npos ? spec : spec.substr(slash + 1);
    PlatFind* f = new PlatFind;
    f->sDir = dir.empty() ? "/" : plat_Path(dir.c_str());
    f->sPattern = pat;
    f->pDir = opendir(f->sDir.c_str());
    if (!f->pDir || !plat_FindNextMatch(f, pData))
    {
        if (f->pDir)
            closedir(f->pDir);
        delete f;
        errno = ENOENT;
        return -1;
    }
    return (intptr_t)f;
}

int _findnext(intptr_t hFind, struct _finddata_t* pData)
{
    PlatFind* f = (PlatFind*)hFind;
    if (!f || hFind == -1 || !plat_FindNextMatch(f, pData))
    {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int _findclose(intptr_t hFind)
{
    PlatFind* f = (PlatFind*)hFind;
    if (!f || hFind == -1)
        return -1;
    closedir(f->pDir);
    delete f;
    return 0;
}

// ---- 16-bit wide strings (nolfwchar16.h) -----------------------------------------------------

typedef unsigned short W16;

int nolf_wcscmp16(const W16* a, const W16* b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a < *b ? -1 : *a > *b ? 1 : 0;
}

W16* nolf_wcscpy16(W16* d, const W16* s)
{
    W16* r = d;
    while ((*d++ = *s++))
        ;
    return r;
}

W16* nolf_wcscat16(W16* d, const W16* s)
{
    W16* r = d;
    while (*d)
        d++;
    while ((*d++ = *s++))
        ;
    return r;
}

unsigned int nolf_wcslen16(const W16* s)
{
    const W16* p = s;
    while (*p)
        p++;
    return (unsigned int)(p - s);
}

W16* nolf_wcsncpy16(W16* d, const W16* s, unsigned int n)
{
    unsigned int i = 0;
    for (; i < n && s[i]; i++)
        d[i] = s[i];
    for (; i < n; i++)
        d[i] = 0;
    return d;
}

// The game's text is single-byte (code page 1252): each wide character
// becomes one byte, '?' past 255.
unsigned int nolf_wcstombs16(char* d, const W16* s, unsigned int n)
{
    unsigned int i = 0;
    for (; s[i]; i++)
    {
        if (d)
        {
            if (i >= n)
                return i;
            d[i] = (char)(s[i] < 256 ? s[i] : '?');
        }
    }
    if (d && i < n)
        d[i] = 0;
    return i;
}

unsigned int nolf_mbstowcs16(W16* d, const char* s, unsigned int n)
{
    unsigned int i = 0;
    for (; s[i]; i++)
    {
        if (d)
        {
            if (i >= n)
                return i;
            d[i] = (unsigned char)s[i];
        }
    }
    if (d && i < n)
        d[i] = 0;
    return i;
}

// ---- the new handler, pure calls, the link's traps ------------------------------------------

static _PNH s_pNewHandler;

static void plat_NewHandler()
{
    // Microsoft's handler is told the size that failed and returns nonzero
    // to try again; the standard one is told nothing and must free memory
    // or throw. Asking for the retry with size 0 is the closest.
    if (!s_pNewHandler || !NOLF_CALL(s_pNewHandler, 0))
        throw std::bad_alloc();
}

_PNH _set_new_handler(_PNH pHandler)
{
    _PNH pOld = s_pNewHandler;
    s_pNewHandler = pHandler;
    std::set_new_handler(pHandler ? plat_NewHandler : NULL);
    return pOld;
}

extern "C" int nolf_purecall(void)
{
    plat_Log("nolf: pure virtual function called");
    abort();
}

// A function the engine's reconstruction never defines (native/tools/
// mklink.py's traps): reaching one is a gap in the port, named here.
extern "C" void nolf_unresolved(const char* pName)
{
    plat_Log("nolf: called %s, which the engine does not define (see native/emit/README.md)", pName);
    abort();
}

// ---- the archives ----------------------------------------------------------------------------
//
// The engine reads its .rez files a little at a time, all over the place:
// for a level some twenty thousand reads of 4 KB and as many seeks. On a
// Windows drive under WSL each is a trip to Windows and back, and nothing
// is remembered. So big files opened for reading go through a cache of
// 128 KB pieces, kept while there is room.

#if defined(__GLIBC__) || defined(__ANDROID__)
struct PlatPiece {
    std::vector<char> data;
    uint64_t          nUsed;
};
struct PlatCachedFile {
    int      fd;
    off64_t  nSize, nPos;
    std::map<off64_t, PlatPiece> pieces;
};
static const size_t PIECE = 128 << 10, CACHE_MOST = 64 << 20;
static std::mutex s_CacheLock;
static std::set<PlatCachedFile*> s_CachedFiles;
static size_t s_nCached;
static uint64_t s_nCacheClock;

static void plat_DropOldest()
{
    PlatCachedFile* pFile = NULL;
    std::map<off64_t, PlatPiece>::iterator old;
    for (PlatCachedFile* c : s_CachedFiles)
        for (auto it = c->pieces.begin(); it != c->pieces.end(); ++it)
            if (!pFile || it->second.nUsed < old->second.nUsed)
            {
                pFile = c;
                old = it;
            }
    if (!pFile)
        return;
    s_nCached -= old->second.data.size();
    pFile->pieces.erase(old);
}

static ssize_t plat_CacheRead(void* p, char* pOut, size_t n)
{
    PlatCachedFile* c = (PlatCachedFile*)p;
    std::lock_guard<std::mutex> lock(s_CacheLock);
    size_t nDone = 0;
    while (nDone < n && c->nPos < c->nSize)
    {
        off64_t nPiece = c->nPos / (off64_t)PIECE;
        size_t nAt = (size_t)(c->nPos - nPiece * (off64_t)PIECE);
        auto it = c->pieces.find(nPiece);
        if (it == c->pieces.end())
        {
            PlatPiece piece;
            piece.data.resize(PIECE);
            size_t nGot = 0;
            while (nGot < PIECE)
            {
                ssize_t r = pread64(c->fd, &piece.data[nGot], PIECE - nGot, nPiece * (off64_t)PIECE + nGot);
                if (r < 0 && errno == EINTR)
                    continue;
                if (r < 0 && !nGot)
                    return nDone ? (ssize_t)nDone : -1;
                if (r <= 0)
                    break;
                nGot += (size_t)r;
            }
            piece.data.resize(nGot);
            while (s_nCached + nGot > CACHE_MOST && s_nCached)
                plat_DropOldest();
            s_nCached += nGot;
            it = c->pieces.insert(std::make_pair(nPiece, std::move(piece))).first;
        }
        it->second.nUsed = ++s_nCacheClock;
        size_t nHave = it->second.data.size();
        if (nAt >= nHave)
            break;                          // the file got shorter
        size_t k = std::min(n - nDone, nHave - nAt);
        memcpy(pOut + nDone, &it->second.data[nAt], k);
        nDone += k;
        c->nPos += (off64_t)k;
    }
    return (ssize_t)nDone;
}

static int plat_CacheSeek(void* p, off64_t* pPos, int nFrom)
{
    PlatCachedFile* c = (PlatCachedFile*)p;
    off64_t n = *pPos + (nFrom == SEEK_CUR ? c->nPos : nFrom == SEEK_END ? c->nSize : 0);
    if (n < 0)
        return -1;
    *pPos = c->nPos = n;
    return 0;
}

static int plat_CacheClose(void* p)
{
    PlatCachedFile* c = (PlatCachedFile*)p;
    std::lock_guard<std::mutex> lock(s_CacheLock);
    s_CachedFiles.erase(c);
    for (auto& it : c->pieces)
        s_nCached -= it.second.data.size();
    close(c->fd);
    delete c;
    return 0;
}

// NULL for a file that is not big enough to matter: the usual fopen's.
static FILE* plat_OpenCached(const std::string& path)
{
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return NULL;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < (4 << 20))
    {
        close(fd);
        return NULL;
    }
    PlatCachedFile* c = new PlatCachedFile;
    c->fd = fd;
    c->nSize = st.st_size;
    c->nPos = 0;
#ifdef __ANDROID__
    FILE* f = funopen64(c, [](void* p, char* b, int n) { return (int)plat_CacheRead(p, b, (size_t)n); }, NULL,
                        [](void* p, fpos64_t n, int nFrom) -> fpos64_t {
                            off64_t at = n;
                            return plat_CacheSeek(p, &at, nFrom) ? -1 : at;
                        }, plat_CacheClose);
#else
    cookie_io_functions_t fn = { plat_CacheRead, NULL, plat_CacheSeek, plat_CacheClose };
    FILE* f = fopencookie(c, "rb", fn);
#endif
    std::lock_guard<std::mutex> lock(s_CacheLock);
    if (!f)
    {
        close(fd);
        delete c;
    }
    else
        s_CachedFiles.insert(c);
    return f;
}
#else
static FILE* plat_OpenCached(const std::string&) { return NULL; }
#endif

// ---- files by the game's paths (nolfcrt.h) ---------------------------------------------------

extern "C" FILE* nolf_fopen(const char* pName, const char* pMode)
{
    if (!pName)
        return NULL;
    std::string path = plat_Path(pName);
    if (pMode[0] == 'r' && !strchr(pMode, '+'))
        if (FILE* f = plat_OpenCached(path))
            return f;
    return fopen(path.c_str(), pMode);
}
extern "C" int nolf_access(const char* pName, int nMode) { return access(plat_Path(pName).c_str(), nMode); }
extern "C" int nolf_unlink(const char* pName) { return unlink(plat_Path(pName).c_str()); }
extern "C" int nolf_rename(const char* a, const char* b) { return rename(plat_Path(a).c_str(), plat_Path(b).c_str()); }
extern "C" int nolf_chdir(const char* p) { return chdir(plat_Path(p).c_str()); }
extern "C" int nolf_stat(const char* p, struct stat* s) { return stat(plat_Path(p).c_str(), s); }

// Memory ran out: whether the game's handler says to try again.
extern "C" int nolf_NewFailed(size_t n) { return s_pNewHandler ? NOLF_CALL(s_pNewHandler, n) : 0; }

// operator new for the game's code (native/msrt/msrt.c): the memory, or the
// handler asked for it again (_set_new_handler)
extern "C" void* nolf_new(size_t n)
{
    for (;;)
    {
        if (void* p = malloc(n ? n : 1))
            return p;
        if (!s_pNewHandler || !NOLF_CALL(s_pNewHandler, n))
            return NULL;
    }
}

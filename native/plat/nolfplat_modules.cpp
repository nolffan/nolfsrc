// nolfplat_modules.cpp -- LoadLibrary, GetProcAddress and resources.
//
// The engine and the game load modules by Windows file name, often a copy
// the engine extracted from a .rez archive to a temporary file. Natively a
// name is one of:
//
//   built in      compiled into the program and registered here by name
//                 (the renderer, the XInput stand-in): GetProcAddress
//                 answers from the module's table
//   a game module CShell.dll and Object.lto, built as shared libraries
//                 (libnolf_cshell.so, libnolf_object.so) beside the program
//                 and opened with dlopen
//   a PE file     anything else that is a Windows DLL or EXE on disk:
//                 opened for its resources only (CRes.dll's and
//                 ltmsg.dll's strings, the console font in lithtech.exe),
//                 never for code
//
// FindResource/LoadResource/LoadString read a PE file's resource directory.
// The program's own module (GetModuleHandle(NULL), FindResource(NULL, ...))
// is the Windows build's lithtech.exe in the game directory, when there is
// one.

#include "nolfplat.h"

#ifdef __LP64__
// the game's modules have 32-bit pointers: the system's loader cannot open them
#include "../host/image.h"
#ifdef __ANDROID__
#include <dlfcn.h>
#endif
#define dlopen(name, mode)  image_Open(name)
#define dlsym(h, name)      image_Symbol((Image*)(h), name)
#define dlclose(h)          image_Close((Image*)(h))
#define dlerror()           "see above"
#else
#include <dlfcn.h>
#endif
#include <map>
#include <mutex>
#include <vector>

// ---- the registry of built-in modules ---------------------------------------------------

struct PlatBuiltin {
    const char* pName;              // file name, lower case ("opengl.ren")
    void* (*pLookup)(const char* pProc);
};

static std::vector<PlatBuiltin>& plat_Builtins()
{
    static std::vector<PlatBuiltin> s;
    return s;
}

void plat_RegisterModule(const char* pName, void* (*pLookup)(const char* pProc))
{
    PlatBuiltin b = { pName, pLookup };
    plat_Builtins().push_back(b);
}

// A file's bytes, which the game reads its resources from.
#ifdef __LP64__
template<class T> struct LowAllocator {
    typedef T value_type;
    T*   allocate(size_t n) { return (T*)low_malloc(n * sizeof(T)); }
    void deallocate(T* p, size_t) { low_free(p); }
    bool operator==(const LowAllocator&) const { return true; }
    bool operator!=(const LowAllocator&) const { return false; }
};
typedef std::vector<uint8_t, LowAllocator<uint8_t> > PlatBytes;
#else
typedef std::vector<uint8_t> PlatBytes;
#endif

// ---- PE resources ---------------------------------------------------------------------------

struct PlatModule : PlatHandle {
    std::string           sName;     // file name, lower case
    const PlatBuiltin*    pBuiltin;
    void*                 pDL;       // dlopen's handle
    PlatBytes             pe;        // a PE file's bytes
    uint32_t              nRsrcRVA, nRsrcOff;   // the resource directory
    int                   nRef;      // LoadLibrary less FreeLibrary
    struct Section { uint32_t va, size, off; };
    std::vector<Section>  sections;
    PlatModule() : PlatHandle(MODULE), pBuiltin(NULL), pDL(NULL), nRsrcRVA(0), nRsrcOff(0), nRef(1) {}
};

struct PlatResource {
    PlatModule* pModule;
    uint32_t    nOff, nSize;        // the data, in pe
};

static uint16_t rd16(const PlatBytes& b, size_t o) { return o + 2 <= b.size() ? (uint16_t)(b[o] | b[o + 1] << 8) : 0; }
static uint32_t rd32(const PlatBytes& b, size_t o)
{
    return o + 4 <= b.size() ? (uint32_t)(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24) : 0;
}

static bool plat_ParsePE(PlatModule* m)
{
    const PlatBytes& b = m->pe;
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return false;
    uint32_t pe = rd32(b, 0x3c);
    if (rd32(b, pe) != 0x00004550)                 // "PE\0\0"
        return false;
    uint16_t nSections = rd16(b, pe + 6), nOptSize = rd16(b, pe + 20);
    uint32_t opt = pe + 24;
    uint16_t magic = rd16(b, opt);
    uint32_t dirs = opt + (magic == 0x20b ? 112 : 96);
    m->nRsrcRVA = rd32(b, dirs + 2 * 8);           // IMAGE_DIRECTORY_ENTRY_RESOURCE
    uint32_t sec = opt + nOptSize;
    for (int i = 0; i < nSections; i++, sec += 40)
    {
        PlatModule::Section s = { rd32(b, sec + 12), rd32(b, sec + 16), rd32(b, sec + 20) };
        uint32_t vsize = rd32(b, sec + 8);
        if (vsize > s.size)
            s.size = vsize;
        m->sections.push_back(s);
    }
    for (size_t i = 0; i < m->sections.size(); i++)
        if (m->nRsrcRVA >= m->sections[i].va && m->nRsrcRVA < m->sections[i].va + m->sections[i].size)
            m->nRsrcOff = m->nRsrcRVA - m->sections[i].va + m->sections[i].off;
    return m->nRsrcOff != 0;
}

static uint32_t plat_RvaToOff(PlatModule* m, uint32_t rva)
{
    for (size_t i = 0; i < m->sections.size(); i++)
        if (rva >= m->sections[i].va && rva < m->sections[i].va + m->sections[i].size)
            return rva - m->sections[i].va + m->sections[i].off;
    return 0;
}

// A resource directory entry by id, or by name (compared without case).
static uint32_t plat_ResDirFind(PlatModule* m, uint32_t dir, uintptr_t id, const char* pName)
{
    const PlatBytes& b = m->pe;
    uint32_t base = m->nRsrcOff;
    uint16_t nNamed = rd16(b, base + dir + 12), nIds = rd16(b, base + dir + 14);
    uint32_t e = base + dir + 16;
    for (int i = 0; i < nNamed + nIds; i++, e += 8)
    {
        uint32_t nameField = rd32(b, e), off = rd32(b, e + 4);
        bool bMatch;
        if (nameField & 0x80000000)
        {
            if (!pName)
                continue;
            uint32_t s = base + (nameField & 0x7fffffff);
            uint16_t n = rd16(b, s);
            std::string name;
            for (int k = 0; k < n; k++)
                name += (char)rd16(b, s + 2 + 2 * k);
            bMatch = !strcasecmp(name.c_str(), pName);
        }
        else
            bMatch = !pName && nameField == id;
        if (bMatch)
            return off;
    }
    return 0xffffffff;
}

// FindResource's name/type: an integer (MAKEINTRESOURCE), "#123", or a name.
static void plat_ResKey(LPCSTR p, uintptr_t* pId, const char** ppName)
{
    if ((uintptr_t)p < 0x10000)
    {
        *pId = (uintptr_t)p;
        *ppName = NULL;
    }
    else if (p[0] == '#')
    {
        *pId = (uintptr_t)atoi(p + 1);
        *ppName = NULL;
    }
    else
    {
        *pId = 0;
        *ppName = p;
    }
}

static bool plat_FindRes(PlatModule* m, LPCSTR pName, LPCSTR pType, PlatResource* pOut)
{
    if (!m || !m->nRsrcOff)
        return false;
    uintptr_t id;
    const char* name;
    plat_ResKey(pType, &id, &name);
    uint32_t d = plat_ResDirFind(m, 0, id, name);
    if (d == 0xffffffff || !(d & 0x80000000))
        return false;
    plat_ResKey(pName, &id, &name);
    d = plat_ResDirFind(m, d & 0x7fffffff, id, name);
    if (d == 0xffffffff || !(d & 0x80000000))
        return false;
    // the first language
    uint32_t langDir = m->nRsrcOff + (d & 0x7fffffff);
    if (rd16(m->pe, langDir + 12) + rd16(m->pe, langDir + 14) == 0)
        return false;
    uint32_t data = rd32(m->pe, langDir + 16 + 4);
    if (data & 0x80000000)
        return false;
    uint32_t de = m->nRsrcOff + data;
    pOut->pModule = m;
    pOut->nOff = plat_RvaToOff(m, rd32(m->pe, de));
    pOut->nSize = rd32(m->pe, de + 4);
    return pOut->nOff && pOut->nOff + pOut->nSize <= m->pe.size();
}

// ---- loading ---------------------------------------------------------------------------------

static std::mutex s_ModLock;
static std::map<std::string, PlatModule*> s_Modules;    // by file name, lower case

static std::string plat_BaseLower(const char* pName)
{
    std::string s = pName ? pName : "";
    size_t slash = s.find_last_of("/\\");
    if (slash != std::string::npos)
        s = s.substr(slash + 1);
    for (size_t i = 0; i < s.size(); i++)
        s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}

std::string plat_ExeDir()
{
    char buf[1024];
#ifdef __ANDROID__
    // the app's own libraries, which this is one of
    Dl_info d;
    if (dladdr((void*)plat_ExeDir, &d) && d.dli_fname && strchr(d.dli_fname, '/'))
        return std::string(d.dli_fname).substr(0, std::string(d.dli_fname).rfind('/'));
#endif
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0)
        return ".";
    buf[n] = 0;
    std::string s = buf;
    size_t slash = s.rfind('/');
    return slash == std::string::npos ? "." : s.substr(0, slash);
}

// The game modules natively: CShell.dll and Object.lto as shared libraries.
static const char* plat_NativeModule(const std::string& base)
{
    if (base == "cshell.dll")
        return "libnolf_cshell.so";
    if (base == "object.lto")
        return "libnolf_object.so";
    // the same copied out of a .rez under GetTempFileName's name (clientdsi.cpp's
    // sub_42e110 retries there): "csh58DD.tmp", "obj1A2B.tmp"
    if (base.size() == 11 && base.compare(7, 4, ".tmp") == 0)
    {
        if (base.compare(0, 3, "csh") == 0)
            return "libnolf_cshell.so";
        if (base.compare(0, 3, "obj") == 0)
            return "libnolf_object.so";
    }
    // Every render DLL is the modern renderer on OpenGL ES (gles.ren's
    // backend, on the SDL window): the Windows game directory's d3d.ren,
    // d3d9.ren and opengl.ren, whichever autoexec.cfg names
    if (base.size() > 4 && base.compare(base.size() - 4, 4, ".ren") == 0)
        return "libnolf_render.so";
    return NULL;
}

// The controller (nolfplat_pad.cpp)
extern "C" DWORD plat_XInputGetState(DWORD nUser, void* pState);
static void* plat_XInput(const char* pProc)
{
    if (strcmp(pProc, "XInputGetState"))
        return NULL;
#ifdef __LP64__
    extern uint32_t bridge_XInput();
    return (void*)(uintptr_t)bridge_XInput();
#else
    return (void*)plat_XInputGetState;
#endif
}

static PlatModule* plat_Load(const char* pName)
{
    if (plat_Builtins().empty())
        plat_RegisterModule("xinput1_4.dll", plat_XInput);
    std::string base = plat_BaseLower(pName);
    std::lock_guard<std::mutex> lock(s_ModLock);
    std::map<std::string, PlatModule*>::iterator it = s_Modules.find(base);
    // a game DLL extracted again (to another temporary file) is the same module
    if (it != s_Modules.end() && (it->second->pBuiltin || it->second->pDL))
    {
        it->second->nRef++;
        return it->second;
    }

    PlatModule* m = new PlatModule;
    m->sName = base;
    std::vector<PlatBuiltin>& builtins = plat_Builtins();
    for (size_t i = 0; i < builtins.size(); i++)
        if (base == builtins[i].pName)
            m->pBuiltin = &builtins[i];
    if (!m->pBuiltin)
    {
        if (const char* so = plat_NativeModule(base))
        {
            std::string path = plat_ExeDir() + "/" + so;
            m->pDL = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (!m->pDL)
                m->pDL = dlopen(so, RTLD_NOW | RTLD_LOCAL);
            if (!m->pDL)
            {
                plat_Log("nolf: could not load %s for %s: %s", so, pName, dlerror());
                delete m;
                return NULL;
            }
        }
        else
        {
            // a Windows file: its resources
            std::string path = plat_Path(pName);
            FILE* f = fopen(path.c_str(), "rb");
            if (!f)
            {
                plat_Log("nolf: LoadLibrary(%s): no such module", pName);
                delete m;
                return NULL;
            }
            fseek(f, 0, SEEK_END);
            long n = ftell(f);
            fseek(f, 0, SEEK_SET);
            m->pe.resize(n > 0 ? (size_t)n : 0);
            if (n > 0 && fread(&m->pe[0], 1, (size_t)n, f) != (size_t)n)
                m->pe.clear();
            fclose(f);
            if (!plat_ParsePE(m))
                plat_Log("nolf: LoadLibrary(%s): not a Windows module with resources", pName);
        }
    }
    s_Modules[base] = m;
    return m;
}

HMODULE LoadLibrary(const char* pName) { return (HMODULE)plat_Load(pName); }
HMODULE LoadLibraryA(const char* pName) { return LoadLibrary(pName); }

// The game's modules are unloaded as Windows would: their statics are
// destroyed here, while the engine they call is still there, and are new
// when the module is loaded again. A Windows file's resources stay.
BOOL FreeLibrary(HMODULE h)
{
    PlatModule* m = (PlatModule*)h;
    if (!m)
        return FALSE;
    void* pDL = NULL;
    {
        std::lock_guard<std::mutex> lock(s_ModLock);
        std::map<std::string, PlatModule*>::iterator it = s_Modules.begin();
        while (it != s_Modules.end() && it->second != m)
            ++it;
        if (it == s_Modules.end())
            return FALSE;
        if (!m->pDL || --m->nRef > 0)
            return TRUE;
        pDL = m->pDL;
        s_Modules.erase(it);
        delete m;
    }
    dlclose(pDL);
    return TRUE;
}

FARPROC GetProcAddress(HMODULE h, const char* pProc)
{
    PlatModule* m = (PlatModule*)h;
    if (!m || (uintptr_t)pProc < 0x10000)
        return NULL;
    void* p = NULL;
    if (m->pBuiltin)
        p = m->pBuiltin->pLookup(pProc);
    else if (m->pDL)
        p = dlsym(m->pDL, pProc);
    if (!p)
        plat_Log("nolf: GetProcAddress(%s, %s): not found", m->sName.c_str(), pProc);
    return (FARPROC)p;
}

// The program's own module: lithtech.exe's resources, when the Windows
// build's lithtech.exe is in the game directory.
static PlatModule* plat_MainModule()
{
    static PlatModule* s_pMain;
    static bool s_bTried;
    if (!s_bTried)
    {
        s_bTried = true;
        std::string exe = std::string(plat_GameDir()) + "/lithtech.exe";
        if (access(plat_Path(exe.c_str()).c_str(), R_OK) == 0)
            s_pMain = plat_Load(exe.c_str());
        if (!s_pMain || !s_pMain->nRsrcOff)
            plat_Log("nolf: no lithtech.exe in %s for the engine's resources (the console font)", plat_GameDir());
    }
    return s_pMain;
}

HMODULE GetModuleHandle(const char* pName)
{
    if (!pName)
        return (HMODULE)plat_MainModule();
    std::lock_guard<std::mutex> lock(s_ModLock);
    std::map<std::string, PlatModule*>::iterator it = s_Modules.find(plat_BaseLower(pName));
    return it == s_Modules.end() ? NULL : (HMODULE)it->second;
}

HRSRC FindResource(HMODULE h, const char* pName, const char* pType)
{
    PlatModule* m = h ? (PlatModule*)h : plat_MainModule();
    PlatResource r;
    if (!plat_FindRes(m, pName, pType, &r))
        return NULL;
    return new PlatResource(r);
}

HGLOBAL LoadResource(HMODULE, HRSRC h) { return h; }

void* LockResource(HGLOBAL h)
{
    PlatResource* r = (PlatResource*)h;
    return r ? &r->pModule->pe[r->nOff] : NULL;
}

DWORD SizeofResource(HMODULE, HRSRC h) { return h ? ((PlatResource*)h)->nSize : 0; }

// A string table entry: block id/16 + 1, entry id % 16, each a counted
// UTF-16 string, made single-byte (code page 1252).
// The strings our build of the client adds to CRes.dll (src/modern/cres):
// the game's own cres.dll is the original, without them.
static const struct { UINT nID; const char* pText; } s_ModStrings[] = {
#include "modstrings.inc"
};

static int plat_ModString(UINT nID, char* pBuf, int nMax)
{
    for (const auto& s : s_ModStrings)
        if (s.nID == nID)
        {
            snprintf(pBuf, nMax, "%s", s.pText);
            return (int)strlen(pBuf);
        }
    return 0;
}

int LoadString(HINSTANCE h, UINT nID, char* pBuf, int nMax)
{
    if (!pBuf || nMax <= 0)
        return 0;
    pBuf[0] = 0;
    PlatModule* m = h ? (PlatModule*)h : plat_MainModule();
    PlatResource r;
    if (!plat_FindRes(m, MAKEINTRESOURCE(nID / 16 + 1), RT_STRING, &r))
        return plat_ModString(nID, pBuf, nMax);
    uint32_t o = r.nOff;
    for (UINT i = 0; i < nID % 16; i++)
        o += 2 + 2 * rd16(m->pe, o);
    uint16_t n = rd16(m->pe, o);
    if (!n)
        return plat_ModString(nID, pBuf, nMax);
    int k = 0;
    for (; k < n && k < nMax - 1; k++)
    {
        uint16_t c = rd16(m->pe, o + 2 + 2 * k);
        pBuf[k] = (char)(c < 256 ? c : '?');
    }
    pBuf[k] = 0;
    return k;
}

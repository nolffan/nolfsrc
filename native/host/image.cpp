// image.cpp -- loading the game's code (image.h).

#include "image.h"
#include "low.h"

#include <algorithm>
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <mutex>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

void plat_Log(const char* pFormat, ...) __attribute__((format(printf, 1, 2)));

struct Image {
    std::string sFile, sName;
    char*       pBase;
    size_t      nSize;
    uint32_t    nLow;               // the lowest address in the file
    std::unordered_map<std::string, uint32_t> symbols;
    std::vector<std::pair<uint32_t, std::string> > names;  // by address, for crash reports
};

static std::vector<Image*> s_Images;
static std::vector<const Import*> s_Imports;
static std::mutex s_Lock;

void image_AddImports(const Import* p) { s_Imports.push_back(p); }

static void* FindImport(const char* pName)
{
    for (const Import* l : s_Imports)
        for (; l->pName; l++)
            if (!strcmp(l->pName, pName))
                return l->pFn;
    return NULL;
}

// The import nothing here provides: named when it is called.
static void Missing()
{
    plat_Log("nolf: the game called a function this build does not have (see the names above)");
    abort();
}

struct Slot { uint32_t p, pad; uint64_t nTarget; };     // tools/mklink.py's nolf_imports, nolf_spares

static Slot* s_pSpares;
static std::unordered_map<void*, uint32_t> s_LowFunctions;

uint32_t image_LowFunction(void* pFn)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    uint32_t& n = s_LowFunctions[pFn];
    if (!n)
    {
        if (!s_pSpares || !s_pSpares->p)
        {
            plat_Log("nolf: no more low functions (mklink.py's SPARES)");
            abort();
        }
        s_pSpares->nTarget = (uint64_t)(uintptr_t)pFn;
        n = s_pSpares->p;
        s_pSpares++;
    }
    return n;
}

static bool Fail(Image* m, int fd, const char* pWhy)
{
    plat_Log("nolf: %s: %s", m->sFile.c_str(), pWhy);
    if (fd >= 0)
        close(fd);
    if (m->pBase)
        munmap(m->pBase, m->nSize);
    delete m;
    return false;
}

#if defined(__x86_64__)
enum { MACHINE = EM_X86_64, REL_RELATIVE = 8, REL_32 = 10, REL_64 = 1, REL_RELATIVE64 = 38 };
#else
enum { MACHINE = EM_AARCH64, REL_RELATIVE = 183, REL_32 = 1, REL_64 = -1, REL_RELATIVE64 = -1 };
#endif

static bool Load(Image*& m)
{
    int fd = open(m->sFile.c_str(), O_RDONLY | O_CLOEXEC);
    Elf32_Ehdr eh;
    if (fd < 0 || pread(fd, &eh, sizeof(eh), 0) != sizeof(eh))
        return Fail(m, fd, "cannot be read");
    if (memcmp(eh.e_ident, ELFMAG, SELFMAG) || eh.e_ident[EI_CLASS] != ELFCLASS32 || eh.e_machine != MACHINE ||
        eh.e_phnum > 32)
        return Fail(m, fd, "is not code for this processor");
    Elf32_Phdr ph[32];
    pread(fd, ph, eh.e_phnum * sizeof(ph[0]), eh.e_phoff);
    const uint32_t nPage = (uint32_t)sysconf(_SC_PAGESIZE);
    uint32_t nLow = 0xffffffff, nHigh = 0;
    for (int i = 0; i < eh.e_phnum; i++)
        if (ph[i].p_type == PT_LOAD)
        {
            nLow = std::min(nLow, ph[i].p_vaddr & ~(nPage - 1));
            nHigh = std::max(nHigh, ph[i].p_vaddr + ph[i].p_memsz);
        }
    m->nLow = nLow;
    m->nSize = (nHigh - nLow + nPage - 1) & ~(size_t)(nPage - 1);
    m->pBase = (char*)low_Map(m->nSize);
    if (!m->pBase)
        return Fail(m, fd, "there is no room for it below 4 GB");
    mprotect(m->pBase, m->nSize, PROT_NONE);
    char* b = m->pBase - nLow;
    const Elf32_Dyn* pDyn = NULL;
    for (int i = 0; i < eh.e_phnum; i++)
    {
        const Elf32_Phdr& p = ph[i];
        if (p.p_type == PT_DYNAMIC)
            pDyn = (const Elf32_Dyn*)(b + p.p_vaddr);
        if (p.p_type != PT_LOAD)
            continue;
        int nProt = (p.p_flags & PF_R ? PROT_READ : 0) | (p.p_flags & PF_W ? PROT_WRITE : 0) |
                    (p.p_flags & PF_X ? PROT_EXEC : 0);
        uint32_t at = p.p_vaddr & ~(nPage - 1), nSkew = p.p_vaddr - at;
        uint32_t nFile = p.p_filesz + nSkew, nMem = p.p_memsz + nSkew;
        uint32_t nFilePages = (nFile + nPage - 1) & ~(nPage - 1), nMemPages = (nMem + nPage - 1) & ~(nPage - 1);
        if (p.p_filesz && mmap(b + at, nFile, nProt, MAP_PRIVATE | MAP_FIXED, fd, p.p_offset - nSkew) == MAP_FAILED)
            return Fail(m, fd, "cannot be mapped");
        if (nMem > nFile)
        {
            if (p.p_filesz && (nProt & PROT_WRITE))
                memset(b + at + nFile, 0, std::min(nFilePages, nMemPages) - nFile);
            if (nMemPages > nFilePages || !p.p_filesz)
            {
                uint32_t nFrom = p.p_filesz ? nFilePages : 0;
                mprotect(b + at + nFrom, nMemPages - nFrom, nProt);
            }
        }
    }
    if (!pDyn)
        return Fail(m, fd, "is not a shared library");

    uint32_t nRela = 0, nRelaSize = 0, nSym = 0, nStr = 0, nHash = 0, nInit = 0, nInitSize = 0;
    for (const Elf32_Dyn* d = pDyn; d->d_tag != DT_NULL; d++)
        switch (d->d_tag)
        {
        case DT_RELA: nRela = d->d_un.d_ptr; break;
        case DT_RELASZ: nRelaSize = d->d_un.d_val; break;
        case DT_SYMTAB: nSym = d->d_un.d_ptr; break;
        case DT_STRTAB: nStr = d->d_un.d_ptr; break;
        case DT_HASH: nHash = d->d_un.d_ptr; break;
        case DT_INIT_ARRAY: nInit = d->d_un.d_ptr; break;
        case DT_INIT_ARRAYSZ: nInitSize = d->d_un.d_val; break;
        case DT_PLTRELSZ:
            return Fail(m, fd, "was linked with functions missing");
        }
    const Elf32_Sym* pSym = (const Elf32_Sym*)(b + nSym);
    const char* pStr = b + nStr;
    const Elf32_Rela* r = (const Elf32_Rela*)(b + nRela);
    for (uint32_t i = 0; i < nRelaSize / sizeof(*r); i++)
    {
        int nType = ELF32_R_TYPE(r[i].r_info);
        const Elf32_Sym& s = pSym[ELF32_R_SYM(r[i].r_info)];
        char* at = b + r[i].r_offset;
        uint32_t nBase = (uint32_t)(uintptr_t)b;
        if (nType == REL_RELATIVE)
            *(uint32_t*)at = nBase + r[i].r_addend;
        else if (nType == REL_RELATIVE64)
            *(uint64_t*)at = nBase + r[i].r_addend;
        else if ((nType == REL_32 || nType == REL_64) && s.st_shndx != SHN_UNDEF)
        {
            uint32_t v = nBase + s.st_value + r[i].r_addend;
            if (nType == REL_64)
                *(uint64_t*)at = v;
            else
                *(uint32_t*)at = v;
        }
        else
        {
            char why[256];
            snprintf(why, sizeof(why), "has a relocation of type %d for %s", nType, pStr + s.st_name);
            return Fail(m, fd, why);
        }
    }
    uint32_t nSyms = ((const uint32_t*)(b + nHash))[1];
    for (uint32_t i = 1; i < nSyms; i++)
        if (pSym[i].st_shndx != SHN_UNDEF)
            m->symbols[pStr + pSym[i].st_name] = (uint32_t)(uintptr_t)b + pSym[i].st_value;
    close(fd);

    // the platform's functions
    std::string sMissing;
    for (Slot* s = (Slot*)image_Symbol(m, "nolf_imports"); s && s->p; s++)
    {
        const char* pName = (const char*)(uintptr_t)s->p;
        void* p = FindImport(pName);
        if (!p)
            sMissing += std::string(" ") + pName;
        s->nTarget = (uint64_t)(uintptr_t)(p ? p : (void*)Missing);
    }
    if (!sMissing.empty())
        plat_Log("nolf: %s needs what this build does not have:%s", m->sName.c_str(), sMissing.c_str());
    if (!s_pSpares)
        s_pSpares = (Slot*)image_Symbol(m, "nolf_spares");
    static const char* const s_Std[] = { "stdin", "stdout", "stderr" };
    FILE* f[] = { stdin, stdout, stderr };
    for (int i = 0; i < 3; i++)
        if (uint32_t* p = (uint32_t*)image_Symbol(m, s_Std[i]))
            *p = low_To(f[i]);

    {
        std::lock_guard<std::mutex> lock(s_Lock);
        s_Images.push_back(m);
    }
    for (uint32_t i = 0; i < nInitSize / 4; i++)
    {
        uint32_t fn = ((const uint32_t*)(b + nInit))[i];
        if (fn && fn != 0xffffffff)
            ((void (*)())(uintptr_t)fn)();
    }
    return true;
}

Image* image_Open(const char* pFile)
{
    Image* m = new Image;
    m->sFile = pFile;
    m->sName = m->sFile.substr(m->sFile.rfind('/') + 1);
    m->pBase = NULL;
    m->nSize = 0;
    if (!Load(m))
        return NULL;
    if (getenv("NOLF_IMAGES"))
        plat_Log("nolf: %s at %p", pFile, m->pBase - m->nLow);
    return m;
}

void image_Close(Image* m)
{
    if (void* p = image_Symbol(m, "nolf_image_fini"))
        ((void (*)())p)();
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        s_Images.erase(std::remove(s_Images.begin(), s_Images.end(), m), s_Images.end());
    }
    munmap(m->pBase, m->nSize);
    delete m;
}

void* image_Symbol(Image* m, const char* pName)
{
    std::unordered_map<std::string, uint32_t>::iterator it = m->symbols.find(pName);
    return it == m->symbols.end() ? NULL : (void*)(uintptr_t)it->second;
}

// ---- threads --------------------------------------------------------------------------------------

static pthread_t s_GameThread;

struct RunLow { int (*pFn)(void*); void* pArg; int nResult; };
static void* RunLowMain(void* p)
{
    RunLow* r = (RunLow*)p;
    r->nResult = r->pFn(r->pArg);
    return NULL;
}

int image_RunLow(int (*pFn)(void*), void* pArg)
{
    const size_t nStack = 16 << 20;
    RunLow r = { pFn, pArg, 1 };
    void* pStack = low_Map(nStack);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_t t;
    if (!pStack || pthread_attr_setstack(&attr, pStack, nStack) || pthread_create(&t, &attr, RunLowMain, &r))
    {
        plat_Log("nolf: no stack for the game below 4 GB");
        return 1;
    }
    s_GameThread = t;
    pthread_attr_destroy(&attr);
    pthread_join(t, NULL);
    return r.nResult;
}

// ---- crashes --------------------------------------------------------------------------------------

// The names of an image's functions, from the file's whole symbol table.
static void ReadNames(Image* m)
{
    FILE* f = fopen(m->sFile.c_str(), "rb");
    if (!f)
        return;
    Elf32_Ehdr eh;
    std::vector<Elf32_Shdr> sh;
    if (fread(&eh, sizeof(eh), 1, f) == 1)
    {
        sh.resize(eh.e_shnum);
        fseek(f, eh.e_shoff, SEEK_SET);
        if (fread(sh.data(), sizeof(sh[0]), sh.size(), f) != sh.size())
            sh.clear();
    }
    for (const Elf32_Shdr& s : sh)
        if (s.sh_type == SHT_SYMTAB && s.sh_link < sh.size())
        {
            std::vector<Elf32_Sym> syms(s.sh_size / sizeof(Elf32_Sym));
            std::vector<char> str(sh[s.sh_link].sh_size + 1);
            fseek(f, s.sh_offset, SEEK_SET);
            size_t n = fread(syms.data(), sizeof(syms[0]), syms.size(), f);
            fseek(f, sh[s.sh_link].sh_offset, SEEK_SET);
            if (n != syms.size() || !fread(str.data(), 1, str.size() - 1, f))
                break;
            for (const Elf32_Sym& y : syms)
                if (y.st_shndx != SHN_UNDEF && ELF32_ST_TYPE(y.st_info) == STT_FUNC && y.st_name < str.size())
                    m->names.push_back(std::make_pair((uint32_t)y.st_value, std::string(&str[y.st_name])));
        }
    fclose(f);
    std::sort(m->names.begin(), m->names.end());
}

bool image_Describe(uintptr_t n, char* pBuf, int nBuf)
{
    for (Image* m : s_Images)
        if (n >= (uintptr_t)m->pBase && n < (uintptr_t)m->pBase + m->nSize)
        {
            uint32_t v = (uint32_t)(n - (uintptr_t)m->pBase) + m->nLow;
            if (m->names.empty())
                ReadNames(m);
            size_t i = std::upper_bound(m->names.begin(), m->names.end(), std::make_pair(v, std::string("\x7f"))) -
                       m->names.begin();
            if (i)
                snprintf(pBuf, nBuf, "%s+0x%x  %s+0x%x", m->sName.c_str(), v, m->names[i - 1].second.c_str(),
                         v - m->names[i - 1].first);
            else
                snprintf(pBuf, nBuf, "%s+0x%x", m->sName.c_str(), v);
            return true;
        }
    return false;
}

// SIGUSR1 only asks where the game is.
static void OnCrash(int nSig, siginfo_t* si, void* pv)
{
    if (nSig == SIGUSR1 && !pthread_equal(pthread_self(), s_GameThread))
    {
        pthread_kill(s_GameThread, nSig);
        return;
    }
    if (nSig != SIGUSR1)
        signal(nSig, SIG_DFL);
    const ucontext_t* u = (const ucontext_t*)pv;
#if defined(__x86_64__)
    uintptr_t pc = (uintptr_t)u->uc_mcontext.gregs[REG_RIP], fp = (uintptr_t)u->uc_mcontext.gregs[REG_RBP],
              sp = (uintptr_t)u->uc_mcontext.gregs[REG_RSP];
#else
    uintptr_t pc = u->uc_mcontext.pc, fp = u->uc_mcontext.regs[29], sp = u->uc_mcontext.sp;
#endif
    if (nSig == SIGUSR1)
        plat_Log("nolf: is at");
    else
        plat_Log("nolf: crashed: %s at address %p", strsignal(nSig), si->si_addr);
    char buf[512];
    for (int i = 0; i < 24; i++)
    {
        if (!image_Describe(pc, buf, sizeof(buf)))
        {
            Dl_info d;
            if (dladdr((void*)pc, &d) && d.dli_fname)
                snprintf(buf, sizeof(buf), "%s+0x%lx  %s", strrchr(d.dli_fname, '/') ? strrchr(d.dli_fname, '/') + 1 : d.dli_fname,
                         (unsigned long)(pc - (uintptr_t)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
            else
                snprintf(buf, sizeof(buf), "%p", (void*)pc);
        }
        plat_Log("  %s", buf);
        // the frames are on the game's stack; stop when one is not
        if (fp < sp || fp - sp > (8u << 20) || (fp & 7))
            break;
        pc = ((uintptr_t*)fp)[1];
        sp = fp;
        fp = ((uintptr_t*)fp)[0];
    }
    if (nSig != SIGUSR1)
        raise(nSig);
}

void image_CatchCrashes()
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = OnCrash;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    static const int s_Sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP,
#ifndef __ANDROID__                     // (Java's there)
                                  SIGUSR1
#endif
    };
    for (int n : s_Sigs)
        sigaction(n, &sa, NULL);
}

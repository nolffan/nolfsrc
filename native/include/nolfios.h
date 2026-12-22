/* nolfios.h -- the pre-standard iostreams (VC6's old library: iostream.h,
   fstream.h, strstrea.h), as much of them as the game, ButeMgr and CryptMgr
   use: character and block reads and writes, seeking, numbers and strings
   out, files and memory. Self-contained, because the game's C++ is
   compiled to Microsoft's ABI and the system's standard library is not. */
#ifndef NOLF_NOLFIOS_H
#define NOLF_NOLFIOS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef long streampos;
typedef long streamoff;

class streambuf {
public:
    virtual ~streambuf() {}
    virtual int  read(char* p, int n) = 0;              // how many it had
    virtual int  write(const char* p, int n) = 0;
    virtual int  peekc() = 0;                           // -1 at the end
    virtual long seek(long off, int dir, int which) = 0;
    virtual void sync() {}
};

class ios {
public:
    enum open_mode { in = 1, out = 2, ate = 4, app = 8, trunc = 16, nocreate = 32, noreplace = 64, binary = 128 };
    enum seek_dir { beg = 0, cur = 1, end = 2 };
    enum io_state { goodbit = 0, eofbit = 1, failbit = 2, badbit = 4 };
    enum { skipws = 1, left = 2, right = 4, dec = 16, hex = 64, showpoint = 256, scientific = 2048, fixed = 4096 };

    ios() : m_pBuf(0), m_nState(0), m_nFlags(skipws | dec), m_nPrecision(6), m_bOwnBuf(false) {}
    virtual ~ios() { if (m_bOwnBuf) delete m_pBuf; }
    int  good() const { return m_nState == 0; }
    int  eof() const { return m_nState & eofbit; }
    int  fail() const { return m_nState & (failbit | badbit); }
    int  bad() const { return m_nState & badbit; }
    int  operator!() const { return fail(); }
    operator void*() const { return fail() ? 0 : (void*)this; }
    int  rdstate() const { return m_nState; }
    void clear(int n = 0) { m_nState = m_pBuf ? n : (n | badbit); }
    long flags() const { return m_nFlags; }
    long flags(long n) { long o = m_nFlags; m_nFlags = n; return o; }
    long setf(long n) { long o = m_nFlags; m_nFlags |= n; return o; }
    int  precision(int n) { int o = m_nPrecision; m_nPrecision = n; return o; }
    streambuf* rdbuf() const { return m_pBuf; }

protected:
    void setbuf_(streambuf* p, bool bOwn) { if (m_bOwnBuf) delete m_pBuf; m_pBuf = p; m_bOwnBuf = bOwn; m_nState = p ? 0 : badbit; }
    streambuf* m_pBuf;
    int        m_nState;
    long       m_nFlags;
    int        m_nPrecision;
    bool       m_bOwnBuf;
};

class istream : virtual public ios {
public:
    istream() : m_nCount(0) {}
    explicit istream(streambuf* p) : m_nCount(0) { setbuf_(p, false); }
    virtual ~istream() {}
    int get()
    {
        char c;
        m_nCount = 0;
        if (!good() || m_pBuf->read(&c, 1) != 1) { m_nState |= eofbit | failbit; return -1; }
        m_nCount = 1;
        return (unsigned char)c;
    }
    istream& get(char& c) { int n = get(); if (n >= 0) c = (char)n; return *this; }
    int peek() { return good() ? m_pBuf->peekc() : -1; }
    istream& read(char* p, int n)
    {
        m_nCount = 0;
        if (!good()) { m_nState |= failbit; return *this; }
        m_nCount = m_pBuf->read(p, n);
        if (m_nCount < n) m_nState |= eofbit | failbit;
        return *this;
    }
    istream& read(unsigned char* p, int n) { return read((char*)p, n); }
    int gcount() const { return m_nCount; }
    istream& seekg(long off, ios::seek_dir dir = ios::beg)
    {
        m_nState &= ~eofbit;
        if (!fail() && m_pBuf->seek(off, dir, ios::in) < 0) m_nState |= failbit;
        return *this;
    }
    long tellg() { return fail() ? -1 : m_pBuf->seek(0, ios::cur, ios::in); }
    istream& operator>>(char& c)
    {
        int n = skip_();
        if (n >= 0) { get(); c = (char)n; }
        return *this;
    }
    istream& operator>>(unsigned char& c) { return *this >> (char&)c; }
    istream& operator>>(int& v) { long l; if (num_(l)) v = (int)l; return *this; }
    istream& operator>>(unsigned int& v) { long l; if (num_(l)) v = (unsigned int)l; return *this; }
    istream& operator>>(short& v) { long l; if (num_(l)) v = (short)l; return *this; }
    istream& operator>>(unsigned short& v) { long l; if (num_(l)) v = (unsigned short)l; return *this; }
    istream& operator>>(long& v) { long l; if (num_(l)) v = l; return *this; }
    istream& operator>>(unsigned long& v) { long l; if (num_(l)) v = (unsigned long)l; return *this; }
private:
    int skip_()
    {
        int c;
        while ((c = peek()) == ' ' || (c >= 9 && c <= 13)) get();
        if (c < 0) m_nState |= eofbit | failbit;
        return c;
    }
    bool num_(long& l)
    {
        char b[32];
        int n = 0, c = skip_();
        while (n < 31 && ((c >= '0' && c <= '9') || (!n && (c == '-' || c == '+')))) { b[n++] = (char)get(); c = peek(); }
        b[n] = 0;
        if (c < 0 && n) m_nState |= eofbit;
        if (!n || !strpbrk(b, "0123456789")) { m_nState |= failbit; return false; }
        l = b[0] == '-' ? strtol(b, 0, 10) : (long)strtoul(b, 0, 10);
        return true;
    }
    int m_nCount;
};

class ostream : virtual public ios {
public:
    ostream() {}
    explicit ostream(streambuf* p) { setbuf_(p, false); }
    virtual ~ostream() {}
    ostream& write(const char* p, int n) { if (!m_pBuf || fail() || m_pBuf->write(p, n) != n) m_nState |= badbit; return *this; }
    ostream& write(const unsigned char* p, int n) { return write((const char*)p, n); }
    ostream& put(char c) { return write(&c, 1); }
    ostream& flush() { if (m_pBuf) m_pBuf->sync(); return *this; }
    ostream& seekp(long off, ios::seek_dir dir = ios::beg) { if (!fail() && m_pBuf->seek(off, dir, ios::out) < 0) m_nState |= failbit; return *this; }
    long tellp() { return fail() ? -1 : m_pBuf->seek(0, ios::cur, ios::out); }
    ostream& operator<<(const char* p) { return p ? write(p, (int)strlen(p)) : *this; }
    ostream& operator<<(char c) { return put(c); }
    ostream& operator<<(unsigned char c) { return put((char)c); }
    ostream& operator<<(int v) { return fmt_("%ld", (long)v); }
    ostream& operator<<(short v) { return fmt_("%ld", (long)v); }
    ostream& operator<<(long v) { return fmt_("%ld", v); }
    ostream& operator<<(unsigned int v) { return fmt_("%lu", (long)v); }
    ostream& operator<<(unsigned short v) { return fmt_("%lu", (long)v); }
    ostream& operator<<(unsigned long v) { return fmt_("%lu", (long)v); }
    ostream& operator<<(double v)
    {
        char b[400], f[16];
        sprintf(f, "%%%s.%d%c", (m_nFlags & showpoint) ? "#" : "", m_nPrecision,
                (m_nFlags & fixed) ? 'f' : (m_nFlags & scientific) ? 'e' : 'g');
        sprintf(b, f, v);
        return *this << (const char*)b;
    }
    ostream& operator<<(float v) { return *this << (double)v; }
    ostream& operator<<(ostream& (*fn)(ostream&)) { return fn(*this); }
private:
    ostream& fmt_(const char* f, long v) { char b[32]; sprintf(b, f, v); return *this << (const char*)b; }
};

inline ostream& endl(ostream& o) { o.put('\n'); return o.flush(); }
inline ostream& ends(ostream& o) { return o.put('\0'); }
inline ostream& flush(ostream& o) { return o.flush(); }

class iostream : public istream, public ostream {
public:
    iostream() {}
    explicit iostream(streambuf* p) { setbuf_(p, false); }
    virtual ~iostream() {}
};

/* ---- memory ------------------------------------------------------------------ */

class strstreambuf : public streambuf {
public:
    explicit strstreambuf(int n = 0) : m_p(0), m_nCap(0), m_nGet(0), m_nPut(0), m_nEnd(0), m_bOwn(true), m_bFixed(false) { grow_(n > 0 ? n : 16); }
    // a buffer of the caller's: nHave bytes of it readable already
    strstreambuf(char* p, int n, int nHave) : m_p(p), m_nCap(n), m_nGet(0), m_nPut(0), m_nEnd(nHave), m_bOwn(false), m_bFixed(true) {}
    virtual ~strstreambuf() { if (m_bOwn) free(m_p); }
    virtual int read(char* p, int n)
    {
        int a = m_nEnd - m_nGet;
        if (n > a) n = a;
        if (n > 0) memcpy(p, m_p + m_nGet, n); else n = 0;
        m_nGet += n;
        return n;
    }
    virtual int write(const char* p, int n)
    {
        if (m_nPut + n > m_nCap && !m_bFixed) grow_((m_nPut + n) * 2);
        int a = m_nCap - m_nPut;
        if (n > a) n = a;
        if (n > 0) memcpy(m_p + m_nPut, p, n); else n = 0;
        m_nPut += n;
        if (m_nPut > m_nEnd) m_nEnd = m_nPut;
        return n;
    }
    virtual int peekc() { return m_nGet < m_nEnd ? (unsigned char)m_p[m_nGet] : -1; }
    virtual long seek(long off, int dir, int which)
    {
        int& pos = which == ios::out ? m_nPut : m_nGet;
        long n = off + (dir == ios::cur ? pos : dir == ios::end ? m_nEnd : 0);
        if (n < 0 || n > m_nEnd) return -1;
        return pos = (int)n;
    }
    char* str() { return m_p; }
    int   pcount() const { return m_nPut; }
private:
    void grow_(int n) { m_p = (char*)realloc(m_p, n); m_nCap = n; }
    char* m_p;
    int   m_nCap, m_nGet, m_nPut, m_nEnd;
    bool  m_bOwn, m_bFixed;
};

class istrstream : public istream {
public:
    explicit istrstream(char* p) { setbuf_(new strstreambuf(p, (int)strlen(p), (int)strlen(p)), true); }
    istrstream(char* p, int n) { if (!n) n = (int)strlen(p); setbuf_(new strstreambuf(p, n, n), true); }
};

class ostrstream : public ostream {
public:
    ostrstream() { setbuf_(new strstreambuf(), true); }
    ostrstream(char* p, int n, int = ios::out) { setbuf_(new strstreambuf(p, n, 0), true); }
    int   pcount() const { return ((strstreambuf*)m_pBuf)->pcount(); }
    char* str() { return ((strstreambuf*)m_pBuf)->str(); }
};

class strstream : public iostream {
public:
    strstream() { setbuf_(new strstreambuf(), true); }
    strstream(char* p, int n, int = ios::in | ios::out) { setbuf_(new strstreambuf(p, n, 0), true); }
    int   pcount() const { return ((strstreambuf*)m_pBuf)->pcount(); }
    char* str() { return ((strstreambuf*)m_pBuf)->str(); }
};

/* ---- files (fopen: the platform layer's, any case, either slash) ---------------- */

class filebuf : public streambuf {
public:
    filebuf() : m_pFile(0), m_nLast(0) {}
    virtual ~filebuf() { close(); }
    bool open(const char* pName, int nMode)
    {
        close();
        const char* m = (nMode & ios::app) ? "ab" : (nMode & ios::out) ? ((nMode & ios::in) ? ((nMode & ios::trunc) ? "w+b" : "r+b") : "wb") : "rb";
        m_pFile = fopen(pName, m);
        if (!m_pFile && (nMode & ios::in) && (nMode & ios::out) && !(nMode & ios::nocreate)) m_pFile = fopen(pName, "w+b");
        m_nLast = 0;
        return m_pFile != 0;
    }
    void close() { if (m_pFile) fclose(m_pFile); m_pFile = 0; }
    bool is_open() const { return m_pFile != 0; }
    virtual int read(char* p, int n) { turn_(1); return m_pFile ? (int)fread(p, 1, n, m_pFile) : 0; }
    virtual int write(const char* p, int n) { turn_(2); return m_pFile ? (int)fwrite(p, 1, n, m_pFile) : 0; }
    virtual int peekc() { turn_(1); if (!m_pFile) return -1; int c = fgetc(m_pFile); if (c != EOF) ungetc(c, m_pFile); return c == EOF ? -1 : c; }
    virtual long seek(long off, int dir, int) { return m_pFile && !fseek(m_pFile, off, dir) ? ftell(m_pFile) : -1; }
    virtual void sync() { if (m_pFile) fflush(m_pFile); }
private:
    // reading after writing (and back) needs a seek between
    void turn_(int n) { if (m_pFile && m_nLast && m_nLast != n) fseek(m_pFile, 0, SEEK_CUR); m_nLast = n; }
    FILE* m_pFile;
    int   m_nLast;
};

#define NOLF_FILESTREAM(cls, base, defmode, addmode)                                                        \
class cls : public base {                                                                                  \
public:                                                                                                    \
    cls() { setbuf_(new filebuf, true); }                                                                  \
    cls(const char* pName, int nMode = defmode) { setbuf_(new filebuf, true); open(pName, nMode); }        \
    void open(const char* pName, int nMode = defmode) { if (((filebuf*)m_pBuf)->open(pName, nMode | addmode)) clear(); else m_nState |= failbit; } \
    void close() { ((filebuf*)m_pBuf)->close(); }                                                          \
    int  is_open() const { return ((filebuf*)m_pBuf)->is_open(); }                                         \
};
NOLF_FILESTREAM(ifstream, istream, ios::in, ios::in)
NOLF_FILESTREAM(ofstream, ostream, ios::out, ios::out)
NOLF_FILESTREAM(fstream, iostream, ios::in | ios::out, 0)
#undef NOLF_FILESTREAM

#endif

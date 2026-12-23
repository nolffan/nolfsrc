// dmusic.cpp -- DirectMusic, as much of it as the engine calls
// (src/engine/lithtech/clientmusic.cpp, dmextra.cpp, dmloader.cpp), over the
// platform layer's music player (plat/nolfplat_music.cpp).
//
// It is with the engine's code, not the platform layer's, because these are
// objects the engine calls methods of, at DirectMusic's vtable slots; the
// player knows them by numbers. The slots are dmusici.h's; those the engine
// does not call are _s<n> here. The engine's own loader (CDMLoader) reads
// the files, asks for an object of the class it wants and hands it the
// stream.

#include <string.h>

#include "../plat/nolfplat_music.h"

typedef unsigned int   uint32;
typedef unsigned short uint16;
typedef unsigned char  uint8;

struct DMGUID { uint32 m_Data[4]; };
inline bool operator==(const DMGUID& a, const DMGUID& b) { return !memcmp(&a, &b, sizeof(a)); }

extern const DMGUID CLSID_DirectMusicPerformance, CLSID_DirectMusicSegment, CLSID_DirectMusicStyle,
    CLSID_DirectMusicCollection;
extern const DMGUID IID_IDirectMusicObject, IID_IDirectMusicGetLoader, IID_IKsControl;
extern const DMGUID GUID_PerfMasterVolume, GUID_NOTIFICATION_SEGMENT, GUID_DMUS_PROP_Effects, GUID_DMUS_PROP_WavesReverb;
extern "C" const DMGUID IID_IPersistStream;

struct DMCRITICAL_SECTION { uint8 m_Data[24]; };
extern "C" {
void __stdcall InitializeCriticalSection(void*);
void __stdcall EnterCriticalSection(void*);
void __stdcall LeaveCriticalSection(void*);
}

#define DM_S_OK                 0
#define DM_S_FALSE              1
#define DM_E_FAIL               ((long)0x80004005)
#define DM_E_NOINTERFACE        ((long)0x80004002)
#define DM_E_CLASSNOTREG        ((long)0x80040154)
#define DM_E_NOTFOUND           ((long)0x88781161)      // DMUS_E_NOT_FOUND

static DMCRITICAL_SECTION s_CS;             // over the reference counts and lists here
static int                s_bCS;
struct Lock {
    Lock() { EnterCriticalSection(&s_CS); }
    ~Lock() { LeaveCriticalSection(&s_CS); }
};

// ---- the interfaces ------------------------------------------------------------------------------

struct IBase {
    virtual long __stdcall QueryInterface(const DMGUID& riid, void** ppv) = 0;
    virtual uint32 __stdcall AddRef() = 0;
    virtual uint32 __stdcall Release() = 0;
};
#define SLOT(n) virtual long __stdcall _s##n() { return DM_E_FAIL; }

struct OBJECTDESC {                         // DMUS_OBJECTDESC, as in dmextra.cpp
    uint32 dwSize, dwValidData;
    DMGUID guidObject, guidClass;
    uint32 ftDate[2], vVersion[2];
    uint16 wszName[64], wszCategory[64], wszFileName[260];
    uint32 llMemLength[2];
    uint8* pbMemData;
    void*  pStream;
};
struct LARGE { uint32 LowPart; int HighPart; };

struct IStreamView : IBase {
    virtual long __stdcall Read(void* pv, uint32 cb, uint32* pcbRead) = 0;
    virtual long __stdcall Write(const void* pv, uint32 cb, uint32* pcbWritten) = 0;
    virtual long __stdcall Seek(LARGE dlibMove, uint32 dwOrigin, LARGE* plibNewPosition) = 0;
};
struct ILoaderView : IBase {
    virtual long __stdcall GetObject(OBJECTDESC* pDesc, const DMGUID& riid, void** ppv) = 0;
};
struct IGetLoaderView : IBase {
    virtual long __stdcall GetLoader(ILoaderView** ppLoader) = 0;
};
struct IObject : IBase {
    virtual long __stdcall GetDescriptor(OBJECTDESC* pDesc) = 0;
    virtual long __stdcall SetDescriptor(OBJECTDESC* pDesc) = 0;
    virtual long __stdcall ParseDescriptor(void* pStream, OBJECTDESC* pDesc) = 0;
};
struct IPersist : IBase {
    virtual long __stdcall GetClassID(DMGUID* pClassID) = 0;
    virtual long __stdcall IsDirty() = 0;
    virtual long __stdcall Load(IStreamView* pStream) = 0;
    virtual long __stdcall Save(void* pStream, int fClearDirty) = 0;
    virtual long __stdcall GetSizeMax(LARGE* pcbSize) = 0;
};

// ---- what comes from files: collections, styles, segments ----------------------------------------------

// Where the references to other files are in one of these: LIST DMRF, with
// the file's name in 'file' and its class in 'refh'.
#define FOURCC(a, b, c, d) ((uint32)(a) | (uint32)(b) << 8 | (uint32)(c) << 16 | (uint32)(d) << 24)

class CFile;
struct Ref {
    const uint8* pName;                     // NULL when there is none
    uint32       nName;
    DMGUID       guidClass;
};

static uint32 U32(const uint8* p)
{
    uint32 n;
    memcpy(&n, p, 4);
    return n;
}

static int FindRefs(const uint8* p, uint32 n, Ref* pRefs, int nAt)
{
    for (uint32 at = 0; at + 8 <= n;)
    {
        uint32 id = U32(p + at), nAll = U32(p + at + 4), nHave = nAll;
        if (nHave > n - at - 8)
            nHave = n - at - 8;
        if ((id == FOURCC('L', 'I', 'S', 'T') || id == FOURCC('R', 'I', 'F', 'F')) && nHave >= 4)
        {
            const uint8* q = p + at + 12;
            if (U32(p + at + 8) == FOURCC('D', 'M', 'R', 'F'))
            {
                if (pRefs)
                {
                    memset(&pRefs[nAt], 0, sizeof(Ref));
                    for (uint32 k = 0; k + 8 <= nHave - 4;)
                    {
                        uint32 m = U32(q + k + 4);
                        if (m > nHave - 4 - k - 8)
                            break;
                        if (U32(q + k) == FOURCC('f', 'i', 'l', 'e'))
                        {
                            pRefs[nAt].pName = q + k + 8;
                            pRefs[nAt].nName = m / 2;
                        }
                        else if (U32(q + k) == FOURCC('r', 'e', 'f', 'h') && m >= 16)
                            memcpy(&pRefs[nAt].guidClass, q + k + 8, 16);
                        k += 8 + m + (m & 1);
                    }
                }
                nAt++;
            }
            else
                nAt = FindRefs(q, nHave - 4, pRefs, nAt);
        }
        if (nAll > n)
            break;
        at += 8 + nAll + (nAll & 1);
    }
    return nAt;
}

class CFile : public IObject, public IPersist
{
public:
    CFile(int nKind, const DMGUID& rguidClass) : m_nRefs(1), m_nID(0), m_nKind(nKind), m_guidClass(rguidClass), m_ppUses(0), m_nUses(0)
    {
        m_wzName[0] = 0;
        Lock lock;
        m_pNext = s_pFirst;
        s_pFirst = this;
    }
    virtual ~CFile()
    {
        for (int i = 0; i < m_nUses; i++)
            m_ppUses[i]->AddRefOrRelease(-1);
        delete[] m_ppUses;
        if (m_nID)
            mus_Free(m_nID);
    }
    virtual void* Main() = 0;               // the interface of its own kind

    long Query(const DMGUID& riid, void** ppv)
    {
        if (riid == IID_IPersistStream)
            *ppv = static_cast<IPersist*>(this);
        else if (riid == IID_IDirectMusicObject)
            *ppv = static_cast<IObject*>(this);
        else
            *ppv = Main();
        AddRefOrRelease(1);
        return DM_S_OK;
    }
    uint32 AddRefOrRelease(int n)
    {
        uint32 nLeft;
        {
            Lock lock;
            nLeft = m_nRefs += n;
            if (!nLeft)
                for (CFile** pp = &s_pFirst; *pp; pp = &(*pp)->m_pNext)
                    if (*pp == this)
                    {
                        *pp = m_pNext;
                        break;
                    }
        }
        if (!nLeft)
            delete this;
        return nLeft;
    }

    // Nothing is said of the object, so the engine's loader keeps none of
    // them for good: Find() is what shares them while they are in use.
    virtual long __stdcall GetDescriptor(OBJECTDESC* pDesc) { return DM_S_OK; }
    virtual long __stdcall SetDescriptor(OBJECTDESC*) { return DM_E_FAIL; }
    virtual long __stdcall ParseDescriptor(void*, OBJECTDESC*) { return DM_E_FAIL; }
    virtual long __stdcall GetClassID(DMGUID* pClassID) { *pClassID = m_guidClass; return DM_S_OK; }
    virtual long __stdcall IsDirty() { return DM_S_FALSE; }
    virtual long __stdcall Save(void*, int) { return DM_E_FAIL; }
    virtual long __stdcall GetSizeMax(LARGE*) { return DM_E_FAIL; }
    virtual long __stdcall Load(IStreamView* pStream);

    // One that is loaded already
    static CFile* Find(const DMGUID& rguidClass, const uint16* pName)
    {
        Lock lock;
        for (CFile* p = s_pFirst; p; p = p->m_pNext)
            if (p->m_nID && p->m_guidClass == rguidClass && p->m_wzName[0] && SameName(p->m_wzName, pName))
            {
                p->m_nRefs++;
                return p;
            }
        return 0;
    }
    static bool SameName(const uint16* a, const uint16* b)
    {
        for (;; a++, b++)
        {
            uint16 x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
            if (x != y)
                return false;
            if (!x)
                return true;
        }
    }

    int           m_nRefs, m_nID, m_nKind;
    DMGUID        m_guidClass;
    uint16        m_wzName[260];            // when another file's reference named it
    CFile**       m_ppUses;                 // what it refers to
    int           m_nUses;
    CFile*        m_pNext;
    static CFile* s_pFirst;
};
CFile* CFile::s_pFirst;

long CFile::Load(IStreamView* pStream)
{
    LARGE at, size;
    at.LowPart = 0;
    at.HighPart = 0;
    if (pStream->Seek(at, 2, &size) < 0 || pStream->Seek(at, 0, 0) < 0 || !size.LowPart)
        return DM_E_FAIL;
    uint32 nBytes = size.LowPart, nRead = 0;
    uint8* pData = new uint8[nBytes];
    if (!pData)
        return DM_E_FAIL;
    if (pStream->Read(pData, nBytes, &nRead) < 0 || nRead != nBytes)
    {
        delete[] pData;
        return DM_E_FAIL;
    }

    int nRefs = m_nKind == MUS_COLLECTION ? 0 : FindRefs(pData, nBytes, 0, 0);
    int* pIDs = 0;
    if (nRefs)
    {
        Ref* pRefs = new Ref[nRefs];
        FindRefs(pData, nBytes, pRefs, 0);
        pIDs = new int[nRefs];
        m_ppUses = new CFile*[nRefs];

        IGetLoaderView* pGet = 0;
        ILoaderView*    pLoader = 0;
        if (pStream->QueryInterface(IID_IDirectMusicGetLoader, (void**)&pGet) >= 0 && pGet)
        {
            if (pGet->GetLoader(&pLoader) < 0)
                pLoader = 0;
            pGet->Release();
        }
        for (int i = 0; i < nRefs; i++)
        {
            pIDs[i] = 0;
            if (!pRefs[i].pName || !pRefs[i].nName || pRefs[i].nName > 260)
                continue;
            OBJECTDESC* pDesc = new OBJECTDESC;
            memset(pDesc, 0, sizeof(*pDesc));
            pDesc->dwSize = sizeof(*pDesc);
            pDesc->dwValidData = 0x12;      // its class and file name
            pDesc->guidClass = pRefs[i].guidClass;
            memcpy(pDesc->wszFileName, pRefs[i].pName, pRefs[i].nName * 2);
            pDesc->wszFileName[259] = 0;

            CFile* pUse = Find(pDesc->guidClass, pDesc->wszFileName);
            if (!pUse && pLoader)
            {
                IObject* pObject = 0;
                if (pLoader->GetObject(pDesc, IID_IDirectMusicObject, (void**)&pObject) >= 0 && pObject)
                {
                    pUse = static_cast<CFile*>(pObject);
                    memcpy(pUse->m_wzName, pDesc->wszFileName, sizeof(pUse->m_wzName));
                }
            }
            if (pUse)
            {
                pIDs[i] = pUse->m_nID;
                m_ppUses[m_nUses++] = pUse;
            }
            delete pDesc;
        }
        if (pLoader)
            pLoader->Release();
        delete[] pRefs;
    }
    m_nID = mus_Load(m_nKind, pData, nBytes, pIDs, nRefs);
    delete[] pIDs;
    delete[] pData;
    return m_nID ? DM_S_OK : DM_E_FAIL;
}

#define COUNTED                                                                                         \
    virtual long __stdcall QueryInterface(const DMGUID& riid, void** ppv) { return Query(riid, ppv); }  \
    virtual uint32 __stdcall AddRef() { return AddRefOrRelease(1); }                                    \
    virtual uint32 __stdcall Release() { return AddRefOrRelease(-1); }

struct ICollectionSlots : IBase { SLOT(3) SLOT(4) };
class CCollection : public ICollectionSlots, public CFile
{
public:
    CCollection() : CFile(MUS_COLLECTION, CLSID_DirectMusicCollection) {}
    virtual void* Main() { return static_cast<ICollectionSlots*>(this); }
    COUNTED
};

struct ISegmentSlots : IBase {
    SLOT(3) SLOT(4) SLOT(5) SLOT(6) SLOT(7) SLOT(8) SLOT(9) SLOT(10) SLOT(11) SLOT(12) SLOT(13) SLOT(14)
    SLOT(15) SLOT(16) SLOT(17) SLOT(18)
    virtual long __stdcall SetParam(const DMGUID& rguidType, uint32 dwGroupBits, uint32 dwIndex, uint32 mtTime, void* pParam) = 0;
    SLOT(20) SLOT(21) SLOT(22) SLOT(23) SLOT(24) SLOT(25) SLOT(26) SLOT(27)
};
class CSegment : public ISegmentSlots, public CFile
{
public:
    CSegment(int nID = 0) : CFile(MUS_SEGMENT, CLSID_DirectMusicSegment) { m_nID = nID; }
    virtual void* Main() { return static_cast<ISegmentSlots*>(this); }
    COUNTED
    // (GUID_Download is the only one: the instruments are here already)
    virtual long __stdcall SetParam(const DMGUID&, uint32, uint32, uint32, void*) { return DM_S_OK; }
};

struct IPerformanceSlots;
class CBand : public IBase
{
public:
    CBand(int nID) : m_nRefs(1), m_nID(nID) {}
    ~CBand() { mus_Free(m_nID); }
    virtual long __stdcall QueryInterface(const DMGUID&, void** ppv) { *ppv = this; AddRef(); return DM_S_OK; }
    virtual uint32 __stdcall AddRef() { return ++m_nRefs; }
    virtual uint32 __stdcall Release()
    {
        uint32 n = --m_nRefs;
        if (!n)
            delete this;
        return n;
    }
    virtual long __stdcall CreateSegment(ISegmentSlots** ppSegment)
    {
        int nID = mus_BandSegment(m_nID);
        *ppSegment = nID ? static_cast<ISegmentSlots*>(new CSegment(nID)) : 0;
        return nID ? DM_S_OK : DM_E_FAIL;
    }
    virtual long __stdcall Download(void*) { return DM_S_OK; }
    virtual long __stdcall Unload(void*) { return DM_S_OK; }

    int m_nRefs, m_nID;
};

struct IStyleSlots : IBase {
    virtual long __stdcall GetBand(uint16* pwszName, CBand** ppBand) = 0;                   // 3
    SLOT(4) SLOT(5) SLOT(6)
    virtual long __stdcall GetMotif(uint16* pwszName, ISegmentSlots** ppSegment) = 0;       // 7
    SLOT(8) SLOT(9) SLOT(10) SLOT(11) SLOT(12) SLOT(13)
};
class CStyle : public IStyleSlots, public CFile
{
public:
    CStyle() : CFile(MUS_STYLE, CLSID_DirectMusicStyle) {}
    virtual void* Main() { return static_cast<IStyleSlots*>(this); }
    COUNTED
    // (S_FALSE and nothing when there is none of that name)
    virtual long __stdcall GetBand(uint16* pwszName, CBand** ppBand)
    {
        int nID = mus_StyleBand(m_nID, pwszName);
        *ppBand = nID ? new CBand(nID) : 0;
        return nID ? DM_S_OK : DM_E_FAIL;
    }
    virtual long __stdcall GetMotif(uint16* pwszName, ISegmentSlots** ppSegment)
    {
        int nID = mus_StyleMotif(m_nID, pwszName);
        *ppSegment = nID ? static_cast<ISegmentSlots*>(new CSegment(nID)) : 0;
        return nID ? DM_S_OK : DM_S_FALSE;
    }
};

// ---- the performance ---------------------------------------------------------------------------------------

class CSegState : public IBase              // one playing of a segment
{
public:
    CSegState(int nID, CSegment* pSegment) : m_nRefs(1), m_nID(nID), m_pSegment(pSegment) { pSegment->AddRef(); }
    ~CSegState() { m_pSegment->Release(); }
    virtual long __stdcall QueryInterface(const DMGUID&, void** ppv) { *ppv = this; AddRef(); return DM_S_OK; }
    virtual uint32 __stdcall AddRef() { Lock lock; return ++m_nRefs; }
    virtual uint32 __stdcall Release()
    {
        uint32 n;
        {
            Lock lock;
            n = --m_nRefs;
        }
        if (!n)
            delete this;
        return n;
    }
    virtual long __stdcall GetRepeats(uint32* pdwRepeats) { *pdwRepeats = 0; return DM_S_OK; }
    // (the engine's one caller does not release it, nor use it)
    virtual long __stdcall GetSegment(void** ppSegment) { *ppSegment = static_cast<ISegmentSlots*>(m_pSegment); return DM_S_OK; }
    virtual long __stdcall GetStartTime(uint32*) { return DM_E_FAIL; }
    virtual long __stdcall GetSeek(uint32*) { return DM_E_FAIL; }
    virtual long __stdcall GetStartPoint(uint32*) { return DM_E_FAIL; }

    int        m_nRefs, m_nID;
    CSegment*  m_pSegment;
    CSegState* m_pNext;
};

struct NOTIFICATION {                       // DMUS_NOTIFICATION_PMSG, as in clientmusic.h
    uint32     dwSize, m_pad_04;
    __int64    rtTime;
    uint32     mtTime, dwFlags, dwPChannel, dwVirtualTrackID;
    void*      pTool;
    void*      pGraph;
    uint32     dwType, dwVoiceID, dwGroupID;
    CSegState* punkUser;
    DMGUID     guidNotificationType;
    uint32     dwNotificationOption, dwField1, dwField2;
    uint32     m_pad_54;
};

struct REVERBPARAMS { float fInGain, fReverbMix, fReverbTime, fHighFreqRTRatio; };

struct KSPROPERTY { DMGUID Set; uint32 Id, Flags; };

static uint32       s_nEffects;
static REVERBPARAMS s_Reverb = { 0, -10, 1000, 0.001f };

static void SetReverb()
{
    mus_SetReverb(s_nEffects & 1, s_Reverb.fInGain, s_Reverb.fReverbMix, s_Reverb.fReverbTime, s_Reverb.fHighFreqRTRatio);
}

#define SINGLE                                                                                          \
    virtual long __stdcall QueryInterface(const DMGUID&, void** ppv) { *ppv = this; return DM_S_OK; }   \
    virtual uint32 __stdcall AddRef() { return 1; }                                                     \
    virtual uint32 __stdcall Release() { return 1; }

class CKsControl : public IBase
{
public:
    SINGLE
    virtual long __stdcall KsProperty(KSPROPERTY* pProperty, uint32, void* pData, uint32 nData, uint32* pnReturned)
    {
        void*  p = 0;
        uint32 n = 0;
        if (pProperty->Set == GUID_DMUS_PROP_WavesReverb)
            p = &s_Reverb, n = sizeof(s_Reverb);
        else if (pProperty->Set == GUID_DMUS_PROP_Effects)
            p = &s_nEffects, n = sizeof(s_nEffects);
        if (!p || nData < n)
            return DM_E_FAIL;
        if (pProperty->Flags & 1)           // KSPROPERTY_TYPE_GET
        {
            memcpy(pData, p, n);
            if (pnReturned)
                *pnReturned = n;
        }
        else
        {
            memcpy(p, pData, n);
            SetReverb();
        }
        return DM_S_OK;
    }
};
static CKsControl s_KsControl;

struct IPortSlots : IBase {
    SLOT(3) SLOT(4) SLOT(5) SLOT(6) SLOT(7) SLOT(8) SLOT(9) SLOT(10) SLOT(11) SLOT(12) SLOT(13) SLOT(14)
    virtual long __stdcall Activate(int) { return DM_S_OK; }                                // 15
    SLOT(16) SLOT(17) SLOT(18)
};
class CPort : public IPortSlots
{
public:
    virtual long __stdcall QueryInterface(const DMGUID& riid, void** ppv)
    {
        *ppv = 0;
        if (!(riid == IID_IKsControl))
            return DM_E_NOINTERFACE;
        *ppv = &s_KsControl;
        return DM_S_OK;
    }
    virtual uint32 __stdcall AddRef() { return 1; }
    virtual uint32 __stdcall Release() { return 1; }
};
static CPort s_Port;

struct IDirectMusicSlots : IBase {
    SLOT(3) SLOT(4)
    virtual long __stdcall CreatePort(const DMGUID&, void*, IPortSlots** ppPort, void*) { *ppPort = &s_Port; return DM_S_OK; }  // 5
    SLOT(6) SLOT(7) SLOT(8) SLOT(9) SLOT(10)
    virtual long __stdcall SetDirectSound(void*, void*) { return DM_S_OK; }                 // 11
    SLOT(12)
};
class CDirectMusic : public IDirectMusicSlots
{
public:
    SINGLE
};
static CDirectMusic s_DirectMusic;

struct IPerformanceSlots : IBase {
    virtual long __stdcall Init(IDirectMusicSlots** ppDirectMusic, void* pDirectSound, void* hWnd) = 0;         // 3
    virtual long __stdcall PlaySegment(void* pSegment, uint32 dwFlags, __int64 i64StartTime, CSegState** ppSegState) = 0;
    virtual long __stdcall Stop(void* pSegment, CSegState* pSegState, uint32 mtTime, uint32 dwFlags) = 0;       // 5
    SLOT(6) SLOT(7) SLOT(8) SLOT(9) SLOT(10) SLOT(11) SLOT(12) SLOT(13)
    virtual long __stdcall IsPlaying(void* pSegment, CSegState* pSegState) = 0;                                 // 14
    SLOT(15) SLOT(16)
    virtual long __stdcall FreePMsg(NOTIFICATION* pMsg) = 0;                                                    // 17
    SLOT(18) SLOT(19)
    virtual long __stdcall SetNotificationHandle(void* hNotification, __int64 rtMinimum) = 0;                   // 20
    virtual long __stdcall GetNotificationPMsg(NOTIFICATION** ppMsg) = 0;                                       // 21
    virtual long __stdcall AddNotificationType(const DMGUID& rguidNotificationType) = 0;                        // 22
    SLOT(23)
    virtual long __stdcall AddPort(void* pPort) = 0;                                                            // 24
    virtual long __stdcall RemovePort(void* pPort) = 0;                                                         // 25
    virtual long __stdcall AssignPChannelBlock(uint32 dwBlockNum, void* pPort, uint32 dwGroup) = 0;             // 26
    SLOT(27) SLOT(28) SLOT(29) SLOT(30) SLOT(31) SLOT(32) SLOT(33)
    virtual long __stdcall SetGlobalParam(const DMGUID& rguidType, void* pParam, uint32 dwSize) = 0;            // 34
    SLOT(35) SLOT(36) SLOT(37)
    virtual long __stdcall CloseDown() = 0;                                                                     // 38
};

class CPerformance : public IPerformanceSlots
{
public:
    CPerformance() : m_pStates(0) {}
    SINGLE

    virtual long __stdcall Init(IDirectMusicSlots** ppDirectMusic, void*, void*)
    {
        if (ppDirectMusic && !*ppDirectMusic)
            *ppDirectMusic = &s_DirectMusic;
        return DM_S_OK;
    }
    virtual long __stdcall PlaySegment(void* pSegment, uint32 dwFlags, __int64, CSegState** ppSegState)
    {
        CSegment* pSeg = static_cast<CSegment*>((ISegmentSlots*)pSegment);
        if (ppSegState)
            *ppSegState = 0;
        if (!pSeg)
            return DM_E_FAIL;
        Lock lock;                          // (what it says of the segment waits for the state)
        int nID = mus_Play(pSeg->m_nID, dwFlags);
        if (!nID)
            return DM_E_FAIL;
        CSegState* pState = new CSegState(nID, pSeg);
        pState->m_pNext = m_pStates;
        m_pStates = pState;
        if (ppSegState)
        {
            pState->AddRef();
            *ppSegState = pState;
        }
        return DM_S_OK;
    }
    virtual long __stdcall Stop(void* pSegment, CSegState* pSegState, uint32, uint32 dwFlags)
    {
        mus_Stop(pSegment ? static_cast<CSegment*>((ISegmentSlots*)pSegment)->m_nID : 0, pSegState ? pSegState->m_nID : 0, dwFlags);
        return DM_S_OK;
    }
    virtual long __stdcall IsPlaying(void* pSegment, CSegState* pSegState)
    {
        return mus_IsPlaying(pSegment ? static_cast<CSegment*>((ISegmentSlots*)pSegment)->m_nID : 0, pSegState ? pSegState->m_nID : 0)
            ? DM_S_OK : DM_S_FALSE;
    }
    virtual long __stdcall GetNotificationPMsg(NOTIFICATION** ppMsg)
    {
        for (;;)
        {
            CSegState* pState = 0;
            int        nState = 0, nWhat;
            {
                Lock lock;
                nWhat = mus_Notification(&nState);
                if (!nWhat)
                    return DM_S_FALSE;
                for (CSegState** pp = &m_pStates; *pp; pp = &(*pp)->m_pNext)
                    if ((*pp)->m_nID == nState)
                    {
                        pState = *pp;
                        if (nWhat == MUS_ALMOSTEND)
                            pState->AddRef();
                        else
                            *pp = pState->m_pNext;      // it is over: the list's hold on it goes with the message
                        break;
                    }
            }
            if (!pState)
                continue;
            if (nWhat == MUS_ABORT)         // (nothing the engine asks about)
            {
                pState->Release();
                continue;
            }
            NOTIFICATION* pMsg = new NOTIFICATION;
            memset(pMsg, 0, sizeof(*pMsg));
            pMsg->dwSize = sizeof(*pMsg);
            pMsg->punkUser = pState;
            pMsg->guidNotificationType = GUID_NOTIFICATION_SEGMENT;
            pMsg->dwNotificationOption = nWhat;
            *ppMsg = pMsg;
            return DM_S_OK;
        }
    }
    virtual long __stdcall FreePMsg(NOTIFICATION* pMsg)
    {
        if (pMsg->punkUser)
            pMsg->punkUser->Release();
        delete pMsg;
        return DM_S_OK;
    }
    // (the engine's thread looks every tenth of a second anyway)
    virtual long __stdcall SetNotificationHandle(void*, __int64) { return DM_S_OK; }
    virtual long __stdcall AddNotificationType(const DMGUID&) { return DM_S_OK; }
    virtual long __stdcall AddPort(void*) { return DM_S_OK; }
    virtual long __stdcall RemovePort(void*) { return DM_S_OK; }
    virtual long __stdcall AssignPChannelBlock(uint32, void*, uint32) { return DM_S_OK; }
    virtual long __stdcall SetGlobalParam(const DMGUID& rguidType, void* pParam, uint32 dwSize)
    {
        if (!(rguidType == GUID_PerfMasterVolume) || dwSize < 4)
            return DM_E_FAIL;
        mus_SetVolume(*(int*)pParam);
        return DM_S_OK;
    }
    virtual long __stdcall CloseDown()
    {
        mus_Stop(0, 0, 0);
        return DM_S_OK;
    }

    CSegState* m_pStates;                   // what was played and is not known to be over
};
static CPerformance* s_pPerformance;

// ---- CoCreateInstance, for the engine (dmextra.cpp) ---------------------------------------------------------

extern "C" long __stdcall dm_CoCreateInstance(const DMGUID& rclsid, void*, uint32, const DMGUID& riid, void** ppv)
{
    if (!s_bCS)
    {
        InitializeCriticalSection(&s_CS);
        s_bCS = 1;
    }
    *ppv = 0;
    if (rclsid == CLSID_DirectMusicPerformance)
    {
        if (!s_pPerformance)
            s_pPerformance = new CPerformance;
        *ppv = static_cast<IPerformanceSlots*>(s_pPerformance);
        return DM_S_OK;
    }
    CFile* p = rclsid == CLSID_DirectMusicSegment ? static_cast<CFile*>(new CSegment)
        : rclsid == CLSID_DirectMusicStyle        ? static_cast<CFile*>(new CStyle)
        : rclsid == CLSID_DirectMusicCollection   ? static_cast<CFile*>(new CCollection) : 0;
    if (!p)
        return DM_E_CLASSNOTREG;
    long hr = p->Query(riid, ppv);
    p->AddRefOrRelease(-1);
    return hr;
}

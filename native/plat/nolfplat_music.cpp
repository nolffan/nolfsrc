// nolfplat_music.cpp -- the game's music, without DirectMusic.
//
// The music is DirectMusic's kind: not recordings but segments (a few bars:
// which style, at which groove level, in what key, on which instruments),
// styles (patterns for each groove level, each part of them in up to 32
// variations to choose from) and DLS collections (the instruments: samples
// and how to play them). The engine plays segment after segment as the
// action asks (src/engine/lithtech/clientmusic.cpp); this composes and plays
// what each of them says. File formats: the DirectX SDK's dmusicf.h
// structures and the DLS Level 1 specification.
//
// Time is DirectMusic's music time, 768 ticks to a quarter note.
//
//   collections   LoadCollection, Voice   (samples, envelopes, the mix)
//   styles        LoadStyle, Compose      (a pattern's notes for one playing)
//   segments      LoadSegment, State      (one playing of a segment)
//   the queue     mus_Play, mus_Stop, Advance
//
// Differences from Microsoft's: chords' inversions, embellishments, sequence
// tracks and pattern lengths' effect on the choice of a pattern are left out
// (the game's files have none), and the reverb is this file's own.

#ifndef NOLF_MUSICTEST
#include "nolfplat.h"
#endif
#include "nolfplat_music.h"

#include <algorithm>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory>
#include <map>
#include <mutex>
#include <deque>
#include <string>
#include <vector>

typedef std::u16string WStr;
static const int PPQ = 768;
static const int LOOKAHEAD = PPQ * 2;       // how far ahead a pattern is composed
static const double PREPARE = 1.0;          // seconds before its end a segment says so
static const int MAXVOICES = 96;
static const int BLOCK = 128;               // frames worked out at a time
static const float PI = 3.14159265f;

enum {
    SEGF_SECONDARY = 0x80, SEGF_QUEUE = 0x100, SEGF_CONTROL = 0x200,
    SEGF_GRID = 0x800, SEGF_BEAT = 0x1000, SEGF_MEASURE = 0x2000, SEGF_DEFAULT = 0x4000,
};

// ---- reading files -------------------------------------------------------------------------------

// four letters as they are in a file
#define ID(s) ((uint32_t)(s)[0] | (uint32_t)(s)[1] << 8 | (uint32_t)(s)[2] << 16 | (uint32_t)(s)[3] << 24)

struct Chunk {
    uint32_t       nID, nBytes;             // of a list: its type
    const uint8_t* p;
    bool           bList;

    template<class T> T Get(size_t at) const
    {
        T v{};
        if (at + sizeof(T) <= nBytes)
            memcpy(&v, p + at, sizeof(T));
        return v;
    }
    uint32_t U32(size_t at) const { return Get<uint32_t>(at); }
    int32_t  I32(size_t at) const { return Get<int32_t>(at); }
    uint16_t U16(size_t at) const { return Get<uint16_t>(at); }
    int16_t  I16(size_t at) const { return Get<int16_t>(at); }
    uint8_t  U8(size_t at) const { return Get<uint8_t>(at); }
    // Items after a size that says how long each is
    template<class F> void Items(F f) const
    {
        uint32_t n = U32(0);
        for (size_t at = 4; n && at + n <= nBytes; at += n)
            f(Chunk{ nID, n, p + at, false });
    }
    template<class F> void Each(F f) const
    {
        for (size_t at = 0; at + 8 <= nBytes;)
        {
            Chunk    c{ U32(at), U32(at + 4), p + at + 8, false };
            uint32_t nAll = c.nBytes;
            if (c.nBytes > nBytes - at - 8)
                c.nBytes = (uint32_t)(nBytes - at - 8);
            if ((c.nID == ID("RIFF") || c.nID == ID("LIST")) && c.nBytes >= 4)
                c = Chunk{ c.U32(0), c.nBytes - 4, c.p + 4, true };
            f(c);
            if (nAll > nBytes)
                break;
            at += 8 + (size_t)nAll + (nAll & 1);
        }
    }
    WStr Text() const
    {
        WStr s;
        for (size_t i = 0; i + 2 <= nBytes && U16(i); i += 2)
            s += (char16_t)U16(i);
        return s;
    }
};
static WStr NameOf(const Chunk& list)       // of a UNFO list
{
    WStr s;
    list.Each([&](const Chunk& c) { if (c.nID == ID("UNAM")) s = c.Text(); });
    return s;
}

static bool SameName(const WStr& a, const WStr& b)
{
    auto low = [](char16_t c) { return c >= 'A' && c <= 'Z' ? char16_t(c + 32) : c; };
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](char16_t x, char16_t y) { return low(x) == low(y); });
}

struct Object {
    int nID = 0;
    virtual ~Object() {}
};
typedef std::shared_ptr<Object> ObjectPtr;

struct Refs {
    std::vector<ObjectPtr> list;
    size_t                 nNext = 0;
    ObjectPtr Take() { return nNext < list.size() ? list[nNext++] : nullptr; }
};

// ---- collections: the instruments --------------------------------------------------------------------

struct Wave {
    std::vector<float> data;
    float              fRate = 22050;
    // the sample's own (wsmp); a region may have others
};

struct Tuning {
    bool    bSet = false;
    int     nUnity = 60;
    float   fCents = 0, fGain = 1;
    int64_t nLoopStart = 0, nLoop = 0;      // 0: it does not loop

    void Read(const Chunk& c)
    {
        bSet = true;
        nUnity = c.U16(4);
        fCents = c.I16(6);
        fGain = powf(10, std::min(0, c.I32(8)) / 655360.0f / 20);
        if (c.U32(16) && c.nBytes >= c.U32(0) + 16)
        {
            nLoopStart = c.U32(c.U32(0) + 8);
            nLoop = c.U32(c.U32(0) + 12);
        }
    }
};

static float Seconds(float fTimeCents) { return fTimeCents <= -32768 ? 0 : powf(2, fTimeCents / 1200); }

struct Envelope {                           // times in time cents
    float fAttack = -32768, fDecay = -32768, fRelease = -32768;
    float fSustain = 1;
    float fDecayKey = 0, fAttackVel = 0;    // what the key and the velocity add
};

struct Articulation {
    Envelope amp, mod;
    float    fLfoHz = 5, fLfoDelay = 0.01f;
    float    fLfoGain = 0, fLfoCents = 0, fWheelGain = 0, fWheelCents = 0;   // dB and cents
    float    fModCents = 0;
    float    fPan = 0;                      // -0.5 .. 0.5

    void Read(const Chunk& c)
    {
        uint32_t at = c.U32(0);
        for (uint32_t i = 0; i < c.U32(4); i++, at += 12)
        {
            uint32_t nSrc = c.U16(at), nCtl = c.U16(at + 2), nDst = c.U16(at + 4);
            int32_t  nScale = c.I32(at + 8);
            float    f = nScale == INT32_MIN ? -32768 : nScale / 65536.0f;
            Envelope* e = nDst >= 0x300 ? &mod : &amp;
            if (nSrc == 0)
                switch (nDst)
                {
                case 0x004: fPan = f / 1000; break;
                case 0x104: fLfoHz = 440 * powf(2, (f - 6900) / 1200); break;
                case 0x105: fLfoDelay = Seconds(f); break;
                case 0x206: case 0x30a: e->fAttack = f; break;
                case 0x207: case 0x30b: e->fDecay = f; break;
                case 0x209: case 0x30d: e->fRelease = f; break;
                case 0x20a: case 0x30e: e->fSustain = std::min(std::max(f / 1000, 0.0f), 1.0f); break;
                }
            else if (nSrc == 1 && nDst == 1)
                (nCtl == 0x81 ? fWheelGain : fLfoGain) = f / 10;
            else if (nSrc == 1 && nDst == 3)
                (nCtl == 0x81 ? fWheelCents : fLfoCents) = f;
            else if (nSrc == 5 && nDst == 3)
                fModCents = f;
            else if (nSrc == 3 && (nDst == 0x207 || nDst == 0x30b))
                e->fDecayKey = f;
            else if (nSrc == 2 && (nDst == 0x206 || nDst == 0x30a))
                e->fAttackVel = f;
        }
    }
};

struct Region {
    int           nKeyLow = 0, nKeyHigh = 127, nVelLow = 0, nVelHigh = 127;
    bool          bOverlaps = false;        // the same key may sound twice
    int           nGroup = 0;               // a note of it ends others of the same group
    int           nWave = -1;
    Tuning        tuning;
    int           nArt = -1;
};

struct Instrument {
    uint32_t                  nPatch;       // as in a band: the bank, the program, 0x80000000 for drums
    std::vector<Region>       regions;
    std::vector<Articulation> arts;         // the instrument's own first
};

struct Collection : Object {
    std::vector<Wave>                waves;
    std::vector<Tuning>              tunings;
    std::map<uint32_t, Instrument>   instruments;
};

static ObjectPtr LoadCollection(const Chunk& file)
{
    auto pColl = std::make_shared<Collection>();
    std::vector<uint32_t> cues;
    std::map<uint32_t, int> at;             // where in the pool each wave is

    file.Each([&](const Chunk& c) {
        if (c.nID == ID("ptbl"))
            for (uint32_t i = 0; i < c.U32(4); i++)
                cues.push_back(c.U32(c.U32(0) + i * 4));
        else if (c.nID == ID("wvpl"))
            c.Each([&](const Chunk& w) {
                Wave     wave;
                Tuning   tune;
                int      nBits = 16, nChannels = 1;
                w.Each([&](const Chunk& d) {
                    if (d.nID == ID("fmt "))
                    {
                        nChannels = std::max<int>(d.U16(2), 1);
                        wave.fRate = (float)d.U32(4);
                        nBits = d.U16(14);
                    }
                    else if (d.nID == ID("wsmp"))
                        tune.Read(d);
                    else if (d.nID == ID("data"))
                    {
                        size_t nStep = nChannels * nBits / 8;
                        for (size_t i = 0; nStep && i + nStep <= d.nBytes; i += nStep)
                            wave.data.push_back(nBits == 8 ? (d.U8(i) - 128) / 128.0f : d.I16(i) / 32768.0f);
                    }
                });
                at[(uint32_t)(w.p - 12 - c.p)] = (int)pColl->waves.size();
                pColl->waves.push_back(std::move(wave));
                pColl->tunings.push_back(tune);
            });
        else if (c.nID == ID("lins"))
            c.Each([&](const Chunk& i) {
                Instrument inst;
                inst.arts.push_back(Articulation());
                auto readarts = [&](const Chunk& l, Articulation& a) { l.Each([&](const Chunk& d) { if (d.nID == ID("art1")) a.Read(d); }); };
                i.Each([&](const Chunk& d) {
                    if (d.nID == ID("insh"))
                    {
                        uint32_t nBank = d.U32(4);
                        inst.nPatch = (nBank & 0x80000000) | (nBank & 0x7f7f) << 8 | (d.U32(8) & 0x7f);
                    }
                    else if (d.nID == ID("lart"))
                        readarts(d, inst.arts[0]);
                    else if (d.nID == ID("lrgn"))
                        d.Each([&](const Chunk& r) {
                            Region rgn;
                            r.Each([&](const Chunk& e) {
                                if (e.nID == ID("rgnh"))
                                {
                                    rgn.nKeyLow = e.U16(0);
                                    rgn.nKeyHigh = e.U16(2);
                                    rgn.nVelLow = e.U16(4);
                                    rgn.nVelHigh = e.U16(6);
                                    rgn.bOverlaps = (e.U16(8) & 1) != 0;
                                    rgn.nGroup = e.U16(10);
                                }
                                else if (e.nID == ID("wsmp"))
                                    rgn.tuning.Read(e);
                                else if (e.nID == ID("wlnk"))
                                    rgn.nWave = (int)e.U32(8);
                                else if (e.nID == ID("lart"))
                                {
                                    Articulation a;
                                    readarts(e, a);
                                    rgn.nArt = (int)inst.arts.size();
                                    inst.arts.push_back(a);
                                }
                            });
                            inst.regions.push_back(rgn);
                        });
                });
                for (Region& r : inst.regions)
                    if (r.nArt < 0)
                        r.nArt = 0;
                pColl->instruments[inst.nPatch] = std::move(inst);
            });
    });
    for (auto& i : pColl->instruments)
        for (Region& r : i.second.regions)
        {
            auto it = r.nWave >= 0 && r.nWave < (int)cues.size() ? at.find(cues[r.nWave]) : at.end();
            r.nWave = it == at.end() ? -1 : it->second;
            if (r.nWave >= 0 && !r.tuning.bSet)
                r.tuning = pColl->tunings[r.nWave];
        }
    if (pColl->instruments.empty())
        return nullptr;
    return pColl;
}

// ---- bands: which instrument plays on which channel --------------------------------------------------------

struct BandItem {
    uint32_t                    nPatch, nChannel, nFlags;
    int                         nPan, nVolume, nTranspose, nBendRange;
    std::shared_ptr<Collection> pColl;
};
struct Band : Object {
    WStr                  name;
    std::vector<BandItem> items;
};

static std::shared_ptr<Band> LoadBand(const Chunk& form, Refs& refs)
{
    auto pBand = std::make_shared<Band>();
    form.Each([&](const Chunk& c) {
        if (c.nID == ID("UNFO"))
            pBand->name = NameOf(c);
        else if (c.nID == ID("lbil"))
            c.Each([&](const Chunk& l) {
                BandItem b{};
                l.Each([&](const Chunk& d) {
                    if (d.nID == ID("bins"))
                    {
                        b.nPatch = d.U32(0);
                        b.nChannel = d.U32(24);
                        b.nFlags = d.U32(28);
                        b.nPan = d.U8(32);
                        b.nVolume = d.U8(33);
                        b.nTranspose = d.I16(34);
                        b.nBendRange = d.I16(40);
                    }
                    else if (d.nID == ID("DMRF"))
                        b.pColl = std::dynamic_pointer_cast<Collection>(refs.Take());
                });
                pBand->items.push_back(std::move(b));
            });
    });
    return pBand;
}

// ---- styles ---------------------------------------------------------------------------------------------------

struct TimeSig {
    int nBeats = 4, nBeat = 4, nGrids = 4;
    void Read(const Chunk& c, size_t at)
    {
        nBeats = std::max<int>(c.U8(at), 1);
        nBeat = c.U8(at + 1) ? c.U8(at + 1) : 256;
        nGrids = std::max<int>(c.U16(at + 2), 1);
    }
    int Beat() const { return PPQ * 4 / nBeat; }
    int Measure() const { return Beat() * nBeats; }
    int Grid(int n) const                   // when a grid position is
    {
        int nBeatNo = n >= 0 ? n / nGrids : -((-n + nGrids - 1) / nGrids);
        return nBeatNo * Beat() + (n - nBeatNo * nGrids) * Beat() / nGrids;
    }
};

struct StyleNote {
    int      nTime;
    uint32_t nVariations;
    int      nDuration, nValue, nVelocity, nTimeRange, nDurRange, nVelRange, nMode;
};
struct StyleCurve {
    int      nTime;
    uint32_t nVariations;
    int      nDuration, nReset, nStart, nEnd, nResetValue, nType, nShape, nController, nFlags;
};
struct Part {
    std::string             guid;
    TimeSig                 sig;
    uint32_t                nVariations = 0;        // those that may be chosen
    int                     nLength = 0, nMode = 0;
    std::vector<StyleNote>  notes;
    std::vector<StyleCurve> curves;
};
struct PartRef {
    std::string guid;
    int         nPart = -1;
    uint32_t    nChannel;
    int         nLock, nLevel, nRandom;
};
struct Pattern {
    WStr                 name;
    int                  nLow, nHigh, nKind, nLength;
    std::vector<PartRef> parts;
    int                  nRepeats = 0, nLoopStart = 0, nLoopEnd = 0;    // a motif's
    uint32_t             nResolution = 0;
    std::vector<int>     last;              // the variation each part played last
};
enum { PATTERN_MOTIF = 16 };

struct Style : Object {
    TimeSig                            sig;
    std::vector<Part>                  parts;
    std::vector<Pattern>               patterns;
    std::vector<std::shared_ptr<Band>> bands;
};

static ObjectPtr LoadStyle(const Chunk& form, Refs& refs)
{
    auto pStyle = std::make_shared<Style>();
    auto guid = [](const Chunk& c, size_t at) { return at + 16 <= c.nBytes ? std::string((const char*)c.p + at, 16) : std::string(); };

    form.Each([&](const Chunk& c) {
        if (c.nID == ID("styh"))
            pStyle->sig.Read(c, 0);
        else if (c.nID == ID("DMBD"))
            pStyle->bands.push_back(LoadBand(c, refs));
        else if (c.nID == ID("part"))
        {
            Part part;
            c.Each([&](const Chunk& d) {
                if (d.nID == ID("prth"))
                {
                    part.sig.Read(d, 0);
                    for (int i = 0; i < 32; i++)
                        // (which chords a variation is for: the game's are for
                        // every chord or for none)
                        if (d.U32(4 + i * 4) & 0x1fffffff)
                            part.nVariations |= 1u << i;
                    part.guid = guid(d, 132);
                    part.nLength = d.U16(148) * part.sig.Measure();
                    part.nMode = d.U8(150);
                }
                else if (d.nID == ID("note"))
                    d.Items([&](const Chunk& e) {
                        StyleNote n;
                        n.nTime = part.sig.Grid(e.I32(0)) + e.I16(12);
                        n.nVariations = e.U32(4);
                        n.nDuration = e.I32(8);
                        n.nValue = e.U16(14);
                        n.nVelocity = e.U8(16);
                        n.nTimeRange = e.U8(17);
                        n.nDurRange = e.U8(18);
                        n.nVelRange = e.U8(19);
                        n.nMode = e.U8(21) & 16 ? part.nMode : e.U8(21);
                        part.notes.push_back(n);
                    });
                else if (d.nID == ID("crve"))
                    d.Items([&](const Chunk& e) {
                        StyleCurve v;
                        v.nTime = part.sig.Grid(e.I32(0)) + e.I16(16);
                        v.nVariations = e.U32(4);
                        v.nDuration = e.I32(8);
                        v.nReset = e.I32(12);
                        v.nStart = e.I16(18);
                        v.nEnd = e.I16(20);
                        v.nResetValue = e.I16(22);
                        v.nType = e.U8(24);
                        v.nShape = e.U8(25);
                        v.nController = e.U8(26);
                        v.nFlags = e.U8(27);
                        part.curves.push_back(v);
                    });
            });
            pStyle->parts.push_back(std::move(part));
        }
        else if (c.nID == ID("pttn"))
        {
            Pattern pat{};
            c.Each([&](const Chunk& d) {
                if (d.nID == ID("ptnh"))
                {
                    TimeSig sig;
                    sig.Read(d, 0);
                    pat.nLow = d.U8(4);
                    pat.nHigh = d.U8(5);
                    pat.nKind = d.U16(6);
                    pat.nLength = std::max<int>(d.U16(8), 1) * sig.Measure();
                }
                else if (d.nID == ID("UNFO"))
                    pat.name = NameOf(d);
                else if (d.nID == ID("mtfs"))
                {
                    pat.nRepeats = d.U32(0);
                    pat.nLoopStart = d.I32(8);
                    pat.nLoopEnd = d.I32(12);
                    pat.nResolution = d.U32(16);
                }
                else if (d.nID == ID("pref"))
                    d.Each([&](const Chunk& e) {
                        if (e.nID != ID("prfc"))
                            return;
                        PartRef r;
                        r.guid = guid(e, 0);
                        r.nChannel = e.nBytes >= 28 ? e.U32(24) : e.U16(16);
                        r.nLock = e.U8(18);
                        r.nLevel = e.U8(19);
                        r.nRandom = e.U8(21);
                        pat.parts.push_back(r);
                    });
            });
            pat.last.assign(pat.parts.size(), -1);
            pStyle->patterns.push_back(std::move(pat));
        }
    });
    std::map<std::string, int> byguid;
    for (size_t i = 0; i < pStyle->parts.size(); i++)
        byguid[pStyle->parts[i].guid] = (int)i;
    for (Pattern& p : pStyle->patterns)
        for (PartRef& r : p.parts)
        {
            auto it = byguid.find(r.guid);
            r.nPart = it == byguid.end() ? -1 : it->second;
        }
    if (pStyle->patterns.empty() && pStyle->bands.empty())
        return nullptr;
    return pStyle;
}

// ---- segments ------------------------------------------------------------------------------------------------------

struct SubChord {
    uint32_t nChord = 0x91, nScale = 0xab5ab5, nLevels = 0xffffffff;
    int      nRoot = 12, nScaleRoot = 0;    // the default: C major
};
struct Chord {
    int                   nTime = 0;
    std::vector<SubChord> subs;
};
struct Command { int nTime, nGroove, nRange; };
struct Mute { int nTime; uint32_t nChannel, nTo; };
struct Tempo { int nTime; double fTempo; };
struct SigItem { int nTime; TimeSig sig; };
struct StyleAt { int nTime; std::shared_ptr<Style> pStyle; };
struct BandAt { int nTime; std::shared_ptr<Band> pBand; };
struct StyleTrack { uint32_t nGroup; std::vector<StyleAt> items; };
struct CommandTrack { uint32_t nGroup; std::vector<Command> items; };

struct Segment : Object {
    WStr                      name;
    int                       nRepeats = 0, nLength = 0;
    uint32_t                  nResolution = 0;
    std::vector<StyleTrack>   styles;
    std::vector<CommandTrack> commands;
    std::vector<Chord>        chords;
    std::vector<Mute>         mutes;
    std::vector<Tempo>        tempos;
    std::vector<SigItem>      sigs;
    std::vector<BandAt>       bands;
    int                       nMotif = -1;  // a motif: this pattern of the only style
};

static ObjectPtr LoadSegment(const Chunk& form, Refs& refs)
{
    auto pSeg = std::make_shared<Segment>();
    auto sigs = [&](const Chunk& c) {
        c.Items([&](const Chunk& e) {
            SigItem s{ e.I32(0), {} };
            s.sig.Read(e, 4);
            pSeg->sigs.push_back(s);
        });
    };
    auto track = [&](const Chunk& t) {
        uint32_t nGroup = 1;
        t.Each([&](const Chunk& c) {
            if (c.nID == ID("trkh"))
                nGroup = c.U32(20);
            else if (c.nID == ID("cmnd"))
            {
                CommandTrack l{ nGroup, {} };
                c.Items([&](const Chunk& e) {
                    if (e.U8(7) == 0)       // (a groove; the others are embellishments)
                        l.items.push_back(Command{ e.I32(0), e.U8(8), e.U8(9) });
                });
                pSeg->commands.push_back(l);
            }
            else if (c.nID == ID("tetr"))
                c.Items([&](const Chunk& e) { pSeg->tempos.push_back(Tempo{ e.I32(0), e.Get<double>(e.nBytes - 8) }); });
            else if (c.nID == ID("tims"))
                sigs(c);
            else if (c.nID == ID("TIMS"))
                c.Each([&](const Chunk& e) { if (e.nID == ID("tims")) sigs(e); });
            else if (c.nID == ID("mute"))
                c.Items([&](const Chunk& e) { pSeg->mutes.push_back(Mute{ e.I32(0), e.U32(4), e.U32(8) }); });
            else if (c.nID == ID("cord"))
                c.Each([&](const Chunk& e) {
                    if (e.nID != ID("crdb"))
                        return;
                    Chord    chord;
                    uint32_t at = 4 + e.U32(0), nSubs = e.U32(at), nSize = e.U32(at + 4);
                    chord.nTime = e.I32(4 + 32);
                    at += 8;
                    for (uint32_t i = 0; i < nSubs && nSize >= 18 && at + 18 <= e.nBytes; i++, at += nSize)
                    {
                        SubChord s;
                        s.nChord = e.U32(at);
                        s.nScale = e.U32(at + 4);
                        s.nLevels = e.U32(at + 12);
                        s.nRoot = e.U8(at + 16);
                        s.nScaleRoot = e.U8(at + 17);
                        chord.subs.push_back(s);
                    }
                    pSeg->chords.push_back(chord);
                });
            else if (c.nID == ID("sttr"))
            {
                StyleTrack l{ nGroup, {} };
                c.Each([&](const Chunk& f) {
                    if (f.nID != ID("strf"))
                        return;
                    StyleAt s{ 0, nullptr };
                    f.Each([&](const Chunk& e) {
                        if (e.nID == ID("stmp"))
                            s.nTime = e.I32(0);
                        else if (e.nID == ID("DMRF"))
                            s.pStyle = std::dynamic_pointer_cast<Style>(refs.Take());
                    });
                    if (s.pStyle)
                        l.items.push_back(s);
                });
                pSeg->styles.push_back(l);
            }
            else if (c.nID == ID("DMBT"))
                c.Each([&](const Chunk& l) {
                    if (l.nID == ID("lbdl"))
                        l.Each([&](const Chunk& b) {
                            BandAt at{ 0, nullptr };
                            b.Each([&](const Chunk& e) {
                                if (e.nID == ID("bdih") || e.nID == ID("bd2h"))
                                    at.nTime = e.I32(0);
                                else if (e.nID == ID("DMBD"))
                                    at.pBand = LoadBand(e, refs);
                            });
                            if (at.pBand)
                                pSeg->bands.push_back(at);
                        });
                });
        });
    };
    form.Each([&](const Chunk& c) {
        if (c.nID == ID("segh"))
        {
            pSeg->nRepeats = c.I32(0);
            pSeg->nLength = c.I32(4);
            pSeg->nResolution = c.U32(20);
        }
        else if (c.nID == ID("UNFO"))
            pSeg->name = NameOf(c);
        else if (c.nID == ID("trkl"))
            c.Each([&](const Chunk& t) { if (t.nID == ID("DMTK")) track(t); });
    });
    auto bytime = [](auto& v) { std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.nTime < b.nTime; }); };
    bytime(pSeg->chords);
    bytime(pSeg->mutes);
    bytime(pSeg->tempos);
    bytime(pSeg->sigs);
    bytime(pSeg->bands);
    for (auto& t : pSeg->styles)
        bytime(t.items);
    for (auto& t : pSeg->commands)
        bytime(t.items);
    if (pSeg->nLength <= 0)
        return nullptr;
    return pSeg;
}

// The one in effect at a time
template<class T> static const T* At(const std::vector<T>& v, double t)
{
    const T* p = NULL;
    for (const T& i : v)
        if (i.nTime <= t || !p)
            p = &i;
    return p;
}

// ---- the synthesizer --------------------------------------------------------------------------------------------------

struct Channel {
    std::shared_ptr<Collection> pColl;
    const Instrument*           pInst = NULL;
    int   nTranspose = 0;
    float fVolume = 100, fExpression = 127, fPan = 64, fWheel = 0, fBend = 0, fBendRange = 2;
    bool  bPedal = false;
};

// One of the two envelopes. The volume's falls evenly in decibels, 96 of them.
struct Env {
    int   nStage = 0;                       // attack, decay, sustain, release, over
    float f = 0;                            // 0 .. 1; in the attack of the volume's it is amplitude
    float fAttack = 0, fDecay = 0, fRelease = 0, fSustain = 1;

    void Start(const Envelope& e, int nKey, int nVel)
    {
        fAttack = Seconds(e.fAttack + e.fAttackVel * nVel / 128);
        fDecay = Seconds(e.fDecay + e.fDecayKey * nKey / 128);
        fRelease = Seconds(e.fRelease);
        fSustain = e.fSustain;
        nStage = fAttack > 0.0005f ? 0 : 1;
        f = nStage ? 1.0f : 0.0f;
    }
    void Step(float dt)
    {
        switch (nStage)
        {
        case 0:
            f += dt / fAttack;
            if (f >= 1)
                f = 1, nStage = 1;
            break;
        case 1:
            f = fDecay > 0 ? f - dt / fDecay : fSustain;
            if (f <= fSustain)
                f = fSustain, nStage = 2;
            break;
        case 3:
            f -= dt / std::max(fRelease, 0.008f);
            if (f <= 0)
                f = 0, nStage = 4;
            break;
        }
    }
    float Gain() const { return nStage == 0 ? f : f <= 0 ? 0 : powf(10, (f - 1) * 96 / 20); }
    void  Release(bool bVolume)
    {
        if (nStage >= 3)
            return;
        if (nStage == 0 && bVolume)         // from the amplitude it had reached
            f = f > 0 ? std::max(0.0f, 1 + 20 * log10f(f) / 96) : 0;
        nStage = 3;
    }
};

struct Voice {
    bool                        bOn = false;
    uint32_t                    nNote = 0;  // the note it plays
    uint32_t                    nChannel = 0;
    int                         nKey = 0;
    std::shared_ptr<Collection> pColl;      // (keeps the samples)
    const Region*               pRegion = NULL;
    const Articulation*         pArt = NULL;
    const Wave*                 pWave = NULL;
    double                      fPos = 0;
    float                       fCents = 0, fGain = 1;
    float                       fLeft = 0, fRight = 0;      // what the last block ended with
    bool                        bFirst = true, bHeld = false;
    Env                         amp, mod;
    double                      fAge = 0;
};

// The reverb: eight delay lines feeding each other, darker with each turn.
struct Reverb {
    static const int LINES = 8;
    std::vector<float> line[LINES];
    int   nPos[LINES] = {};
    float fLow[LINES] = {}, fGain[LINES], fDamp = 0.5f;
    float fIn = 1, fWet = 0, fDry = 1;
    int   nRate = 0;
    float fTime = 0, fHigh = 0;

    void Set(int nNewRate, float fNewTime, float fNewHigh)
    {
        if (nRate == nNewRate && fTime == fNewTime && fHigh == fNewHigh)
            return;
        static const float ms[LINES] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.7f, 71.9f, 79.3f };
        nRate = nNewRate;
        fTime = fNewTime;
        fHigh = fNewHigh;
        for (int i = 0; i < LINES; i++)
        {
            line[i].assign((size_t)(ms[i] * nRate / 1000), 0.0f);
            nPos[i] = 0;
            fLow[i] = 0;
            fGain[i] = powf(10, -3 * ms[i] / std::max(fTime, 1.0f));
        }
        // the high notes' share of the time, as a filter in each turn
        float fCut = 1200 + 9000 * std::min(std::max(fHigh, 0.0f), 1.0f);
        fDamp = expf(-2 * PI * fCut / nRate);
    }
    void Run(float* p, int nFrames)
    {
        for (int n = 0; n < nFrames; n++, p += 2)
        {
            float fL = p[0] * fIn, fR = p[1] * fIn, d[LINES], fSum = 0, fOutL = 0, fOutR = 0;
            for (int i = 0; i < LINES; i++)
            {
                fLow[i] = line[i][nPos[i]] * (1 - fDamp) + fLow[i] * fDamp;
                d[i] = fLow[i] * fGain[i];
                fSum += d[i];
                (i & 1 ? fOutR : fOutL) += i & 2 ? -d[i] : d[i];
            }
            fSum *= 2.0f / LINES;
            for (int i = 0; i < LINES; i++)
            {
                line[i][nPos[i]] = (i & 1 ? fR : fL) * 0.5f + d[i] - fSum + 1e-18f;
                if (++nPos[i] >= (int)line[i].size())
                    nPos[i] = 0;
            }
            p[0] = p[0] * fDry + fOutL * fWet;
            p[1] = p[1] * fDry + fOutR * fWet;
        }
    }
};

// ---- the performance ---------------------------------------------------------------------------------------------------------

struct Event {
    double      fTime;
    enum { NOTE, CURVE, BAND } nKind;
    uint32_t    nChannel;
    StyleNote   note;                       // nTime unused, the ranges worked out
    StyleCurve  curve;
    int         nLevel;                     // of the chord
    std::shared_ptr<Band> pBand;
};

struct Playing {                            // a track of patterns in a segment being played
    int                 nStyles, nCommands;
    double              fNext;              // where the next pattern goes
};

struct State {                              // one playing of a segment
    int                      nID;
    std::shared_ptr<Segment> pSeg;
    uint32_t                 nFlags;
    double                   fStart;        // of this time through it
    double                   fEnd;          // of all of it
    int                      nLeft;         // times through after this one
    bool                     bStarted = false, bSaid = false, bComposed = false;
    std::vector<Playing>     tracks;
    std::vector<Event>       events;        // by time
    bool Secondary() const { return (nFlags & SEGF_SECONDARY) != 0; }
};

struct Off { double fTime; uint32_t nNote; int nState; };
struct Curve {
    int        nState;
    uint32_t   nChannel;
    double     fStart;
    StyleCurve c;
};

static std::mutex                          s_Lock;          // over all of this
static std::map<int, ObjectPtr>            s_Objects;
static int                                 s_nNextObject = 1, s_nNextState = 1;
static double                              s_fNow, s_fTempo = 120;
static std::vector<std::unique_ptr<State>> s_Primary;       // the one playing, then those after it
static std::vector<std::unique_ptr<State>> s_Secondary;
static std::deque<std::pair<int, int>>     s_Said;          // notifications: what, which state
static std::vector<Off>                    s_Offs;
static std::vector<Curve>                  s_Curves;
static std::map<uint32_t, Channel>         s_Channels;
static Voice                               s_Voices[MAXVOICES];
static uint32_t                            s_nNextNote = 1;
static Reverb                              s_Reverb;
static bool                                s_bReverb;
static float                               s_fReverb[4];    // as the level's file has them
static float                               s_fVolume = 1, s_fVolumeNow = 1;
static uint32_t                            s_nSeed = 0x2545f491;
static int                                 s_nLog = -1;

static uint32_t Random(uint32_t n)
{
    s_nSeed ^= s_nSeed << 13;
    s_nSeed ^= s_nSeed >> 17;
    s_nSeed ^= s_nSeed << 5;
    return n ? s_nSeed % n : 0;
}

static bool Log()                           // NOLF_MUSICLOG=1: what it plays
{
    if (s_nLog < 0)
        s_nLog = getenv("NOLF_MUSICLOG") ? 1 : 0;
    return s_nLog != 0;
}
static std::string Plain(const WStr& s) { return std::string(s.begin(), s.end()); }

// A range of chance: up to half of it either way. Large ones are coarser.
static int Chance(int nRange)
{
    if (nRange > 232)
        nRange = (nRange - 232) * 50 + 500;
    else if (nRange > 212)
        nRange = (nRange - 212) * 10 + 300;
    else if (nRange > 190)
        nRange = (nRange - 190) * 5 + 190;
    return nRange ? (int)Random(nRange + 1) - nRange / 2 : 0;
}

static Chord s_DefaultChord{ 0, { SubChord() } };

// The key of a note given as octave, place in the chord, steps of the scale
// above that, and semitones above that: a hexadecimal digit each.
static int KeyOf(const StyleNote& n, const Chord& chord, int nLevel)
{
    if ((n.nMode & 15) == 0)
        return n.nValue;
    const SubChord* s = &chord.subs[0];
    for (const SubChord& i : chord.subs)
        if (i.nLevels & (1u << nLevel))
        {
            s = &i;
            break;
        }
    int nOctave = n.nValue >> 12, nPlace = n.nValue >> 8 & 15, nSteps = n.nValue >> 4 & 15, nSemis = n.nValue & 15;
    if (nOctave >= 14)
        nOctave -= 16;
    if (nSemis > 7)
        nSemis -= 16;
    int nRoot = n.nMode & 2 ? s->nRoot : s->nScaleRoot + 12;
    int nKey = nRoot - 12 + nOctave * 12;

    int tones[24], nTones = 0;
    for (int i = 0; i < 24; i++)
        if (s->nChord & (1u << i))
            tones[nTones++] = i;
    if (nTones && (n.nMode & 8))
    {
        // places past the chord's notes go on in thirds of the scale: the
        // fourth of a triad is its seventh, not the octave
        int nLast = std::min(nPlace, nTones - 1);
        nKey += tones[nLast];
        nSteps += (nPlace - nLast) * 2;
    }
    else
        nSteps += nPlace * 2;
    for (int i = 0; nSteps > 0 && i < 128; i++)
    {
        nKey++;
        if (s->nScale & (1u << ((nKey - s->nScaleRoot + 1200) % 12)))
            nSteps--;
    }
    return nKey + nSemis;
}

static TimeSig SigOf(const Segment& seg, double t, double* pFrom)
{
    *pFrom = 0;
    if (!seg.sigs.empty())
    {
        const SigItem* p = At(seg.sigs, t);
        *pFrom = p->nTime;
        return p->sig;
    }
    for (const StyleTrack& s : seg.styles)
        if (const StyleAt* p = At(s.items, t))
            return p->pStyle->sig;
    return TimeSig();
}

// When something that is to start or stop as nFlags say does: on a beat or a
// measure of the segment being played.
static double Boundary(uint32_t nFlags, uint32_t nResolution)
{
    if (nFlags & SEGF_DEFAULT)
        nFlags |= nResolution;
    if (!(nFlags & (SEGF_GRID | SEGF_BEAT | SEGF_MEASURE)) || s_Primary.empty() || !s_Primary[0]->bStarted)
        return s_fNow;
    const State& s = *s_Primary[0];
    double  fFrom, t = s_fNow - s.fStart;
    TimeSig sig = SigOf(*s.pSeg, t, &fFrom);
    double  fUnit = nFlags & SEGF_MEASURE ? sig.Measure() : nFlags & SEGF_BEAT ? sig.Beat() : (double)sig.Beat() / sig.nGrids;
    double  f = s.fStart + fFrom + ceil((t - fFrom) / fUnit - 1e-6) * fUnit;
    return std::max(std::min(f, s.fEnd), s_fNow);
}

// ---- playing notes

static void Release(Voice& v)
{
    if (s_Channels[v.nChannel].bPedal)
    {
        v.bHeld = true;
        return;
    }
    v.amp.Release(true);
    v.mod.Release(false);
}

static void StartNote(uint32_t nChannel, int nKey, int nVelocity, uint32_t nNote)
{
    Channel& ch = s_Channels[nChannel];
    nKey += ch.nTranspose;
    if (!ch.pInst || nKey < 0 || nKey > 127 || nVelocity <= 0)
        return;
    nVelocity = std::min(nVelocity, 127);
    for (const Region& r : ch.pInst->regions)
    {
        if (nKey < r.nKeyLow || nKey > r.nKeyHigh || nVelocity < r.nVelLow || nVelocity > r.nVelHigh || r.nWave < 0)
            continue;
        const Wave& wave = ch.pColl->waves[r.nWave];
        if (wave.data.size() < 2)
            continue;

        Voice* pBest = NULL;
        float  fBest = 1e9f;
        for (Voice& v : s_Voices)
        {
            if (v.bOn && v.nChannel == nChannel && v.amp.nStage < 3
                && ((r.nGroup && v.pRegion->nGroup == r.nGroup) || (v.nKey == nKey && !r.bOverlaps)))
            {
                v.amp.fRelease = std::min(v.amp.fRelease, r.nGroup ? 0.3f : 1e9f);
                v.amp.Release(true);
                v.mod.Release(false);
            }
            float f = !v.bOn ? -1 : (v.amp.nStage >= 3 ? 0 : 10) + fabsf(v.fLeft) + fabsf(v.fRight);
            if (f < fBest)
                fBest = f, pBest = &v;
        }
        Voice& v = *pBest;
        v = Voice();
        v.bOn = true;
        v.nNote = nNote;
        v.nChannel = nChannel;
        v.nKey = nKey;
        v.pColl = ch.pColl;
        v.pRegion = &r;
        v.pArt = &ch.pInst->arts[r.nArt];
        v.pWave = &wave;
        v.fCents = (nKey - r.tuning.nUnity) * 100 + r.tuning.fCents;
        v.fGain = r.tuning.fGain * (nVelocity / 127.0f) * (nVelocity / 127.0f);
        v.amp.Start(v.pArt->amp, nKey, nVelocity);
        v.mod.Start(v.pArt->mod, nKey, nVelocity);
        return;                             // (one region to a note, as in DLS)
    }
}

static void SetControl(uint32_t nChannel, int nType, int nController, float f)
{
    Channel& ch = s_Channels[nChannel];
    if (nType == 3)
        ch.fBend = (f - 8192) / 8192;
    else if (nType == 4)
        switch (nController)
        {
        case 1:  ch.fWheel = f; break;
        case 7:  ch.fVolume = f; break;
        case 10: ch.fPan = f; break;
        case 11: ch.fExpression = f; break;
        case 64:
            ch.bPedal = f >= 64;
            if (!ch.bPedal)
                for (Voice& v : s_Voices)
                    if (v.bOn && v.nChannel == nChannel && v.bHeld)
                        v.bHeld = false, Release(v);
            break;
        }
}

static void SetBand(const Band& band)
{
    for (const BandItem& b : band.items)
    {
        Channel& ch = s_Channels[b.nChannel];
        if (b.nFlags & 1)
        {
            ch.pColl = b.pColl;
            ch.pInst = NULL;
            if (b.pColl)
            {
                auto it = b.pColl->instruments.find(b.nPatch & 0x807f7f7f);
                if (it != b.pColl->instruments.end())
                    ch.pInst = &it->second;
                else if (Log())
                    fprintf(stderr, "music: channel %u: no instrument %x\n", b.nChannel, b.nPatch);
            }
        }
        if (b.nFlags & 0x20)
            ch.fPan = (float)b.nPan;
        if (b.nFlags & 0x40)
            ch.fVolume = (float)b.nVolume;
        ch.nTranspose = b.nFlags & 0x80 ? b.nTranspose : 0;
        if (b.nFlags & 0x2000)
            ch.fBendRange = (float)b.nBendRange;
    }
}

static float ShapeOf(const StyleCurve& c, float x)
{
    switch (c.nShape)
    {
    case 1:  x = 1; break;                  // at once
    case 2:  x = x * x; break;              // slow, then fast
    case 3:  x = sqrtf(x); break;           // fast, then slow
    case 4:  x = (1 - cosf(x * PI)) / 2; break;
    }
    return c.nStart + (c.nEnd - c.nStart) * x;
}

static void Play(State& s, const Event& e)
{
    if (e.nKind == Event::BAND)
    {
        SetBand(*e.pBand);
        return;
    }
    double   t = std::max(e.fTime - s.fStart, 0.0);
    uint32_t nChannel = e.nChannel;
    const Mute* pMute = NULL;
    for (const Mute& m : s.pSeg->mutes)
        if (m.nChannel == nChannel && m.nTime <= t)
            pMute = &m;
    if (pMute)
    {
        if (pMute->nTo == 0xffffffff)
            return;
        nChannel = pMute->nTo;
    }
    if (e.nKind == Event::CURVE)
    {
        const StyleCurve& c = e.curve;
        if (c.nType != 3 && c.nType != 4)
            return;                         // (aftertouch: DLS 1 instruments have no use for it)
        for (size_t i = 0; i < s_Curves.size();)
            if (s_Curves[i].nChannel == nChannel && s_Curves[i].c.nType == c.nType && s_Curves[i].c.nController == c.nController)
                s_Curves.erase(s_Curves.begin() + i);
            else
                i++;
        s_Curves.push_back(Curve{ s.nID, nChannel, e.fTime, c });
        SetControl(nChannel, c.nType, c.nController, ShapeOf(c, 0));
        return;
    }
    // the chord is that of the main music, for a motif over it too
    const State* pChords = &s;
    if (s.Secondary() && s.pSeg->chords.empty() && !s_Primary.empty() && s_Primary[0]->bStarted)
        pChords = s_Primary[0].get();
    const Chord* pChord = At(pChords->pSeg->chords, std::max(e.fTime - pChords->fStart, 0.0));
    if (!pChord || pChord->subs.empty())
        pChord = &s_DefaultChord;
    int      nKey = KeyOf(e.note, *pChord, e.nLevel);
    uint32_t nNote = s_nNextNote++;
    if (Log())
    {
        static int nMissed;
        if (!s_Channels[nChannel].pInst && nMissed < 40 && ++nMissed)
            fprintf(stderr, "music: channel %u has no instrument for key %d\n", nChannel, nKey);
    }
    StartNote(nChannel, nKey, e.note.nVelocity, nNote);
    s_Offs.push_back(Off{ std::max(e.fTime, s_fNow) + std::max(e.note.nDuration, 1), nNote, s.nID });
    s_Offs.back().fTime = std::max(s_Offs.back().fTime, s_fNow + 1);
}

// ---- composing

// Chooses the variation each part of a pattern plays and gives out its notes
// from fAt to fUntil.
static void Compose(State& s, Style& style, Pattern& pat, double fAt, double fUntil)
{
    std::map<int, int> locks;               // parts that go together play the same one
    for (size_t i = 0; i < pat.parts.size(); i++)
    {
        const PartRef& ref = pat.parts[i];
        if (ref.nPart < 0)
            continue;
        const Part& part = style.parts[ref.nPart];
        int nLength = part.nLength > 0 ? part.nLength : pat.nLength;
        for (double fPart = fAt; fPart < fAt + pat.nLength && fPart < fUntil; fPart += nLength)
        {
            int nVar = -1, nOf = __builtin_popcount(part.nVariations);
            auto lock = locks.find(ref.nLock);
            if (ref.nLock && lock != locks.end() && (part.nVariations & (1u << lock->second)))
                nVar = lock->second;
            else if (nOf)
            {
                int nLast = pat.last[i];
                if (ref.nRandom == 0 || (ref.nRandom == 2 && nLast >= 0))   // in order
                    for (int k = 1; k <= 32 && nVar < 0; k++)
                    {
                        int n = (nLast + k) & 31;
                        if (part.nVariations & (1u << n))
                            nVar = n;
                    }
                else
                    do
                    {
                        int k = (int)Random(nOf);
                        for (nVar = 0;; nVar++)
                            if ((part.nVariations & (1u << nVar)) && !k--)
                                break;
                    } while (ref.nRandom >= 3 && nOf > 1 && nVar == nLast);
                if (ref.nLock)
                    locks[ref.nLock] = nVar;
            }
            if (nVar < 0)
                continue;
            pat.last[i] = nVar;
            for (const StyleNote& n : part.notes)
            {
                if (!(n.nVariations & (1u << nVar)))
                    continue;
                Event e{};
                e.nKind = Event::NOTE;
                // (some come a little before the pattern they belong to)
                e.fTime = std::max(fPart + n.nTime + Chance(n.nTimeRange), fAt - PPQ);
                e.nChannel = ref.nChannel;
                e.nLevel = ref.nLevel;
                e.note = n;
                e.note.nVelocity = std::min(std::max(n.nVelocity + Chance(n.nVelRange), 1), 127);
                e.note.nDuration = std::max(n.nDuration + Chance(n.nDurRange), 1);
                if (e.fTime < fUntil)
                    s.events.push_back(e);
            }
            for (const StyleCurve& c : part.curves)
            {
                if (!(c.nVariations & (1u << nVar)))
                    continue;
                Event e{};
                e.nKind = Event::CURVE;
                e.fTime = fPart + c.nTime;
                e.nChannel = ref.nChannel;
                e.curve = c;
                if (e.fTime < fUntil)
                    s.events.push_back(e);
            }
        }
    }
}

// Composes what a segment plays up to fUntil.
static void ComposeAhead(State& s, double fUntil)
{
    const Segment& seg = *s.pSeg;
    double fPassEnd = s.fStart + seg.nLength;
    size_t nBefore = s.events.size();

    if (!s.bComposed)                       // at the start of each time through it
    {
        s.bComposed = true;
        s.tracks.clear();
        for (size_t i = 0; i < seg.styles.size(); i++)
        {
            Playing p{ (int)i, -1, s.fStart };
            for (size_t k = 0; k < seg.commands.size(); k++)
                if (seg.commands[k].nGroup & seg.styles[i].nGroup)
                {
                    p.nCommands = (int)k;
                    break;
                }
            s.tracks.push_back(p);
        }
        for (const BandAt& b : seg.bands)
        {
            Event e{};
            e.nKind = Event::BAND;
            e.fTime = s.fStart + b.nTime - 1;
            e.pBand = b.pBand;
            s.events.push_back(e);
        }
    }
    for (Playing& p : s.tracks)
        while (p.fNext < fPassEnd && p.fNext < fUntil)
        {
            double t = p.fNext - s.fStart;
            const StyleAt* pStyle = At(seg.styles[p.nStyles].items, t);
            if (!pStyle)
            {
                p.fNext = fPassEnd;
                break;
            }
            Style&   style = *pStyle->pStyle;
            Pattern* pPat = NULL;
            // it ends early when the style or the groove changes
            double   fChange = fPassEnd;
            for (const StyleAt& i : seg.styles[p.nStyles].items)
                if (i.nTime > t)
                    fChange = std::min(fChange, s.fStart + i.nTime);
            if (seg.nMotif >= 0)
                pPat = &style.patterns[seg.nMotif];
            else
            {
                int nGroove = 1;
                if (p.nCommands >= 0)
                {
                    const auto& cmds = seg.commands[p.nCommands].items;
                    if (const Command* c = At(cmds, t))
                        nGroove = std::min(std::max(c->nGroove + Chance(c->nRange), 1), 100);
                    for (const Command& c : cmds)
                        if (c.nTime > t)
                            fChange = std::min(fChange, s.fStart + c.nTime);
                }
                std::vector<Pattern*> fit;
                int nNear = 1000;
                for (Pattern& i : style.patterns)
                {
                    if (i.nKind & PATTERN_MOTIF)
                        continue;
                    int nOff = nGroove < i.nLow ? i.nLow - nGroove : nGroove > i.nHigh ? nGroove - i.nHigh : 0;
                    if (nOff < nNear)
                        nNear = nOff, fit.clear();
                    if (nOff == nNear)
                        fit.push_back(&i);
                }
                if (!fit.empty())
                    pPat = fit[Random((uint32_t)fit.size())];
                if (Log())
                    fprintf(stderr, "music:   %s: groove %d%s, pattern %s (of %d)\n", Plain(seg.name).c_str(), nGroove,
                        nNear ? " (nearest)" : "", pPat ? Plain(pPat->name).c_str() : "none", (int)fit.size());
            }
            if (!pPat)
            {
                p.fNext = fChange;
                continue;
            }
            Compose(s, style, *pPat, p.fNext, fChange);
            p.fNext = std::min(p.fNext + pPat->nLength, fChange);
        }
    if (s.events.size() != nBefore)
        std::stable_sort(s.events.begin(), s.events.end(), [](const Event& a, const Event& b) { return a.fTime < b.fTime; });
}

// ---- the queue

static void Say(int nWhat, int nState) { s_Said.push_back(std::make_pair(nWhat, nState)); }

// Ends the notes of one playing of a segment, or of all (0).
static void ReleaseNotes(int nState)
{
    for (size_t i = 0; i < s_Offs.size();)
        if (!nState || s_Offs[i].nState == nState)
        {
            for (Voice& v : s_Voices)
                if (v.bOn && v.nNote == s_Offs[i].nNote)
                {
                    v.bHeld = false;
                    v.amp.Release(true);
                    v.mod.Release(false);
                }
            s_Offs[i] = s_Offs.back();
            s_Offs.pop_back();
        }
        else
            i++;
}

// A segment stops before its end: its notes with it.
static void Cut(State& s)
{
    for (size_t i = 0; i < s_Said.size();)
        if (s_Said[i].second == s.nID)
            s_Said.erase(s_Said.begin() + i);
        else
            i++;
    Say(MUS_ABORT, s.nID);
    ReleaseNotes(s.nID);
    for (size_t i = 0; i < s_Curves.size();)
        if (s_Curves[i].nState == s.nID)
        {
            Curve c = s_Curves[i];
            s_Curves.erase(s_Curves.begin() + i);
            if (c.c.nFlags & 1)
                SetControl(c.nChannel, c.c.nType, c.c.nController, c.c.nResetValue);
        }
        else
            i++;
}


static double Length(const Segment& seg) { return (double)seg.nLength * (seg.nRepeats + 1); }

static int Start(const std::shared_ptr<Segment>& pSeg, uint32_t nFlags)
{
    std::unique_ptr<State> s(new State);
    s->nID = s_nNextState++;
    s->pSeg = pSeg;
    s->nFlags = nFlags;
    s->nLeft = pSeg->nRepeats;
    int nID = s->nID;

    if (nFlags & SEGF_SECONDARY)
    {
        s->fStart = Boundary(nFlags, pSeg->nResolution);
        s->fEnd = s->fStart + Length(*pSeg);
        s_Secondary.push_back(std::move(s));
    }
    else if (nFlags & SEGF_QUEUE)
    {
        s->fStart = s_Primary.empty() ? s_fNow : std::max(s_Primary.back()->fEnd, s_fNow);
        s->fEnd = s->fStart + Length(*pSeg);
        s_Primary.push_back(std::move(s));
    }
    else
    {
        // it takes over there from what plays, and from all that was to follow
        s->fStart = Boundary(nFlags, pSeg->nResolution);
        s->fEnd = s->fStart + Length(*pSeg);
        while (!s_Primary.empty() && (s_Primary.size() > 1 || !s_Primary[0]->bStarted))
        {
            Cut(*s_Primary.back());
            s_Primary.pop_back();
        }
        if (!s_Primary.empty() && s->fStart < s_Primary[0]->fEnd)
        {
            s_Primary[0]->fEnd = s->fStart;
            s_Primary[0]->bSaid = true;     // (nothing is to be put after it)
        }
        s_Primary.push_back(std::move(s));
    }
    if (Log())
        fprintf(stderr, "music: %.1f %s %d %s, flags %x\n", s_fNow / PPQ, nFlags & SEGF_SECONDARY ? "over it" : "play", nID, Plain(pSeg->name).c_str(), nFlags);
    return nID;
}

// Plays what is due up to fUntil.
static void RunState(State& s, double fUntil)
{
    if (!s.bStarted && s.fStart < fUntil)
    {
        s.bStarted = true;
        if (Log())
            fprintf(stderr, "music: %.1f starts %d %s\n", s.fStart / PPQ, s.nID, Plain(s.pSeg->name).c_str());
    }
    for (;;)
    {
        ComposeAhead(s, fUntil + LOOKAHEAD);
        size_t n = 0;
        while (n < s.events.size() && s.events[n].fTime < fUntil && s.events[n].fTime < s.fEnd)
            Play(s, s.events[n++]);
        s.events.erase(s.events.begin(), s.events.begin() + n);
        if (s.nLeft > 0 && s.fStart + s.pSeg->nLength <= fUntil)
        {
            s.nLeft--;
            s.fStart += s.pSeg->nLength;
            s.bComposed = false;
            continue;
        }
        break;
    }
    if (s.bStarted && !s.Secondary())
        if (const Tempo* p = At(s.pSeg->tempos, std::max(s_fNow - s.fStart, 0.0)))
            s_fTempo = std::min(std::max(p->fTempo, 10.0), 1000.0);
}

static void Advance(double fTicks)
{
    double fUntil = s_fNow + fTicks;

    for (size_t i = 0; i < s_Primary.size(); i++)
    {
        State& s = *s_Primary[i];
        if (s.fStart > fUntil + LOOKAHEAD)
            break;
        RunState(s, fUntil);
        if (s.bStarted && !s.bSaid && s.fEnd - s_fNow <= PREPARE * s_fTempo / 60 * PPQ)
        {
            s.bSaid = true;
            Say(MUS_ALMOSTEND, s.nID);
        }
    }
    while (!s_Primary.empty() && s_Primary[0]->fEnd <= fUntil)
    {
        State& s = *s_Primary[0];
        if (s.fEnd < s.fStart + s.pSeg->nLength || s.nLeft)
            Cut(s);
        else
            Say(MUS_SEGEND, s.nID);
        s_Primary.erase(s_Primary.begin());
        if (!s_Primary.empty())
            RunState(*s_Primary[0], fUntil);
    }
    for (size_t i = 0; i < s_Secondary.size();)
    {
        State& s = *s_Secondary[i];
        RunState(s, fUntil);
        if (s.fEnd <= fUntil)
        {
            Say(MUS_SEGEND, s.nID);
            s_Secondary.erase(s_Secondary.begin() + i);
        }
        else
            i++;
    }

    for (size_t i = 0; i < s_Offs.size();)
        if (s_Offs[i].fTime < fUntil)
        {
            for (Voice& v : s_Voices)
                if (v.bOn && v.nNote == s_Offs[i].nNote && v.amp.nStage < 3)
                    Release(v);
            s_Offs[i] = s_Offs.back();
            s_Offs.pop_back();
        }
        else
            i++;
    for (size_t i = 0; i < s_Curves.size();)
    {
        const Curve c = s_Curves[i];
        double t = fUntil - c.fStart;
        if (t < c.c.nDuration)
            SetControl(c.nChannel, c.c.nType, c.c.nController, ShapeOf(c.c, (float)std::max(t / c.c.nDuration, 0.0)));
        else
        {
            if (t - fTicks < c.c.nDuration)
                SetControl(c.nChannel, c.c.nType, c.c.nController, c.c.nEnd);
            bool bReset = (c.c.nFlags & 1) != 0;
            if (!bReset || t >= (double)c.c.nDuration + c.c.nReset)
            {
                if (bReset)
                    SetControl(c.nChannel, c.c.nType, c.c.nController, c.c.nResetValue);
                s_Curves.erase(s_Curves.begin() + i);
                continue;
            }
        }
        i++;
    }
    s_fNow = fUntil;
}

static void MixVoice(Voice& v, float* pOut, int nFrames, int nRate)
{
    const Channel&      ch = s_Channels[v.nChannel];
    const Articulation& art = *v.pArt;
    const Tuning&       tune = v.pRegion->tuning;
    float dt = (float)nFrames / nRate;

    v.amp.Step(dt);
    v.mod.Step(dt);
    v.fAge += dt;
    float fLfo = v.fAge > art.fLfoDelay ? sinf(fmodf((float)(v.fAge - art.fLfoDelay) * art.fLfoHz, 1.0f) * 2 * PI) : 0;
    float fWheel = ch.fWheel / 127;
    float fDB = fLfo * (art.fLfoGain + art.fWheelGain * fWheel);
    float fCents = v.fCents + ch.fBend * ch.fBendRange * 100 + fLfo * (art.fLfoCents + art.fWheelCents * fWheel)
        + art.fModCents * v.mod.f;
    float fGain = v.fGain * v.amp.Gain() * ch.fVolume * ch.fVolume * ch.fExpression * ch.fExpression / (127.0f * 127 * 127 * 127);
    if (fDB)
        fGain *= powf(10, fDB / 20);
    // (the synthesizer adds 6 dB, and has both sides of the middle at -3)
    fGain *= 2;
    float fPan = std::min(std::max(ch.fPan / 127 + art.fPan, 0.0f), 1.0f) * PI / 2;
    float fL = fGain * cosf(fPan), fR = fGain * sinf(fPan);
    if (v.bFirst)
    {
        v.bFirst = false;
        v.fLeft = v.amp.nStage ? fL : 0;
        v.fRight = v.amp.nStage ? fR : 0;
    }
    float  fStepL = (fL - v.fLeft) / nFrames, fStepR = (fR - v.fRight) / nFrames;
    double fStep = v.pWave->fRate / nRate * pow(2, fCents / 1200);

    const float* p = v.pWave->data.data();
    int64_t nSize = (int64_t)v.pWave->data.size();
    int64_t nLoopEnd = tune.nLoop ? std::min(tune.nLoopStart + tune.nLoop, nSize) : 0;
    if (nLoopEnd <= tune.nLoopStart + 1)
        nLoopEnd = 0;
    int64_t nLoop = nLoopEnd - tune.nLoopStart;
    auto at = [&](int64_t n) -> float {
        if (nLoopEnd && n >= nLoopEnd)
            n = tune.nLoopStart + (n - tune.nLoopStart) % nLoop;
        return n >= 0 && n < nSize ? p[n] : 0;
    };
    for (int i = 0; i < nFrames; i++)
    {
        int64_t n = (int64_t)v.fPos;
        if (nLoopEnd && n >= nLoopEnd)
        {
            v.fPos -= (double)((n - tune.nLoopStart) / nLoop * nLoop);
            n = (int64_t)v.fPos;
        }
        else if (n >= nSize)
        {
            v.bOn = false;
            break;
        }
        float x = (float)(v.fPos - n), a, b, c, d;
        if (n >= 1 && n + 2 < (nLoopEnd ? nLoopEnd : nSize))
            a = p[n - 1], b = p[n], c = p[n + 1], d = p[n + 2];
        else
            a = at(n - 1), b = at(n), c = at(n + 1), d = at(n + 2);
        float f = b + 0.5f * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
        v.fLeft += fStepL;
        v.fRight += fStepR;
        pOut[0] += f * v.fLeft;
        pOut[1] += f * v.fRight;
        pOut += 2;
        v.fPos += fStep;
    }
    if (v.amp.nStage == 4 || (v.amp.nStage == 2 && v.amp.fSustain <= 0))
        v.bOn = false;
    if (!v.bOn)
        v.pColl.reset();
}

// The loud pieces are louder than there is room for, and the sounds need some
// too: turns them down ahead of each peak, a block behind what comes in.
static void Limit(float* p, int nFrames, int nRate)
{
    static const float CEILING = 0.75f;
    static float fHeld[BLOCK * 2], fGain = 1;
    float fPeak = 0, fHeldPeak = 0;
    for (int i = 0; i < nFrames * 2; i++)
    {
        fPeak = std::max(fPeak, fabsf(p[i]));
        fHeldPeak = std::max(fHeldPeak, fabsf(fHeld[i]));
    }
    float fTo = std::min(1.0f, CEILING / std::max(std::max(fPeak, fHeldPeak), 1e-6f));
    if (fTo > fGain)
        fTo = std::min(fTo, fGain + (1 - fGain) * nFrames / (nRate * 0.25f) + 1e-6f);
    float fStep = (fTo - fGain) / nFrames;
    for (int i = 0; i < nFrames; i++)
    {
        fGain += fStep;
        for (int k = 0; k < 2; k++)
        {
            float f = fHeld[i * 2 + k];
            fHeld[i * 2 + k] = p[i * 2 + k];
            p[i * 2 + k] = std::min(std::max(f * fGain, -CEILING), CEILING);
        }
    }
    fGain = fTo;
}

// One block of music, or false for silence.
static bool Block(float* pBlock, int nRate)
{
    static double fTail;                    // how long what was played still sounds

    if (!s_Primary.empty() || !s_Secondary.empty() || !s_Offs.empty() || !s_Curves.empty())
        Advance((double)BLOCK / nRate * s_fTempo / 60 * PPQ);
    memset(pBlock, 0, BLOCK * 2 * sizeof(float));
    for (Voice& v : s_Voices)
        if (v.bOn)
        {
            MixVoice(v, pBlock, BLOCK, nRate);
            fTail = 5;
        }
    if (fTail <= 0)
    {
        s_fVolumeNow = s_fVolume;
        return false;
    }
    fTail -= (double)BLOCK / nRate;
    float fStep = std::min(std::max((s_fVolume - s_fVolumeNow) / BLOCK, -0.0005f), 0.0005f);
    for (int i = 0; i < BLOCK; i++)
    {
        s_fVolumeNow += fStep;
        pBlock[i * 2] *= s_fVolumeNow;
        pBlock[i * 2 + 1] *= s_fVolumeNow;
    }
    if (s_bReverb)
    {
        s_Reverb.Set(nRate, s_fReverb[2], s_fReverb[3]);
        s_Reverb.fIn = powf(10, s_fReverb[0] / 20);
        s_Reverb.fWet = powf(10, std::min(s_fReverb[1], 0.0f) / 20);
        s_Reverb.fDry = sqrtf(std::max(1 - s_Reverb.fWet * s_Reverb.fWet, 0.0f));
        s_Reverb.Run(pBlock, BLOCK);
    }
    Limit(pBlock, BLOCK, nRate);
    return true;
}

void mus_Mix(float* pMix, int nFrames, int nRate)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    static float fBlock[BLOCK * 2];
    static int   nLeft;                     // of the block
    static bool  bSound;

    while (nFrames > 0)
    {
        if (!nLeft)
        {
            bSound = Block(fBlock, nRate);
            nLeft = BLOCK;
        }
        int n = std::min(nFrames, nLeft);
        if (bSound)
            for (int i = 0; i < n * 2; i++)
                pMix[i] += fBlock[(BLOCK - nLeft) * 2 + i];
        pMix += n * 2;
        nLeft -= n;
        nFrames -= n;
    }
}

// ---- what the game's side calls ---------------------------------------------------------------------------------------------------

static int Keep(const ObjectPtr& p)
{
    if (!p)
        return 0;
    if (!p->nID)
        p->nID = s_nNextObject++;
    s_Objects[p->nID] = p;
    return p->nID;
}
template<class T> static std::shared_ptr<T> Find(int n)
{
    auto it = s_Objects.find(n);
    return it == s_Objects.end() ? nullptr : std::dynamic_pointer_cast<T>(it->second);
}

int mus_Load(int nKind, const void* pData, int nBytes, const int* pRefs, int nRefs)
{
    static const uint32_t s_nForms[] = { 0, ID("DLS "), ID("DMST"), ID("DMSG") };
    Refs refs;
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        for (int i = 0; i < nRefs; i++)
            refs.list.push_back(Find<Object>(pRefs[i]));
    }
    ObjectPtr p;
    Chunk     all{ 0, (uint32_t)nBytes, (const uint8_t*)pData, true };
    all.Each([&](const Chunk& c) {
        if (p || !c.bList || nKind < 1 || nKind > 3 || c.nID != s_nForms[nKind])
            return;
        p = nKind == MUS_COLLECTION ? LoadCollection(c) : nKind == MUS_STYLE ? LoadStyle(c, refs) : LoadSegment(c, refs);
    });
    std::lock_guard<std::mutex> lock(s_Lock);
    return Keep(p);
}

int mus_StyleBand(int nStyle, const unsigned short* pName)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    auto pStyle = Find<Style>(nStyle);
    if (pStyle)
        for (auto& b : pStyle->bands)
            if (SameName(b->name, (const char16_t*)pName))
                return Keep(b);
    return 0;
}

int mus_StyleMotif(int nStyle, const unsigned short* pName)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    auto pStyle = Find<Style>(nStyle);
    if (pStyle)
        for (size_t i = 0; i < pStyle->patterns.size(); i++)
        {
            const Pattern& m = pStyle->patterns[i];
            if (!(m.nKind & PATTERN_MOTIF) || !SameName(m.name, (const char16_t*)pName))
                continue;
            auto pSeg = std::make_shared<Segment>();
            pSeg->name = m.name;
            pSeg->nLength = m.nLength;
            pSeg->nRepeats = std::max(m.nRepeats, 0);
            pSeg->nResolution = m.nResolution;
            pSeg->nMotif = (int)i;
            pSeg->styles.push_back(StyleTrack{ 1, { StyleAt{ 0, pStyle } } });
            return Keep(pSeg);
        }
    return 0;
}

int mus_BandSegment(int nBand)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    auto pBand = Find<Band>(nBand);
    if (!pBand)
        return 0;
    auto pSeg = std::make_shared<Segment>();
    pSeg->name = pBand->name;
    pSeg->nLength = PPQ / 4;
    pSeg->bands.push_back(BandAt{ 0, pBand });
    return Keep(pSeg);
}

void mus_Free(int nObject)
{
    ObjectPtr p;                            // (let go of outside the lock)
    std::lock_guard<std::mutex> lock(s_Lock);
    auto it = s_Objects.find(nObject);
    if (it != s_Objects.end())
    {
        p = it->second;
        s_Objects.erase(it);
    }
}

int mus_Play(int nSegment, int nFlags)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    auto pSeg = Find<Segment>(nSegment);
    return pSeg ? Start(pSeg, (uint32_t)nFlags) : 0;
}

void mus_Stop(int nSegment, int nState, int nFlags)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    bool   bAll = !nSegment && !nState;
    double fAt = Boundary((uint32_t)nFlags & ~SEGF_DEFAULT, 0);
    auto   is = [&](const State& s) { return bAll || (nState ? s.nID == nState : s.pSeg->nID == nSegment); };

    for (size_t i = s_Primary.size(); i-- > 0;)
    {
        State& s = *s_Primary[i];
        if (!is(s))
            continue;
        if (!s.bStarted || fAt <= s_fNow)
        {
            Cut(s);
            s_Primary.erase(s_Primary.begin() + i);
        }
        else
        {
            s.fEnd = std::min(s.fEnd, fAt);
            s.bSaid = true;
        }
    }
    for (size_t i = s_Secondary.size(); i-- > 0;)
        if (is(*s_Secondary[i]))
        {
            Cut(*s_Secondary[i]);
            s_Secondary.erase(s_Secondary.begin() + i);
        }
    if (bAll && fAt <= s_fNow)
        ReleaseNotes(0);
    if (Log())
        fprintf(stderr, "music: %.1f stop %d %d, flags %x\n", s_fNow / PPQ, nSegment, nState, nFlags);
}

int mus_IsPlaying(int nSegment, int nState)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    for (auto* l : { &s_Primary, &s_Secondary })
        for (auto& s : *l)
            if (nState ? s->nID == nState : s->pSeg->nID == nSegment)
                return 1;
    return 0;
}

int mus_Notification(int* pState)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (s_Said.empty())
        return 0;
    auto n = s_Said.front();
    s_Said.pop_front();
    *pState = n.second;
    return n.first;
}

void mus_SetVolume(int nHundredthsOfDB)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    s_fVolume = nHundredthsOfDB <= -9600 ? 0 : powf(10, nHundredthsOfDB / 2000.0f);
}

void mus_SetReverb(int bOn, float fInGain, float fMix, float fTime, float fHighRatio)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    s_bReverb = bOn != 0;
    s_fReverb[0] = fInGain;
    s_fReverb[1] = fMix;
    s_fReverb[2] = fTime;
    s_fReverb[3] = fHighRatio;
}

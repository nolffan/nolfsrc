// nolfplat_miles.cpp -- the Miles Sound System calls the engine makes
// (mss32.dll, version 6.0i), on SDL's audio: a mixer of 2D samples, 3D
// samples and streams, decoders for what the game's .wav files hold (PCM,
// IMA ADPCM, MP3), and those of Miles' filter plug-ins that the game's
// Attributes\SoundFilters.txt puts in its levels.
//
// The engine works out a sound's distance and direction itself and sets a
// 2D sample's volume and pan, unless the player picked a 3D provider: then
// Miles is given positions relative to the listener.
//
// The volume scale is a straight one, as in that version (0 to 127).
//
// AIL_lock and AIL_unlock do nothing: each call here takes the mixer's own
// lock for as long as it needs it, and the engine leaves an unlock without
// a lock in some of its error paths.

#include "nolfplat.h"
#include "nolfplat_music.h"

#include <SDL.h>

#include <algorithm>
#include <math.h>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "../third_party/minimp3.h"

extern "C" BOOL ReadFile(HANDLE h, void* pBuf, DWORD n, DWORD* pRead, void*);
extern "C" DWORD SetFilePointer(HANDLE h, LONG nDist, LONG* pHigh, DWORD nMethod);
#ifndef FILE_BEGIN
#define FILE_BEGIN   0
#define FILE_CURRENT 1
#endif

enum { SMP_FREE = 1, SMP_DONE = 2, SMP_PLAYING = 4, SMP_STOPPED = 8 };
enum { FMT_PCM = 1, FMT_ADPCM = 0x11, FMT_MP3 = 0x55 };
static const float PI = 3.14159265f;

// ---- what plays: a sound's data, decoded as it is needed -------------------------------------

struct Source {
    int            nFormat, nChannels, nBits;
    uint32_t       nRate, nBlock;       // nBlock: an ADPCM block
    uint32_t       nBytes;              // of the data
    uint32_t       nFrames;             // of the sound; an estimate for MP3
    const uint8_t* pMem;                // the data, or
    HANDLE         hFile;               // the file it is read from,
    uint32_t       nFileBase;           // at this place

    uint32_t             nSrcPos;       // how much of the data was taken
    std::vector<uint8_t> raw;           // read, not yet decoded (files, MP3)
    std::vector<int16_t> out;           // decoded, interleaved,
    int64_t              nOutBase;      // from this frame on
    bool                 bEnd;          // nothing after that
    mp3dec_t             mp3;

    Source() { Clear(); }
    void Clear()
    {
        nFormat = nChannels = nBits = 0;
        nRate = nBlock = nBytes = nFrames = nFileBase = 0;
        pMem = NULL;
        hFile = NULL;
        Rewind();
    }
    bool Valid() const { return nChannels > 0 && (pMem || hFile); }

    void Rewind()
    {
        nSrcPos = 0;
        nOutBase = 0;
        bEnd = false;
        raw.clear();
        out.clear();
        mp3dec_init(&mp3);
        if (hFile)
            SetFilePointer(hFile, (LONG)nFileBase, NULL, FILE_BEGIN);
    }

    // Up to n more bytes of the data into raw.
    bool Fill(size_t n)
    {
        uint32_t nLeft = nBytes - nSrcPos;
        if (n > nLeft)
            n = nLeft;
        if (!n)
            return false;
        size_t at = raw.size();
        raw.resize(at + n);
        DWORD nGot = (DWORD)n;
        if (pMem)
            memcpy(&raw[at], pMem + nSrcPos, n);
        else if (!ReadFile(hFile, &raw[at], (DWORD)n, &nGot, NULL))
            nGot = 0;
        raw.resize(at + nGot);
        nSrcPos += nGot;
        if (!nGot)
            nBytes = nSrcPos;               // the file ends early
        return nGot > 0;
    }

    void Decode();

    // One frame, or false after the end.
    bool Frame(int64_t f, float* pL, float* pR)
    {
        if (nFormat == FMT_PCM && pMem)     // the usual sound: straight from memory
        {
            if (f >= nFrames)
                return false;
            if (nBits == 8)
            {
                const uint8_t* p = pMem + f * nChannels;
                *pL = (p[0] - 128) / 128.0f;
                *pR = nChannels > 1 ? (p[1] - 128) / 128.0f : *pL;
            }
            else
            {
                int16_t s[2];
                memcpy(s, pMem + f * nChannels * 2, nChannels > 1 ? 4 : 2);
                *pL = s[0] / 32768.0f;
                *pR = nChannels > 1 ? s[1] / 32768.0f : *pL;
            }
            return true;
        }
        if (f < nOutBase)
            Rewind();
        while (f >= nOutBase + (int64_t)(out.size() / nChannels) && !bEnd)
        {
            // keep a little behind the place being played
            size_t nHave = out.size() / nChannels;
            if (nHave > 65536)
            {
                size_t nDrop = nHave - 8192;
                out.erase(out.begin(), out.begin() + nDrop * nChannels);
                nOutBase += nDrop;
            }
            Decode();
        }
        int64_t i = f - nOutBase;
        if (i < 0 || i >= (int64_t)(out.size() / nChannels))
            return false;
        *pL = out[i * nChannels] / 32768.0f;
        *pR = nChannels > 1 ? out[i * nChannels + 1] / 32768.0f : *pL;
        return true;
    }

    // The frame a byte of the data belongs to: where loops are given.
    int64_t FrameOfByte(uint32_t n) const
    {
        if (nFormat == FMT_PCM)
            return n / (nChannels * nBits / 8);
        return nBytes ? (int64_t)((double)n / nBytes * nFrames) : 0;
    }
};

static const int s_ImaStep[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
    118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
    6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767 };
static const int s_ImaIndex[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static uint32_t ImaFrames(uint32_t nBytes, uint32_t nBlock, int nChannels)
{
    uint32_t n = nBytes / nBlock * ((nBlock - 4 * nChannels) * 2 / nChannels + 1), nRest = nBytes % nBlock;
    if (nRest > (uint32_t)(4 * nChannels))
        n += (nRest - 4 * nChannels) / (4 * nChannels) * 8 + 1;
    return n;
}

// Microsoft's IMA ADPCM block: each channel's first sample and step, then
// four bytes (eight samples) of each channel in turn.
static void ImaBlock(const uint8_t* p, size_t n, int nChannels, std::vector<int16_t>& out)
{
    if (n < (size_t)(4 * nChannels))
        return;
    int v[2], idx[2];
    for (int c = 0; c < nChannels; c++)
    {
        v[c] = (int16_t)(p[c * 4] | p[c * 4 + 1] << 8);
        idx[c] = p[c * 4 + 2] > 88 ? 88 : p[c * 4 + 2];
        out.push_back((int16_t)v[c]);
    }
    p += 4 * nChannels;
    size_t nGroups = (n - 4 * nChannels) / (4 * nChannels), at = out.size();
    out.resize(at + nGroups * 8 * nChannels);
    for (size_t g = 0; g < nGroups; g++)
        for (int c = 0; c < nChannels; c++)
            for (int i = 0; i < 8; i++)
            {
                int nib = p[(g * nChannels + c) * 4 + i / 2] >> (i & 1 ? 4 : 0) & 15;
                int step = s_ImaStep[idx[c]];
                int d = step >> 3;
                if (nib & 1) d += step >> 2;
                if (nib & 2) d += step >> 1;
                if (nib & 4) d += step;
                v[c] += nib & 8 ? -d : d;
                v[c] = v[c] > 32767 ? 32767 : v[c] < -32768 ? -32768 : v[c];
                idx[c] += s_ImaIndex[nib & 7];
                idx[c] = idx[c] < 0 ? 0 : idx[c] > 88 ? 88 : idx[c];
                out[at + (g * 8 + i) * nChannels + c] = (int16_t)v[c];
            }
}

void Source::Decode()
{
    if (nFormat == FMT_MP3)
    {
        if (raw.size() < 8192)
            Fill(16384);
        int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
        mp3dec_frame_info_t info;
        int n = raw.empty() ? 0 : mp3dec_decode_frame(&mp3, &raw[0], (int)raw.size(), pcm, &info);
        if (raw.empty() || (!info.frame_bytes && nSrcPos >= nBytes))
        {
            bEnd = true;
            return;
        }
        raw.erase(raw.begin(), raw.begin() + info.frame_bytes);
        if (n && info.channels == nChannels)
            out.insert(out.end(), pcm, pcm + n * nChannels);
    }
    else if (nFormat == FMT_ADPCM)
    {
        if (!Fill(nBlock))
        {
            bEnd = true;
            return;
        }
        ImaBlock(&raw[0], raw.size(), nChannels, out);
        raw.clear();
    }
    else if (!Fill(32768))                  // PCM from a file
        bEnd = true;
    else
    {
        size_t nSize = nBits / 8, n = raw.size() / (nSize * nChannels) * nChannels, at = out.size();
        out.resize(at + n);
        if (nBits == 8)
            for (size_t i = 0; i < n; i++)
                out[at + i] = (int16_t)((raw[i] - 128) << 8);
        else if (n)
            memcpy(&out[at], &raw[0], n * 2);
        raw.erase(raw.begin(), raw.begin() + n * nSize);
    }
}

static uint32_t rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t rd16(const uint8_t* p) { return p[0] | p[1] << 8; }

// A .wav: in memory (an image the engine loaded, its length only in its own
// header) or the open file from where it stands.
static bool OpenWave(Source* s, const uint8_t* pMem, HANDLE hFile)
{
    s->Clear();
    uint32_t nPos = 0, nStart = hFile ? SetFilePointer(hFile, 0, NULL, FILE_CURRENT) : 0;
    uint8_t b[24];
    auto Read = [&](uint32_t at, uint32_t n) -> bool {
        if (pMem)
        {
            memcpy(b, pMem + at, n);
            return true;
        }
        DWORD got = 0;
        SetFilePointer(hFile, (LONG)(nStart + at), NULL, FILE_BEGIN);
        return ReadFile(hFile, b, n, &got, NULL) && got == n;
    };
    if (!Read(0, 12) || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4))
        return false;
    uint32_t nEnd = rd32(b + 4) + 8, nAvg = 0, nFact = 0;
    for (nPos = 12; nPos + 8 <= nEnd;)
    {
        if (!Read(nPos, 8))
            return false;
        uint32_t nSize = rd32(b + 4);
        bool bFmt = !memcmp(b, "fmt ", 4), bFact = !memcmp(b, "fact", 4), bData = !memcmp(b, "data", 4);
        if (bFmt && nSize >= 16 && Read(nPos + 8, 16))
        {
            s->nFormat = rd16(b);
            s->nChannels = rd16(b + 2);
            s->nRate = rd32(b + 4);
            nAvg = rd32(b + 8);
            s->nBlock = rd16(b + 12);
            s->nBits = rd16(b + 14);
        }
        else if (bFact && nSize >= 4 && Read(nPos + 8, 4))
            nFact = rd32(b);
        else if (bData)
        {
            s->nBytes = nSize;
            break;
        }
        nPos += 8 + nSize + (nSize & 1);
    }
    bool bOK = s->nBytes && (s->nChannels == 1 || s->nChannels == 2);
    if (s->nFormat == FMT_PCM)
    {
        bOK = bOK && (s->nBits == 8 || s->nBits == 16);
        if (bOK)
            s->nFrames = s->nBytes / (s->nChannels * s->nBits / 8);
    }
    else if (s->nFormat == FMT_ADPCM)
    {
        bOK = bOK && s->nBits == 4 && s->nBlock > (uint32_t)(4 * s->nChannels);
        if (bOK)
            s->nFrames = ImaFrames(s->nBytes, s->nBlock, s->nChannels);
    }
    else if (s->nFormat == FMT_MP3)
        s->nFrames = nFact ? nFact : nAvg ? (uint32_t)((double)s->nBytes * s->nRate / nAvg) : 0;
    else
        bOK = false;
    if (!bOK)
    {
        s->Clear();
        return false;
    }
    if (pMem)
        s->pMem = pMem + nPos + 8;
    else
    {
        s->hFile = hFile;
        s->nFileBase = nStart + nPos + 8;
    }
    s->Rewind();
    return true;
}

// ---- filters ---------------------------------------------------------------------------------

struct FilterParam { const char* pName; float fDefault; };
struct FilterType {
    const char* pName;
    enum Kind { LOWPASS, HIGHPASS, RESONATOR, RINGMOD, STEREODELAY, MONODELAY, REVERB } eKind;
    FilterParam params[8];
};

// The rest of Miles' own (chorus, flange, phaser...) are in the attribute
// file's list but in no level: a sound asked to use one plays plain.
static const FilterType s_Filters[] = {
    { "LowPass Filter", FilterType::LOWPASS, { { "LowPass Cutoff", 22050 } } },
    { "HighPass Filter", FilterType::HIGHPASS, { { "HighPass Cutoff", 20 } } },
    { "Resonator EQ Filter", FilterType::RESONATOR, { { "Resonator Center", 1000 }, { "Resonator Width", 200 } } },
    { "Ring Modulator Filter", FilterType::RINGMOD,
      { { "Ring Mod Mix", 0.5f }, { "Ring Mod Mode", 1 }, { "Ring Mod Freq", 2 } } },
    { "Stereo Delay Filter", FilterType::STEREODELAY,
      { { "Stereo Delay Mix", 0.5f }, { "Stereo Delay Feedback", 0.5f }, { "Stereo Delay TimeL", 200 },
        { "Stereo Delay TimeR", 250 } } },
    { "Mono Delay Filter", FilterType::MONODELAY,
      { { "Mono Delay Mix", 0.5f }, { "Mono Delay Feedback", 0.5f }, { "Mono Delay Time", 200 } } },
    { "Reverb1 Filter", FilterType::REVERB, { { "Reverb Mix", 0.2f }, { "Reverb Time", 200 } } },
    { "Reverb2 Filter", FilterType::REVERB,
      { { "Reverb Mix", 0.3f }, { "Reverb Time", 3000 }, { "Reverb PreDelay", 0 } } },
    { "Reverb3 Filter", FilterType::REVERB,
      { { "Reverb Mix", 0.2f }, { "Reverb Time", 1500 }, { "Reverb PreDelay", 0 }, { "Lowpass Cutoff", 22050 },
        { "Reverb Damping", 5000 }, { "Reverb Quality", 0 }, { "Reverb EAX Environment", 0 } } },
};
static const int NUM_FILTERS = sizeof(s_Filters) / sizeof(s_Filters[0]);

struct Delay {
    std::vector<float> buf;
    size_t at;
    Delay() : at(0) {}
    void Size(size_t n)
    {
        buf.assign(n < 1 ? 1 : n, 0.0f);
        at = 0;
    }
    float Get() const { return buf[at]; }
    void Put(float v)
    {
        buf[at] = fabsf(v) < 1e-15f ? 0.0f : v;     // no denormals
        if (++at == buf.size())
            at = 0;
    }
};

struct Filter {
    const FilterType* pType;
    float f[8];
    bool  bDirty;
    float b0, b1, b2, a1, a2, z[2][2];              // a biquad
    float fPhase;
    Delay line[2], comb[2][4], pass[2][2];
    float fComb[4];

    explicit Filter(const FilterType* t) : pType(t), bDirty(true), fPhase(0)
    {
        for (int i = 0; i < 8; i++)
            f[i] = t->params[i].fDefault;
        memset(z, 0, sizeof(z));
    }

    void Setup(float fRate)
    {
        bDirty = false;
        switch (pType->eKind)
        {
        case FilterType::LOWPASS:
        case FilterType::HIGHPASS:
        case FilterType::RESONATOR:
        {
            bool bRes = pType->eKind == FilterType::RESONATOR;
            float fc = std::min(std::max(f[0], 10.0f), fRate * 0.45f);
            float q = bRes ? fc / std::max(f[1], 1.0f) : 0.7071f;
            float w = 2 * PI * fc / fRate, c = cosf(w), al = sinf(w) / (2 * q), a0 = 1 + al;
            if (bRes)
                b0 = al, b1 = 0, b2 = -al;
            else if (pType->eKind == FilterType::LOWPASS)
                b0 = b2 = (1 - c) / 2, b1 = 1 - c;
            else
                b0 = b2 = (1 + c) / 2, b1 = -(1 + c);
            b0 /= a0, b1 /= a0, b2 /= a0;
            a1 = -2 * c / a0, a2 = (1 - al) / a0;
            break;
        }
        case FilterType::STEREODELAY:
        case FilterType::MONODELAY:
            for (int c = 0; c < 2; c++)
            {
                float ms = std::min(std::max(f[pType->eKind == FilterType::STEREODELAY ? 2 + c : 2], 1.0f), 2000.0f);
                size_t n = (size_t)(ms * fRate / 1000);
                if (line[c].buf.size() != n)
                    line[c].Size(n);
            }
            break;
        case FilterType::REVERB:
        {
            // Schroeder's: four combs that die away in the asked time, then
            // two all-passes; a little apart for the two ears
            static const float s_Ms[4] = { 29.7f, 37.1f, 41.1f, 43.7f };
            float fTime = std::min(std::max(f[1], 10.0f), 10000.0f);
            float fSize = std::min(1.0f, std::max(0.15f, fTime / 1000));   // a short one is a small room
            for (int i = 0; i < 4; i++)
            {
                for (int c = 0; c < 2; c++)
                {
                    size_t n = (size_t)((s_Ms[i] + c * 0.7f) * fSize * fRate / 1000);
                    if (comb[c][i].buf.size() != n)
                        comb[c][i].Size(n);
                }
                fComb[i] = powf(10.0f, -3.0f * s_Ms[i] * fSize / fTime);
            }
            for (int c = 0; c < 2; c++)
                if (pass[c][0].buf.empty())
                {
                    pass[c][0].Size((size_t)(fRate * 0.0050f));
                    pass[c][1].Size((size_t)(fRate * 0.0017f));
                }
            break;
        }
        default:
            break;
        }
    }

    void Run(float* p, int nFrames, float fRate)
    {
        if (bDirty)
            Setup(fRate);
        for (int i = 0; i < nFrames; i++)
        {
            for (int c = 0; c < 2; c++)
            {
                float x = p[i * 2 + c], y = x;
                switch (pType->eKind)
                {
                case FilterType::LOWPASS:
                case FilterType::HIGHPASS:
                case FilterType::RESONATOR:
                    y = b0 * x + z[c][0];
                    z[c][0] = b1 * x - a1 * y + z[c][1] + 1e-20f;
                    z[c][1] = b2 * x - a2 * y;
                    break;
                case FilterType::RINGMOD:
                    y = x * (1 - f[0]) + x * f[0] * sinf(fPhase);
                    break;
                case FilterType::STEREODELAY:
                case FilterType::MONODELAY:
                {
                    float d = line[c].Get();
                    line[c].Put(x + d * std::min(f[1], 0.95f));
                    y = x * (1 - f[0]) + d * f[0];
                    break;
                }
                case FilterType::REVERB:
                {
                    float w = 0;
                    for (int k = 0; k < 4; k++)
                    {
                        float d = comb[c][k].Get();
                        comb[c][k].Put(x + d * fComb[k]);
                        w += d;
                    }
                    for (int k = 0; k < 2; k++)
                    {
                        float d = pass[c][k].Get(), v = w + d * 0.7f;
                        pass[c][k].Put(v);
                        w = d - v * 0.7f;
                    }
                    y = x * (1 - f[0]) + w * f[0];
                    break;
                }
                }
                p[i * 2 + c] = y;
            }
            fPhase += 2 * PI * f[2] / fRate;
            if (fPhase > 2 * PI)
                fPhase -= 2 * PI;
        }
    }

    int Param(const char* pName) const
    {
        for (int i = 0; i < 8 && pType->params[i].pName; i++)
            if (!strcasecmp(pType->params[i].pName, pName))
                return i;
        return -1;
    }
};

// ---- voices ----------------------------------------------------------------------------------

struct Obj3D {              // a 3D sample or the listener
    float pos[3], vel[3], face[3], up[3];
    Obj3D()
    {
        memset(this, 0, sizeof(*this));
        face[2] = up[1] = 1;
    }
};

struct Voice : Obj3D {
    bool     b3D;
    int      nStatus;
    Source   src;
    double   fPos;                      // in frames of the sound
    int      nRate;                     // its frames a second
    int      nVolume, nPan;             // 0..127, 64 the middle
    int      nLoops;                    // times left to play; 0: for ever
    int64_t  nLoopStart, nLoopEnd;      // frames; -1: the end
    int      nType;                     // set_sample_type's format
    float    fMin, fMax, fObstruct, fOcclude;
    Filter*  pFilter;
    uint32_t user[8];
    float    gL, gR;                    // the gains last mixed with,
    bool     bGain;                     // if there are any

    Voice() : b3D(false), nStatus(SMP_DONE), pFilter(NULL)
    {
        memset(user, 0, sizeof(user));
        Init();
    }
    ~Voice() { delete pFilter; }

    void Init()
    {
        nStatus = SMP_DONE;
        src.Clear();
        fPos = 0;
        nRate = 11025;
        nVolume = 100;
        nPan = 64;
        nLoops = 1;
        nLoopStart = 0;
        nLoopEnd = -1;
        nType = 0;
        fMin = 1;
        fMax = 200;
        fObstruct = fOcclude = 0;
        delete pFilter;
        pFilter = NULL;
        bGain = false;
    }
    void Play()
    {
        if (nStatus != SMP_PLAYING)
            bGain = false;
        nStatus = SMP_PLAYING;
    }
    void Loop(int nStart, int nEnd)
    {
        nLoopStart = src.FrameOfByte(nStart < 0 ? 0 : nStart);
        nLoopEnd = nEnd < 0 ? -1 : src.FrameOfByte(nEnd);
        if (nLoopEnd >= 0 && nLoopEnd <= nLoopStart)
            nLoopEnd = nLoopStart + 1;
    }
};

struct Provider3D { const char* pName; };
static Provider3D s_Providers[] = {
    { "Miles 2D Stereo Positional Audio" },
    { "Microsoft DirectSound3D software emulation" },
    { "Microsoft DirectSound3D hardware support" },
};

static std::recursive_mutex s_Lock;             // the mixer's
#define LOCK std::lock_guard<std::recursive_mutex> lock_(s_Lock)
static std::set<Voice*>  s_Voices;
static Obj3D             s_Listener;
static SDL_AudioDeviceID s_nDevice;
static int               s_nOutRate = 44100;
static int               s_nMaster = 127;
static std::map<uint32_t, int> s_Prefs;
static std::map<void*, size_t> s_Mem;           // AIL_mem_alloc_lock's blocks
static char              s_Driver;              // its address is the HDIGDRIVER

static inline Voice* V(void* h)
{
    std::set<Voice*>::iterator it = s_Voices.find((Voice*)h);
    return it == s_Voices.end() ? NULL : *it;
}

static void Gains(const Voice* v, float* pL, float* pR)
{
    float g = std::min(std::max(v->nVolume, 0), 127) / 127.0f, p = v->nPan / 127.0f;
    if (v->nPan == 64)
        p = 0.5f;
    if (v->b3D)
    {
        const float* l = s_Listener.face;
        const float* u = s_Listener.up;
        float d[3] = { v->pos[0] - s_Listener.pos[0], v->pos[1] - s_Listener.pos[1], v->pos[2] - s_Listener.pos[2] };
        float r[3] = { u[1] * l[2] - u[2] * l[1], u[2] * l[0] - u[0] * l[2], u[0] * l[1] - u[1] * l[0] };
        float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        // DirectSound's fall-off: half at twice the nearest distance, and no
        // further than the farthest
        float at = std::min(std::max(dist, v->fMin), std::max(v->fMax, v->fMin));
        g *= at > 0 ? v->fMin / at : 1;
        g *= (1 - 0.6f * v->fObstruct) * (1 - 0.6f * v->fOcclude);
        p = 0.5f;
        if (dist > 0.001f)
            p += 0.4f * (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]) / dist;
    }
    *pL = g * std::min(1.0f, 2 * (1 - p));
    *pR = g * std::min(1.0f, 2 * p);
}

// One voice's next frames, added to the mix.
static void MixVoice(Voice* v, float* pMix, float* pTmp, int nFrames)
{
    float gL, gR;
    Gains(v, &gL, &gR);
    if (!v->bGain)
    {
        v->gL = gL;
        v->gR = gR;
        v->bGain = true;
    }
    // glide to a new volume over the block: no clicks
    float dL = (gL - v->gL) / nFrames, dR = (gR - v->gR) / nFrames;
    double step = (double)v->nRate / s_nOutRate;
    bool bEnd = false;
    int64_t have = -1;
    float a[2] = { 0, 0 }, b[2] = { 0, 0 };
    for (int i = 0; i < nFrames; i++)
    {
        float l = 0, r = 0;
        if (!bEnd && v->src.Valid())
        {
            int64_t f = (int64_t)v->fPos;
            if (f != have)
            {
                bool bPast = v->nLoopEnd >= 0 && v->nLoops != 1 && f >= v->nLoopEnd;
                if (bPast || !v->src.Frame(f, &a[0], &a[1]))
                {
                    if (v->nLoops == 1 || (!bPast && f == 0))
                        bEnd = true;
                    else
                    {
                        if (v->nLoops > 1)
                            v->nLoops--;
                        v->fPos = (double)v->nLoopStart + (v->fPos - f);
                        f = (int64_t)v->fPos;
                        if (!v->src.Frame(f, &a[0], &a[1]))
                        {
                            // a loop of the very end of a sound whose length
                            // was a guess (MP3): its last frame will do
                            a[0] = a[1] = 0;
                        }
                    }
                }
                if (!bEnd && !v->src.Frame(f + 1, &b[0], &b[1]))
                    b[0] = a[0], b[1] = a[1];
                have = f;
            }
            if (!bEnd)
            {
                float t = (float)(v->fPos - f);
                l = a[0] + (b[0] - a[0]) * t;
                r = a[1] + (b[1] - a[1]) * t;
                v->fPos += step;
            }
        }
        v->gL += dL;
        v->gR += dR;
        pTmp[i * 2] = l * v->gL;
        pTmp[i * 2 + 1] = r * v->gR;
    }
    v->gL = gL;
    v->gR = gR;
    // after the volume, so that a filter's echoes go on when a sound that
    // has ended is turned down to nothing (the engine's way of letting go)
    if (v->pFilter)
        v->pFilter->Run(pTmp, nFrames, (float)s_nOutRate);
    for (int i = 0; i < nFrames * 2; i++)
        pMix[i] += pTmp[i];
    if (bEnd)
        v->nStatus = SMP_DONE;
}

static void SDLCALL Mix(void*, Uint8* pOut, int nBytes)
{
    static std::vector<float> mix, tmp;
    int nFrames = nBytes / 4;
    mix.assign(nFrames * 2, 0.0f);
    tmp.resize(nFrames * 2);
    float g;
    {
        LOCK;
        for (std::set<Voice*>::iterator it = s_Voices.begin(); it != s_Voices.end(); ++it)
            if ((*it)->nStatus == SMP_PLAYING)
                MixVoice(*it, &mix[0], &tmp[0], nFrames);
        g = s_nMaster / 127.0f;
    }
    for (int i = 0; i < nFrames * 2; i++)
        mix[i] *= g;
    mus_Mix(&mix[0], nFrames, s_nOutRate);  // (the sounds' volume is not the music's)
    int16_t* p = (int16_t*)pOut;
    for (int i = 0; i < nFrames * 2; i++)
    {
        float x = mix[i] * 32767;
        p[i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
    }
}

// ---- the calls: start-up, memory, preferences ------------------------------------------------

#define API extern "C"

API int  AIL_startup() { return 1; }
API void AIL_lock() {}
API void AIL_unlock() {}
API unsigned int AIL_ms_count() { return GetTickCount(); }

API void AIL_shutdown()
{
    if (s_nDevice)
        SDL_CloseAudioDevice(s_nDevice);        // (waits for Mix: not under the lock)
    s_nDevice = 0;
    LOCK;
    for (std::set<Voice*>::iterator it = s_Voices.begin(); it != s_Voices.end(); ++it)
        delete *it;
    s_Voices.clear();
}

API unsigned int AIL_set_preference(unsigned int n, int nValue)
{
    LOCK;
    int nOld = s_Prefs[n];
    s_Prefs[n] = nValue;
    return (unsigned int)nOld;
}
API int AIL_get_preference(unsigned int n)
{
    LOCK;
    return s_Prefs[n];
}

API void* AIL_mem_alloc_lock(unsigned int nSize)
{
    void* p = plat_Malloc(nSize ? nSize : 1);
    LOCK;
    s_Mem[p] = nSize;
    return p;
}
API void AIL_mem_free_lock(void* p)
{
    if (!p)
        return;
    {
        // A sound let go of with its filter still ringing may point here.
        LOCK;
        std::map<void*, size_t>::iterator it = s_Mem.find(p);
        if (it != s_Mem.end())
        {
            const uint8_t* a = (const uint8_t*)p;
            for (std::set<Voice*>::iterator v = s_Voices.begin(); v != s_Voices.end(); ++v)
                if ((*v)->src.pMem >= a && (*v)->src.pMem < a + it->second)
                    (*v)->src.Clear();
            s_Mem.erase(it);
        }
    }
    plat_Free(p);
}

// 0 is success
API int AIL_waveOutOpen(void** phDig, void*, int, void*)
{
    if (phDig)
        *phDig = &s_Driver;
    if (s_nDevice)
        return 0;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
    {
        plat_Log("nolf: no sound: %s", SDL_GetError());
        return 1;
    }
    SDL_AudioSpec want, got;
    memset(&want, 0, sizeof(want));
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = Mix;
    s_nDevice = SDL_OpenAudioDevice(NULL, 0, &want, &got, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (!s_nDevice)
    {
        plat_Log("nolf: no sound: %s", SDL_GetError());
        return 1;
    }
    s_nOutRate = got.freq;
    static bool s_bSaid;
    if (!s_bSaid)
        plat_Log("nolf: sound through %s at %d Hz", SDL_GetCurrentAudioDriver(), got.freq);
    s_bSaid = true;
    SDL_PauseAudioDevice(s_nDevice, 0);
    return 0;
}
API void AIL_waveOutClose(void*)
{
    if (s_nDevice)
        SDL_CloseAudioDevice(s_nDevice);
    s_nDevice = 0;
}
API int AIL_digital_handle_release(void*)
{
    if (s_nDevice)
        SDL_PauseAudioDevice(s_nDevice, 1);
    return 1;
}
API int AIL_digital_handle_reacquire(void*)
{
    if (s_nDevice)
        SDL_PauseAudioDevice(s_nDevice, 0);
    return 1;
}
API void AIL_set_digital_master_volume(void*, int n)
{
    LOCK;
    s_nMaster = std::min(std::max(n, 0), 127);
}
API int AIL_digital_master_volume(void*) { return s_nMaster; }

// ---- decoding up front -----------------------------------------------------------------------

struct AILSOUNDINFO {
    int32_t     format;
    NOLF_PTR(const void) data_ptr;
    uint32_t    data_len;
    uint32_t    rate;
    int32_t     bits;
    int32_t     channels;
    uint32_t    samples;
    uint32_t    block_size;
    NOLF_PTR(const void) initial_ptr;
};

// 16-bit samples as a .wav in Miles' memory, for the engine to free
static int ToWave(const std::vector<int16_t>& pcm, int nChannels, uint32_t nRate, void** ppOut, uint32_t* pnOut)
{
    uint32_t n = (uint32_t)pcm.size() * 2;
    if (!n)
        return 0;
    uint8_t* p = (uint8_t*)AIL_mem_alloc_lock(44 + n);
    uint32_t h[11] = { 0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, (uint32_t)(1 | nChannels << 16), nRate,
                       nRate * nChannels * 2, (uint32_t)(nChannels * 2 | 16 << 16), 0x61746164, n };
    memcpy(p, h, 44);
    memcpy(p + 44, &pcm[0], n);
    *ppOut = p;
    if (pnOut)
        *pnOut = 44 + n;
    return 1;
}

API int AIL_decompress_ADPCM(const AILSOUNDINFO* i, void** ppOut, uint32_t* pnOut)
{
    std::vector<int16_t> pcm;
    if (!i || i->channels < 1 || i->channels > 2 || i->block_size <= (uint32_t)(4 * i->channels))
        return 0;
    for (uint32_t at = 0; at < i->data_len; at += i->block_size)
        ImaBlock((const uint8_t*)(const void*)i->data_ptr + at, std::min(i->block_size, i->data_len - at), i->channels, pcm);
    return ToWave(pcm, i->channels, i->rate, ppOut, pnOut);
}

API int AIL_decompress_ASI(const void* pIn, uint32_t nIn, const char*, void** ppOut, uint32_t* pnOut, void*)
{
    std::vector<int16_t> pcm;
    mp3dec_t dec;
    mp3dec_init(&dec);
    const uint8_t* p = (const uint8_t*)pIn;
    int nChannels = 0, nRate = 0;
    while (nIn)
    {
        int16_t buf[MINIMP3_MAX_SAMPLES_PER_FRAME];
        mp3dec_frame_info_t info;
        int n = mp3dec_decode_frame(&dec, p, (int)nIn, buf, &info);
        if (!info.frame_bytes)
            break;
        if (n && !nChannels)
        {
            nChannels = info.channels;
            nRate = info.hz;
        }
        if (n && info.channels == nChannels)
            pcm.insert(pcm.end(), buf, buf + n * nChannels);
        p += info.frame_bytes;
        nIn -= info.frame_bytes;
    }
    return nChannels ? ToWave(pcm, nChannels, nRate, ppOut, pnOut) : 0;
}

// ---- 2D samples ------------------------------------------------------------------------------

static Voice* NewVoice(bool b3D)
{
    LOCK;
    Voice* v = new Voice;
    v->b3D = b3D;
    s_Voices.insert(v);
    return v;
}
static void FreeVoice(void* h)
{
    LOCK;
    if (Voice* v = V(h))
    {
        s_Voices.erase(v);
        delete v;
    }
}
#define VOICE(h) LOCK; Voice* v = V(h); if (!v) return
#define VOICE0(h) LOCK; Voice* v = V(h); if (!v) return 0

API void* AIL_allocate_sample_handle(void*) { return NewVoice(false); }
API void  AIL_release_sample_handle(void* h) { FreeVoice(h); }
API void  AIL_init_sample(void* h) { VOICE(h); v->Init(); }
API void  AIL_set_sample_type(void* h, int nFormat, unsigned int) { VOICE(h); v->nType = nFormat; }

API void AIL_set_sample_address(void* h, const void* pData, uint32_t nLen)
{
    VOICE(h);
    Source& s = v->src;
    s.Clear();
    s.nFormat = FMT_PCM;
    s.nBits = v->nType & 1 ? 16 : 8;
    s.nChannels = v->nType & 2 ? 2 : 1;
    s.nBytes = nLen;
    s.nFrames = nLen / (s.nChannels * s.nBits / 8);
    s.pMem = (const uint8_t*)pData;
    v->fPos = 0;
}
API int AIL_set_sample_file(void* h, const void* pImage, int)
{
    VOICE0(h);
    v->fPos = 0;
    if (!pImage || !OpenWave(&v->src, (const uint8_t*)pImage, NULL))
        return 0;
    v->nRate = (int)v->src.nRate;
    return 1;
}
API void AIL_set_sample_volume(void* h, int n) { VOICE(h); v->nVolume = n; }
API int  AIL_sample_volume(void* h) { VOICE0(h); return v->nVolume; }
API void AIL_set_sample_pan(void* h, int n) { VOICE(h); v->nPan = std::min(std::max(n, 0), 127); }
API int  AIL_sample_pan(void* h) { VOICE0(h); return v->nPan; }
API void AIL_set_sample_playback_rate(void* h, int n) { VOICE(h); v->nRate = n > 0 ? n : 1; }
API void AIL_set_sample_loop_count(void* h, int n) { VOICE(h); v->nLoops = n < 0 ? 0 : n; }
API void AIL_set_sample_loop_block(void* h, int nStart, int nEnd) { VOICE(h); v->Loop(nStart, nEnd); }
API void AIL_set_sample_ms_position(void* h, int n) { VOICE(h); v->fPos = floor((double)n * v->nRate / 1000); }
API void AIL_resume_sample(void* h) { VOICE(h); if (v->src.Valid()) v->Play(); }
API void AIL_stop_sample(void* h) { VOICE(h); if (v->nStatus == SMP_PLAYING) v->nStatus = SMP_STOPPED; }
API void AIL_set_sample_user_data(void* h, unsigned int i, uint32_t n) { VOICE(h); if (i < 8) v->user[i] = n; }
API unsigned int AIL_sample_user_data(void* h, unsigned int i) { VOICE0(h); return i < 8 ? v->user[i] : 0; }
// the reverb of a sound card's driver, which the engine never finds
API void AIL_set_sample_reverb(void*, float, float, float) {}

// ---- filters ---------------------------------------------------------------------------------

API int AIL_enumerate_filters(uint32_t* pNext, const FilterType** ppDest, const char** ppName)
{
    if (*pNext >= (uint32_t)NUM_FILTERS)
        return 0;
    *ppDest = &s_Filters[*pNext];
    *ppName = s_Filters[*pNext].pName;
    ++*pNext;
    return 1;
}

struct RIBENTRY { int nType; NOLF_PTR(const char) pName; uint32_t nToken; int nSubType; };
API int AIL_enumerate_filter_sample_attributes(const FilterType* t, uint32_t* pNext, RIBENTRY* pDest)
{
    if (!t || *pNext >= 8 || !t->params[*pNext].pName)
        return 0;
    pDest->nType = 1;               // an attribute, not a function
    pDest->pName = t->params[*pNext].pName;
    pDest->nToken = *pNext;
    pDest->nSubType = 3;            // a float
    ++*pNext;
    return 1;
}
API void* AIL_set_sample_processor(void* h, int, const FilterType* t)
{
    VOICE0(h);
    void* pOld = v->pFilter ? (void*)v->pFilter->pType : NULL;
    delete v->pFilter;
    v->pFilter = t ? new Filter(t) : NULL;
    return pOld;
}
API void AIL_set_filter_sample_preference(void* h, const char* pName, const float* pValue)
{
    VOICE(h);
    int i = v->pFilter ? v->pFilter->Param(pName) : -1;
    if (i >= 0)
    {
        v->pFilter->f[i] = *pValue;
        v->pFilter->bDirty = true;
    }
}
API int AIL_filter_sample_attribute(void* h, const char* pName, float* pValue)
{
    VOICE0(h);
    int i = v->pFilter ? v->pFilter->Param(pName) : -1;
    if (i >= 0)
        *pValue = v->pFilter->f[i];
    return i >= 0;
}

// ---- streams ---------------------------------------------------------------------------------

// The engine opens the file itself, sets it to the sound in its archive and
// names it by its handle, "\\<number>". It closes it after the stream.
API void* AIL_open_stream(void*, const char* pName, int)
{
    HANDLE h = NULL;
    if (pName && pName[0] == '\\' && pName[1] == '\\')
    {
        NOLF_PTR(void) p;                   // (as the game has it, 32 bits)
        *(uint32_t*)&p = (uint32_t)strtoll(pName + 2, NULL, 10);
        h = p;
    }
    if (!h)
        return NULL;
    LOCK;
    Voice* v = NewVoice(false);
    if (!OpenWave(&v->src, NULL, h))
    {
        FreeVoice(v);
        return NULL;
    }
    v->nRate = (int)v->src.nRate;
    return v;
}
API void AIL_close_stream(void* h) { FreeVoice(h); }
API void AIL_start_stream(void* h) { VOICE(h); v->fPos = 0; v->Play(); }
API void AIL_pause_stream(void* h, int bOn)
{
    VOICE(h);
    if (!bOn)
        v->Play();
    else if (v->nStatus == SMP_PLAYING)
        v->nStatus = SMP_STOPPED;
}
API void AIL_set_stream_loop_count(void* h, int n) { AIL_set_sample_loop_count(h, n); }
API void AIL_set_stream_ms_position(void* h, int n) { AIL_set_sample_ms_position(h, n); }
API void AIL_set_stream_pan(void* h, int n) { AIL_set_sample_pan(h, n); }
API int  AIL_stream_pan(void* h) { return AIL_sample_pan(h); }
API void AIL_set_stream_volume(void* h, int n) { AIL_set_sample_volume(h, n); }
API int  AIL_stream_volume(void* h) { return AIL_sample_volume(h); }
API void AIL_set_stream_playback_rate(void* h, int n) { AIL_set_sample_playback_rate(h, n); }
API void AIL_set_stream_user_data(void* h, unsigned int i, uint32_t n) { AIL_set_sample_user_data(h, i, n); }

// ---- 3D --------------------------------------------------------------------------------------

API int AIL_enumerate_3D_providers(uint32_t* pNext, void** ppDest, const char** ppName)
{
    if (*pNext >= sizeof(s_Providers) / sizeof(s_Providers[0]))
        return 0;
    *ppDest = &s_Providers[*pNext];
    *ppName = s_Providers[*pNext].pName;
    ++*pNext;
    return 1;
}
API int  AIL_open_3D_provider(void*) { return 0; }
API void AIL_close_3D_provider(void*) {}
API void AIL_3D_provider_attribute(void*, const char* pName, void* pValue)
{
    *(int32_t*)pValue = strcmp(pName, "Maximum supported samples") ? -1 : 32;
}
API int   AIL_3D_room_type(void*) { return -1; }        // no EAX
API void  AIL_set_3D_room_type(void*, int) {}
API void* AIL_open_3D_listener(void*) { return &s_Listener; }
API void  AIL_close_3D_listener(void*) {}

static Obj3D* O(void* h) { return h == &s_Listener ? &s_Listener : V(h); }

API void AIL_set_3D_position(void* h, float x, float y, float z)
{
    LOCK;
    if (Obj3D* o = O(h))
        o->pos[0] = x, o->pos[1] = y, o->pos[2] = z;
}
API void AIL_3D_position(void* h, float* x, float* y, float* z)
{
    LOCK;
    Obj3D* o = O(h);
    *x = o ? o->pos[0] : 0, *y = o ? o->pos[1] : 0, *z = o ? o->pos[2] : 0;
}
API void AIL_set_3D_velocity_vector(void* h, float x, float y, float z)
{
    LOCK;
    if (Obj3D* o = O(h))
        o->vel[0] = x, o->vel[1] = y, o->vel[2] = z;
}
API void AIL_3D_velocity(void* h, float* x, float* y, float* z)
{
    LOCK;
    Obj3D* o = O(h);
    *x = o ? o->vel[0] : 0, *y = o ? o->vel[1] : 0, *z = o ? o->vel[2] : 0;
}
API void AIL_set_3D_orientation(void* h, float fx, float fy, float fz, float ux, float uy, float uz)
{
    LOCK;
    if (Obj3D* o = O(h))
    {
        o->face[0] = fx, o->face[1] = fy, o->face[2] = fz;
        o->up[0] = ux, o->up[1] = uy, o->up[2] = uz;
    }
}
API void AIL_3D_orientation(void* h, float* fx, float* fy, float* fz, float* ux, float* uy, float* uz)
{
    LOCK;
    static const Obj3D s_None;
    const Obj3D* o = O(h);
    if (!o)
        o = &s_None;
    *fx = o->face[0], *fy = o->face[1], *fz = o->face[2];
    *ux = o->up[0], *uy = o->up[1], *uz = o->up[2];
}

API void* AIL_allocate_3D_sample_handle(void*) { return NewVoice(true); }
API void  AIL_release_3D_sample_handle(void* h) { FreeVoice(h); }
API int AIL_set_3D_sample_info(void* h, const AILSOUNDINFO* i)
{
    VOICE0(h);
    v->Init();
    if (!i || !i->data_ptr || i->channels < 1 || i->channels > 2)
        return 0;
    Source& s = v->src;
    s.nFormat = i->format;
    s.nChannels = i->channels;
    s.nBits = i->bits;
    s.nRate = i->rate;
    s.nBlock = i->block_size;
    s.nBytes = i->data_len;
    s.nFrames = i->samples;
    if (i->format == FMT_PCM && (i->bits == 8 || i->bits == 16))
        s.nFrames = i->data_len / (i->channels * i->bits / 8);
    else if (i->format != FMT_ADPCM && i->format != FMT_MP3)
    {
        s.Clear();
        return 0;
    }
    s.pMem = (const uint8_t*)(const void*)i->data_ptr;
    v->nRate = (int)i->rate;
    return 1;
}
API unsigned int AIL_3D_sample_status(void* h) { VOICE0(h); return (unsigned int)v->nStatus; }
API void AIL_start_3D_sample(void* h) { VOICE(h); v->fPos = 0; if (v->src.Valid()) v->Play(); }
API void AIL_stop_3D_sample(void* h) { AIL_stop_sample(h); }
API void AIL_resume_3D_sample(void* h) { AIL_resume_sample(h); }
API void AIL_end_3D_sample(void* h) { VOICE(h); v->nStatus = SMP_DONE; v->fPos = 0; }
API void AIL_set_3D_sample_volume(void* h, int n) { AIL_set_sample_volume(h, n); }
API void AIL_set_3D_sample_offset(void* h, uint32_t n) { VOICE(h); v->fPos = (double)v->src.FrameOfByte(n); }
API void AIL_set_3D_sample_playback_rate(void* h, int n) { AIL_set_sample_playback_rate(h, n); }
API void AIL_set_3D_sample_loop_count(void* h, unsigned int n) { AIL_set_sample_loop_count(h, (int)n); }
API void AIL_set_3D_sample_loop_block(void* h, int nStart, int nEnd) { AIL_set_sample_loop_block(h, nStart, nEnd); }
API void AIL_set_3D_sample_distances(void* h, float fMax, float fMin) { VOICE(h); v->fMax = fMax; v->fMin = fMin; }
API void AIL_set_3D_sample_obstruction(void* h, float f) { VOICE(h); v->fObstruct = std::min(std::max(f, 0.0f), 1.0f); }
API void AIL_set_3D_sample_occlusion(void* h, float f) { VOICE(h); v->fOcclude = std::min(std::max(f, 0.0f), 1.0f); }
API float AIL_3D_sample_obstruction(void* h) { VOICE0(h); return v->fObstruct; }
API void AIL_set_3D_sample_effects_level(void*, float) {}
API void AIL_set_3D_sample_preference(void*, const char*, const void*) {}
API void AIL_set_3D_user_data(void* h, unsigned int i, uint32_t n) { AIL_set_sample_user_data(h, i, n); }
API unsigned int AIL_3D_user_data(void* h, unsigned int i) { return AIL_sample_user_data(h, i); }

#ifdef __LP64__
#include "../host/bridge_miles.inc"
#endif

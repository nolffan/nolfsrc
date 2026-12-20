// shotfile.h -- M-P0-08: the screenshot file (PNG, or BMP when the name ends
// in ".bmp").
//
// One header for every renderer of the modern build: opengl.ren and
// d3d9.ren (mr_main.cpp, zig c++) and d3d7.ren (src/engine/d3d/d3dblit.cpp,
// Intel C/C++ 4.0). Thus it is plain C++ of the year 2000: no stdint, no
// long long, no C99. Everything is static, so each DLL has its own copy.
//
// The engine makes the name (clientwin.cpp: "Screenshot<N>.bmp", or
// ".png" when ScreenshotFormat is "png"). The renderer reads its frame into
// 32-bit pixels, 0x00RRGGBB, rows top-down, and calls Shot_Encode, which
// returns the whole file in a block from malloc (the caller frees it).
//
// The PNG is 8-bit RGB. Each row has the PNG filter (None, Sub, Up,
// Average, Paeth) that gives the smallest sum of absolute values. The
// filtered rows are compressed with deflate (RFC 1951): LZ77 with hash
// chains, and Huffman codes made for each block, in a zlib stream
// (RFC 1950). This is our own code; it uses no zlib.

#ifndef SHOTFILE_H
#define SHOTFILE_H

#include <stdlib.h>
#include <string.h>

typedef unsigned int  ShotU32;
typedef unsigned char ShotU8;

// ---- an output block that grows ---------------------------------------------

struct ShotBuf
{
    ShotU8* m_pData;
    ShotU32 m_nSize;
    ShotU32 m_nCap;
    int     m_bFailed;

    // deflate's bit writer: bits go out from the low end (RFC 1951, 3.1.1)
    ShotU32 m_nBits;
    ShotU32 m_nBitCount;
};

static void Shot_Reserve(ShotBuf* pBuf, ShotU32 nMore)
{
    ShotU32 nCap;
    ShotU8* pNew;

    if (pBuf->m_bFailed || pBuf->m_nSize + nMore <= pBuf->m_nCap)
        return;
    nCap = pBuf->m_nCap ? pBuf->m_nCap : 65536;
    while (nCap < pBuf->m_nSize + nMore)
        nCap *= 2;
    pNew = (ShotU8*)realloc(pBuf->m_pData, nCap);
    if (!pNew)
    {
        pBuf->m_bFailed = 1;
        return;
    }
    pBuf->m_pData = pNew;
    pBuf->m_nCap = nCap;
}

static void Shot_PutBytes(ShotBuf* pBuf, const void* pData, ShotU32 nSize)
{
    Shot_Reserve(pBuf, nSize);
    if (pBuf->m_bFailed)
        return;
    memcpy(pBuf->m_pData + pBuf->m_nSize, pData, nSize);
    pBuf->m_nSize += nSize;
}

static void Shot_PutByte(ShotBuf* pBuf, ShotU32 n)
{
    ShotU8 b = (ShotU8)n;
    Shot_PutBytes(pBuf, &b, 1);
}

static void Shot_PutBE32(ShotBuf* pBuf, ShotU32 n)
{
    ShotU8 b[4];
    b[0] = (ShotU8)(n >> 24);
    b[1] = (ShotU8)(n >> 16);
    b[2] = (ShotU8)(n >> 8);
    b[3] = (ShotU8)n;
    Shot_PutBytes(pBuf, b, 4);
}

static void Shot_PutLE32(ShotBuf* pBuf, ShotU32 n)
{
    ShotU8 b[4];
    b[0] = (ShotU8)n;
    b[1] = (ShotU8)(n >> 8);
    b[2] = (ShotU8)(n >> 16);
    b[3] = (ShotU8)(n >> 24);
    Shot_PutBytes(pBuf, b, 4);
}

static void Shot_PutLE16(ShotBuf* pBuf, ShotU32 n)
{
    Shot_PutByte(pBuf, n);
    Shot_PutByte(pBuf, n >> 8);
}

// nCount (at most 16) bits of nValue, the low bit first.
static void Shot_PutBits(ShotBuf* pBuf, ShotU32 nValue, ShotU32 nCount)
{
    pBuf->m_nBits |= nValue << pBuf->m_nBitCount;
    pBuf->m_nBitCount += nCount;
    while (pBuf->m_nBitCount >= 8)
    {
        Shot_PutByte(pBuf, pBuf->m_nBits);
        pBuf->m_nBits >>= 8;
        pBuf->m_nBitCount -= 8;
    }
}

// A Huffman code: its bits go out from the high end (RFC 1951, 3.1.1).
static void Shot_PutCode(ShotBuf* pBuf, ShotU32 nCode, ShotU32 nLen)
{
    ShotU32 nRev = 0;
    ShotU32 i;

    for (i = 0; i < nLen; i++)
        nRev |= ((nCode >> i) & 1) << (nLen - 1 - i);
    Shot_PutBits(pBuf, nRev, nLen);
}

// ---- deflate --------------------------------------------------------------------
//
// LZ77 finds the matches (hash chains). The tokens of each block (at most
// SHOT_BLOCK) are then coded with Huffman codes made for that block
// (RFC 1951, 3.2.7).

#define SHOT_WINDOW     32768
#define SHOT_HASHBITS   15
#define SHOT_MAXCHAIN   32
#define SHOT_MINMATCH   3
#define SHOT_MAXMATCH   258
#define SHOT_BLOCK      65536
#define SHOT_NLIT       286
#define SHOT_NDIST      30
#define SHOT_NCL        19

static const unsigned short s_ShotLenBase[29] =
{
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const ShotU8 s_ShotLenExtra[29] =
{
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const unsigned short s_ShotDistBase[30] =
{
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
static const ShotU8 s_ShotDistExtra[30] =
{
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};
// The order of the code length code's lengths in the block header.
static const ShotU8 s_ShotClOrder[SHOT_NCL] =
{
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

static ShotU32 Shot_LenCode(ShotU32 nLen)
{
    ShotU32 i = 28;
    while (s_ShotLenBase[i] > nLen)
        i--;
    return i;
}

static ShotU32 Shot_DistCode(ShotU32 nDist)
{
    ShotU32 d = 29;
    while (s_ShotDistBase[d] > nDist)
        d--;
    return d;
}

// Huffman code lengths (at most nLimit bits) for the nSyms frequencies,
// and the canonical codes for them (RFC 1951, 3.2.2). A symbol of
// frequency 0 gets no code. Two symbols at least get a code, because some
// decoders refuse a code of one symbol.
static void Shot_BuildCode(const ShotU32* pFreqIn, ShotU32 nSyms, ShotU32 nLimit,
                           ShotU8* pLens, unsigned short* pCodes)
{
    ShotU32 freq[SHOT_NLIT];
    ShotU32 nodeFreq[2 * SHOT_NLIT];
    int     parent[2 * SHOT_NLIT];
    int     bLive[2 * SHOT_NLIT];
    ShotU32 count[16];
    ShotU32 next[16];
    ShotU32 i, nUsed, nNodes, nMax, code;

    nUsed = 0;
    for (i = 0; i < nSyms; i++)
    {
        freq[i] = pFreqIn[i];
        if (freq[i])
            nUsed++;
    }
    for (i = 0; nUsed < 2 && i < nSyms; i++)
    {
        if (!freq[i])
        {
            freq[i] = 1;
            nUsed++;
        }
    }

    for (;;)
    {
        // The tree: merge the two least frequent live nodes until one is
        // left. Leaves are 0..nSyms-1; inner nodes follow.
        nNodes = nSyms;
        for (i = 0; i < nSyms; i++)
        {
            nodeFreq[i] = freq[i];
            parent[i] = -1;
            bLive[i] = freq[i] != 0;
        }
        for (;;)
        {
            int a = -1, b = -1;
            for (i = 0; i < nNodes; i++)
            {
                if (!bLive[i])
                    continue;
                if (a < 0 || nodeFreq[i] < nodeFreq[a])
                {
                    b = a;
                    a = (int)i;
                }
                else if (b < 0 || nodeFreq[i] < nodeFreq[b])
                    b = (int)i;
            }
            if (b < 0)
                break;
            nodeFreq[nNodes] = nodeFreq[a] + nodeFreq[b];
            parent[nNodes] = -1;
            bLive[nNodes] = 1;
            parent[a] = parent[b] = (int)nNodes;
            bLive[a] = bLive[b] = 0;
            nNodes++;
        }

        nMax = 0;
        for (i = 0; i < nSyms; i++)
        {
            ShotU32 nDepth = 0;
            int     n = (int)i;
            if (freq[i])
            {
                while (parent[n] >= 0)
                {
                    n = parent[n];
                    nDepth++;
                }
            }
            pLens[i] = (ShotU8)(nDepth > 255 ? 255 : nDepth);
            if (nDepth > nMax)
                nMax = nDepth;
        }
        if (nMax <= nLimit)
            break;

        // Too long: flatten the frequencies and build again.
        for (i = 0; i < nSyms; i++)
        {
            if (freq[i])
                freq[i] = (freq[i] >> 1) | 1;
        }
    }

    for (i = 0; i < 16; i++)
        count[i] = 0;
    for (i = 0; i < nSyms; i++)
        count[pLens[i]]++;
    count[0] = 0;
    code = 0;
    for (i = 1; i < 16; i++)
    {
        code = (code + count[i - 1]) << 1;
        next[i] = code;
    }
    for (i = 0; i < nSyms; i++)
    {
        if (pLens[i])
            pCodes[i] = (unsigned short)next[pLens[i]]++;
        else
            pCodes[i] = 0;
    }
}

// A token: a literal byte (below 256), or SHOT_MATCH | length << 16 |
// (distance - 1).
#define SHOT_MATCH      0x80000000u

// One block of nTokens tokens, with its own codes.
static void Shot_PutBlock(ShotBuf* pBuf, const ShotU32* pTokens, ShotU32 nTokens, int bFinal)
{
    ShotU32        litFreq[SHOT_NLIT];
    ShotU32        distFreq[SHOT_NDIST];
    ShotU32        clFreq[SHOT_NCL];
    ShotU8         litLen[SHOT_NLIT];
    ShotU8         distLen[SHOT_NDIST];
    ShotU8         clLen[SHOT_NCL];
    unsigned short litCode[SHOT_NLIT];
    unsigned short distCode[SHOT_NDIST];
    unsigned short clCode[SHOT_NCL];
    ShotU8         lens[SHOT_NLIT + SHOT_NDIST];
    ShotU8         rle[SHOT_NLIT + SHOT_NDIST];    // a symbol 0..18
    ShotU8         rleExtra[SHOT_NLIT + SHOT_NDIST];
    ShotU32        nLit, nDist, nCl, nLens, nRle, i, j;

    memset(litFreq, 0, sizeof(litFreq));
    memset(distFreq, 0, sizeof(distFreq));
    memset(clFreq, 0, sizeof(clFreq));
    for (i = 0; i < nTokens; i++)
    {
        ShotU32 t = pTokens[i];
        if (t & SHOT_MATCH)
        {
            litFreq[257 + Shot_LenCode((t >> 16) & 0x1ff)]++;
            distFreq[Shot_DistCode((t & 0xffff) + 1)]++;
        }
        else
            litFreq[t]++;
    }
    litFreq[256] = 1;

    Shot_BuildCode(litFreq, SHOT_NLIT, 15, litLen, litCode);
    Shot_BuildCode(distFreq, SHOT_NDIST, 15, distLen, distCode);

    nLit = SHOT_NLIT;
    while (nLit > 257 && !litLen[nLit - 1])
        nLit--;
    nDist = SHOT_NDIST;
    while (nDist > 1 && !distLen[nDist - 1])
        nDist--;

    // The two lists of lengths as one, run-length coded (16, 17, 18).
    nLens = 0;
    for (i = 0; i < nLit; i++)
        lens[nLens++] = litLen[i];
    for (i = 0; i < nDist; i++)
        lens[nLens++] = distLen[i];

    nRle = 0;
    for (i = 0; i < nLens; i = j)
    {
        ShotU32 nRun;
        for (j = i + 1; j < nLens && lens[j] == lens[i]; j++)
            ;
        nRun = j - i;
        if (lens[i] == 0)
        {
            while (nRun >= 11)
            {
                ShotU32 n = nRun > 138 ? 138 : nRun;
                rle[nRle] = 18;
                rleExtra[nRle++] = (ShotU8)(n - 11);
                nRun -= n;
            }
            if (nRun >= 3)
            {
                rle[nRle] = 17;
                rleExtra[nRle++] = (ShotU8)(nRun - 3);
                nRun = 0;
            }
        }
        else if (nRun >= 4)
        {
            rle[nRle] = lens[i];
            rleExtra[nRle++] = 0;
            nRun--;
            while (nRun >= 3)
            {
                ShotU32 n = nRun > 6 ? 6 : nRun;
                rle[nRle] = 16;
                rleExtra[nRle++] = (ShotU8)(n - 3);
                nRun -= n;
            }
        }
        while (nRun--)
        {
            rle[nRle] = lens[i];
            rleExtra[nRle++] = 0;
        }
    }
    for (i = 0; i < nRle; i++)
        clFreq[rle[i]]++;
    Shot_BuildCode(clFreq, SHOT_NCL, 7, clLen, clCode);

    nCl = SHOT_NCL;
    while (nCl > 4 && !clLen[s_ShotClOrder[nCl - 1]])
        nCl--;

    Shot_PutBits(pBuf, bFinal ? 1 : 0, 1);
    Shot_PutBits(pBuf, 2, 2);                   // dynamic Huffman codes
    Shot_PutBits(pBuf, nLit - 257, 5);
    Shot_PutBits(pBuf, nDist - 1, 5);
    Shot_PutBits(pBuf, nCl - 4, 4);
    for (i = 0; i < nCl; i++)
        Shot_PutBits(pBuf, clLen[s_ShotClOrder[i]], 3);
    for (i = 0; i < nRle; i++)
    {
        Shot_PutCode(pBuf, clCode[rle[i]], clLen[rle[i]]);
        if (rle[i] == 16)
            Shot_PutBits(pBuf, rleExtra[i], 2);
        else if (rle[i] == 17)
            Shot_PutBits(pBuf, rleExtra[i], 3);
        else if (rle[i] == 18)
            Shot_PutBits(pBuf, rleExtra[i], 7);
    }

    for (i = 0; i < nTokens && !pBuf->m_bFailed; i++)
    {
        ShotU32 t = pTokens[i];
        if (t & SHOT_MATCH)
        {
            ShotU32 nLen = (t >> 16) & 0x1ff;
            ShotU32 nDistV = (t & 0xffff) + 1;
            ShotU32 c = Shot_LenCode(nLen);
            ShotU32 d = Shot_DistCode(nDistV);
            Shot_PutCode(pBuf, litCode[257 + c], litLen[257 + c]);
            Shot_PutBits(pBuf, nLen - s_ShotLenBase[c], s_ShotLenExtra[c]);
            Shot_PutCode(pBuf, distCode[d], distLen[d]);
            Shot_PutBits(pBuf, nDistV - s_ShotDistBase[d], s_ShotDistExtra[d]);
        }
        else
            Shot_PutCode(pBuf, litCode[t], litLen[t]);
    }
    Shot_PutCode(pBuf, litCode[256], litLen[256]);
}

static ShotU32 Shot_Hash(const ShotU8* p)
{
    return ((ShotU32)p[0] * 506832829u ^ (ShotU32)p[1] * 2654435761u
            ^ (ShotU32)p[2] * 40503u) >> (32 - SHOT_HASHBITS);
}

// A zlib stream of pData (nSize is not 0): header, the blocks, Adler-32.
static void Shot_Deflate(ShotBuf* pBuf, const ShotU8* pData, ShotU32 nSize)
{
    int*     pHead;
    int*     pPrev;
    ShotU32* pTokens;
    ShotU32  nTokens = 0;
    ShotU32  nPos = 0;
    ShotU32  a = 1, b = 0;
    ShotU32  i;

    pHead = (int*)malloc(sizeof(int) << SHOT_HASHBITS);
    pPrev = (int*)malloc(sizeof(int) * SHOT_WINDOW);
    pTokens = (ShotU32*)malloc(sizeof(ShotU32) * SHOT_BLOCK);
    if (!pHead || !pPrev || !pTokens)
    {
        free(pHead);
        free(pPrev);
        free(pTokens);
        pBuf->m_bFailed = 1;
        return;
    }
    for (i = 0; i < (1u << SHOT_HASHBITS); i++)
        pHead[i] = -1;

    Shot_PutByte(pBuf, 0x78);           // deflate, 32K window
    Shot_PutByte(pBuf, 0x01);           // no dictionary; (0x7801 % 31) == 0

    while (nPos < nSize && !pBuf->m_bFailed)
    {
        ShotU32 nBestLen = 0;
        ShotU32 nBestDist = 0;
        ShotU32 nLeft = nSize - nPos;
        ShotU32 nMax = nLeft < SHOT_MAXMATCH ? nLeft : SHOT_MAXMATCH;

        if (nLeft >= SHOT_MINMATCH)
        {
            ShotU32 h = Shot_Hash(pData + nPos);
            int     nCand = pHead[h];
            int     nChain = SHOT_MAXCHAIN;

            // (a little less than the window, as zlib keeps)
            while (nCand >= 0 && nChain-- > 0 && nPos - (ShotU32)nCand <= SHOT_WINDOW - 262)
            {
                const ShotU8* p = pData + nCand;
                const ShotU8* q = pData + nPos;
                ShotU32       n = 0;

                if (p[nBestLen] == q[nBestLen])
                {
                    while (n < nMax && p[n] == q[n])
                        n++;
                    if (n > nBestLen)
                    {
                        nBestLen = n;
                        nBestDist = nPos - (ShotU32)nCand;
                        if (n == nMax)
                            break;
                    }
                }
                nCand = pPrev[nCand & (SHOT_WINDOW - 1)];
            }
        }

        if (nBestLen >= SHOT_MINMATCH)
            pTokens[nTokens++] = SHOT_MATCH | (nBestLen << 16) | (nBestDist - 1);
        else
        {
            nBestLen = 1;
            pTokens[nTokens++] = pData[nPos];
        }

        // Every position the step covers goes into the chains.
        for (i = 0; i < nBestLen; i++, nPos++)
        {
            if (nSize - nPos >= SHOT_MINMATCH)
            {
                ShotU32 h = Shot_Hash(pData + nPos);
                pPrev[nPos & (SHOT_WINDOW - 1)] = pHead[h];
                pHead[h] = (int)nPos;
            }
        }

        if (nTokens == SHOT_BLOCK || nPos >= nSize)
        {
            Shot_PutBlock(pBuf, pTokens, nTokens, nPos >= nSize);
            nTokens = 0;
        }
    }

    if (pBuf->m_nBitCount)
        Shot_PutBits(pBuf, 0, 8 - pBuf->m_nBitCount);

    free(pHead);
    free(pPrev);
    free(pTokens);

    for (i = 0; i < nSize; i++)
    {
        a += pData[i];
        if (a >= 65521)
            a -= 65521;
        b += a;
        if (b >= 65521)
            b -= 65521;
    }
    Shot_PutBE32(pBuf, (b << 16) | a);
}

// ---- PNG ------------------------------------------------------------------------

static ShotU32 Shot_Crc(ShotU32 nCrc, const ShotU8* pData, ShotU32 nSize)
{
    static ShotU32 s_Table[256];
    static int     s_bTable = 0;
    ShotU32        i, k;

    if (!s_bTable)
    {
        for (i = 0; i < 256; i++)
        {
            ShotU32 c = i;
            for (k = 0; k < 8; k++)
                c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            s_Table[i] = c;
        }
        s_bTable = 1;
    }
    nCrc ^= 0xffffffffu;
    for (i = 0; i < nSize; i++)
        nCrc = s_Table[(nCrc ^ pData[i]) & 0xff] ^ (nCrc >> 8);
    return nCrc ^ 0xffffffffu;
}

// The chunk's data is in pBuf from nStart (after its length and type).
static void Shot_EndChunk(ShotBuf* pBuf, ShotU32 nStart)
{
    ShotU32 nLen;

    if (pBuf->m_bFailed)
        return;
    nLen = pBuf->m_nSize - nStart - 8;
    pBuf->m_pData[nStart + 0] = (ShotU8)(nLen >> 24);
    pBuf->m_pData[nStart + 1] = (ShotU8)(nLen >> 16);
    pBuf->m_pData[nStart + 2] = (ShotU8)(nLen >> 8);
    pBuf->m_pData[nStart + 3] = (ShotU8)nLen;
    Shot_PutBE32(pBuf, Shot_Crc(0, pBuf->m_pData + nStart + 4, nLen + 4));
}

static ShotU32 Shot_BeginChunk(ShotBuf* pBuf, const char* pType)
{
    ShotU32 nStart = pBuf->m_nSize;
    Shot_PutBE32(pBuf, 0);
    Shot_PutBytes(pBuf, pType, 4);
    return nStart;
}

static int Shot_Abs(int n)
{
    return n < 0 ? -n : n;
}

static void Shot_EncodePng(ShotBuf* pBuf, const ShotU32* pPixels, ShotU32 nWidth, ShotU32 nHeight)
{
    static const ShotU8 s_Sig[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };
    ShotU32 nRow = nWidth * 3;
    ShotU8* pRaw;
    ShotU8* pFiltered;
    ShotU8* pCur;
    ShotU8* pUp;
    ShotU32 x, y, f, nStart;

    // The rows as RGB (pCur, and pUp above it), then the filtered stream.
    pRaw = (ShotU8*)calloc(nRow * 2, 1);
    pFiltered = (ShotU8*)malloc((nRow + 1) * nHeight);
    if (!pRaw || !pFiltered)
    {
        free(pRaw);
        free(pFiltered);
        pBuf->m_bFailed = 1;
        return;
    }

    for (y = 0; y < nHeight; y++)
    {
        ShotU8*        pOut = pFiltered + y * (nRow + 1);
        const ShotU32* pSrc = pPixels + y * nWidth;
        ShotU32        nBestSum = 0xffffffffu;
        ShotU32        nBest = 0;

        pCur = pRaw + (y & 1) * nRow;
        pUp = pRaw + ((y + 1) & 1) * nRow;     // zero for the first row
        for (x = 0; x < nWidth; x++)
        {
            pCur[x * 3 + 0] = (ShotU8)(pSrc[x] >> 16);
            pCur[x * 3 + 1] = (ShotU8)(pSrc[x] >> 8);
            pCur[x * 3 + 2] = (ShotU8)pSrc[x];
        }

        // Try each filter; keep the smallest sum of the bytes as signed.
        for (f = 0; f < 5; f++)
        {
            ShotU32 nSum = 0;
            for (x = 0; x < nRow; x++)
            {
                int c = pCur[x];
                int l = x >= 3 ? pCur[x - 3] : 0;
                int u = pUp[x];
                int ul = x >= 3 ? pUp[x - 3] : 0;
                int v;

                switch (f)
                {
                    case 0: v = c; break;
                    case 1: v = c - l; break;
                    case 2: v = c - u; break;
                    case 3: v = c - ((l + u) >> 1); break;
                    default:
                    {
                        int p = l + u - ul;
                        int pl = Shot_Abs(p - l), pu = Shot_Abs(p - u), pul = Shot_Abs(p - ul);
                        v = c - ((pl <= pu && pl <= pul) ? l : (pu <= pul ? u : ul));
                        break;
                    }
                }
                pOut[1 + x] = (ShotU8)v;
                nSum += (ShotU32)Shot_Abs((signed char)(ShotU8)v);
            }
            if (nSum < nBestSum)
            {
                nBestSum = nSum;
                nBest = f;
            }
        }

        // pOut holds the Paeth row; make the best one again.
        pOut[0] = (ShotU8)nBest;
        if (nBest != 4)
        {
            for (x = 0; x < nRow; x++)
            {
                int c = pCur[x];
                int l = x >= 3 ? pCur[x - 3] : 0;
                int u = pUp[x];
                int v = c;
                if (nBest == 1)
                    v = c - l;
                else if (nBest == 2)
                    v = c - u;
                else if (nBest == 3)
                    v = c - ((l + u) >> 1);
                pOut[1 + x] = (ShotU8)v;
            }
        }
    }
    free(pRaw);

    Shot_PutBytes(pBuf, s_Sig, 8);

    nStart = Shot_BeginChunk(pBuf, "IHDR");
    Shot_PutBE32(pBuf, nWidth);
    Shot_PutBE32(pBuf, nHeight);
    Shot_PutByte(pBuf, 8);              // bits a sample
    Shot_PutByte(pBuf, 2);              // RGB
    Shot_PutByte(pBuf, 0);              // deflate
    Shot_PutByte(pBuf, 0);              // the adaptive filters
    Shot_PutByte(pBuf, 0);              // not interlaced
    Shot_EndChunk(pBuf, nStart);

    nStart = Shot_BeginChunk(pBuf, "IDAT");
    Shot_Deflate(pBuf, pFiltered, (nRow + 1) * nHeight);
    Shot_EndChunk(pBuf, nStart);
    free(pFiltered);

    nStart = Shot_BeginChunk(pBuf, "IEND");
    Shot_EndChunk(pBuf, nStart);
}

// ---- BMP ------------------------------------------------------------------------

// 24 bits, rows bottom-up, each row padded to 4 bytes. (Retail d3d.ren
// writes no padding: see RETAIL_BUGS.md.)
static void Shot_EncodeBmp(ShotBuf* pBuf, const ShotU32* pPixels, ShotU32 nWidth, ShotU32 nHeight)
{
    ShotU32 nPitch = (nWidth * 3 + 3) & ~3u;
    ShotU32 nImage = nPitch * nHeight;
    ShotU32 x, y;

    Shot_Reserve(pBuf, 54 + nImage);
    Shot_PutLE16(pBuf, 0x4d42);         // 'BM'
    Shot_PutLE32(pBuf, 54 + nImage);
    Shot_PutLE32(pBuf, 0);
    Shot_PutLE32(pBuf, 54);
    Shot_PutLE32(pBuf, 40);             // BITMAPINFOHEADER
    Shot_PutLE32(pBuf, nWidth);
    Shot_PutLE32(pBuf, nHeight);
    Shot_PutLE16(pBuf, 1);
    Shot_PutLE16(pBuf, 24);
    Shot_PutLE32(pBuf, 0);              // BI_RGB
    Shot_PutLE32(pBuf, nImage);
    Shot_PutLE32(pBuf, 0);
    Shot_PutLE32(pBuf, 0);
    Shot_PutLE32(pBuf, 0);
    Shot_PutLE32(pBuf, 0);

    for (y = 0; y < nHeight && !pBuf->m_bFailed; y++)
    {
        const ShotU32* pSrc = pPixels + (nHeight - 1 - y) * nWidth;
        ShotU8*        pDst = pBuf->m_pData + pBuf->m_nSize;

        memset(pDst, 0, nPitch);
        for (x = 0; x < nWidth; x++)
        {
            pDst[x * 3 + 0] = (ShotU8)pSrc[x];
            pDst[x * 3 + 1] = (ShotU8)(pSrc[x] >> 8);
            pDst[x * 3 + 2] = (ShotU8)(pSrc[x] >> 16);
        }
        pBuf->m_nSize += nPitch;
    }
}

// ---- the entry ------------------------------------------------------------------

// Nonzero when the name ends in ".bmp" (any case): the file is then a BMP.
static int Shot_IsBmpName(const char* pFilename)
{
    ShotU32 n = (ShotU32)strlen(pFilename);
    const char* p;

    if (n < 4)
        return 0;
    p = pFilename + n - 4;
    return p[0] == '.' && (p[1] | 0x20) == 'b' && (p[2] | 0x20) == 'm' && (p[3] | 0x20) == 'p';
}

// The file for pFilename's format, from 0x00RRGGBB pixels, rows top-down.
// Returns a block from malloc (free it) and its size in *pnSize, or 0.
static ShotU8* Shot_Encode(const char* pFilename, const ShotU32* pPixels,
                           ShotU32 nWidth, ShotU32 nHeight, ShotU32* pnSize)
{
    ShotBuf buf;

    memset(&buf, 0, sizeof(buf));
    *pnSize = 0;
    if (!pPixels || !nWidth || !nHeight)
        return 0;

    if (Shot_IsBmpName(pFilename))
        Shot_EncodeBmp(&buf, pPixels, nWidth, nHeight);
    else
        Shot_EncodePng(&buf, pPixels, nWidth, nHeight);

    if (buf.m_bFailed)
    {
        free(buf.m_pData);
        return 0;
    }
    *pnSize = buf.m_nSize;
    return buf.m_pData;
}

#endif

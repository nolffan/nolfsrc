// nolfplat_music.h -- the music player (nolfplat_music.cpp) to those that use
// it: the game's side of DirectMusic (native/emit/dmusic.cpp), which knows it
// by numbers only, and the sound mixer.
#ifndef NOLFPLAT_MUSIC_H
#define NOLFPLAT_MUSIC_H

enum { MUS_COLLECTION = 1, MUS_STYLE = 2, MUS_SEGMENT = 3 };            // files
enum { MUS_SEGEND = 1, MUS_ALMOSTEND = 2, MUS_ABORT = 4 };             // DMUS_NOTIFICATION_*

#ifdef __cplusplus
extern "C" {
#endif
// A file's contents. pRefs: what each of its references (DMRF lists, in the
// order they come) is, 0 for those not found. The number of what was loaded,
// 0 when it is not such a file.
int  mus_Load(int nKind, const void* pData, int nBytes, const int* pRefs, int nRefs);
int  mus_StyleBand(int nStyle, const unsigned short* pName);
int  mus_StyleMotif(int nStyle, const unsigned short* pName);           // a segment
int  mus_BandSegment(int nBand);
void mus_Free(int nObject);

int  mus_Play(int nSegment, int nFlags);                                // DMUS_SEGF_*; a segment state
void mus_Stop(int nSegment, int nState, int nFlags);                    // 0 and 0: everything
int  mus_IsPlaying(int nSegment, int nState);
int  mus_Notification(int* pState);                                     // MUS_* or 0
void mus_SetVolume(int nHundredthsOfDB);
void mus_SetReverb(int bOn, float fInGain, float fMix, float fTime, float fHighRatio);
#ifdef __cplusplus
}
// Adds nFrames of stereo music to pMix.
void mus_Mix(float* pMix, int nFrames, int nRate);
#endif

#endif

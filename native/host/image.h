// image.h -- the game's code in the 64-bit builds: the engine, CShell,
// Object and the renderer are ELF files of 32-bit pointers (tools/ir32.py)
// that this loads below 4 GB, as the system's loader cannot.
#ifndef NOLF_IMAGE_H
#define NOLF_IMAGE_H

#include <stdint.h>

struct Image;

// Loads one, joins it to the platform's functions, runs its constructors.
Image* image_Open(const char* pFile);
// Runs its destructors and unmaps it, so that the next one is new.
void   image_Close(Image* p);
// A function's or variable's address, or NULL
void*  image_Symbol(Image* p, const char* pName);
// Which image an address is in, and what it is there: for crash reports
bool   image_Describe(uintptr_t nAddr, char* pBuf, int nBuf);

// An address the game can call that goes to a function here. There are a
// limited number of them (mklink.py's SPARES): for tables made once.
uint32_t image_LowFunction(void* pFn);

// What the game imports, by name: lists the bridge files give, ended by a
// NULL name. pFn is a function that takes the game's arguments (bridge.h).
struct Import { const char* pName; void* pFn; };
void image_AddImports(const Import* p);

// Runs a function on a thread whose stack is below 4 GB, and waits for it.
int  image_RunLow(int (*pFn)(void*), void* pArg);

void image_CatchCrashes();

#endif

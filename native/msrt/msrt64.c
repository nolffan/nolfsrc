/* msrt64.c -- the runtime inside each image of the 64-bit builds (32-bit
   pointers: tools/ir32.py), besides msrt.c: destructors of statics, run
   when native/host/image.cpp unloads the image, and the C library's data. */
#include <stdio.h>
#include <stdlib.h>

void* nolf_new(size_t n);

/* set by the loader */
FILE* stdin;
FILE* stdout;
FILE* stderr;

#define MAX_EXITS 1024
static void (*s_Exits[MAX_EXITS])(void);
static int s_nExits;

int atexit(void (*pFn)(void))
{
    if (s_nExits == MAX_EXITS)
        return -1;
    s_Exits[s_nExits++] = pFn;
    return 0;
}

void nolf_image_fini(void)
{
    while (s_nExits)
        s_Exits[--s_nExits]();
}

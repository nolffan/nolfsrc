// ----------------------------------------------------------------------- //
//
// MODULE  : p1_filters.h
//
// PURPOSE : Package P1 (MODERN.md), M-P1-39: the sound filters are our own
//           builds of the Miles filters (src/engine/filters/), in the
//           directory filters beside lithtech.exe.
//
//           Retail Miles loads every .flt file that it finds in the game
//           directory.  A player can install this build over a retail game,
//           possibly a modified one, so what is there is not known: our
//           OpenMiles loads nothing by itself, and the engine names each
//           filter that it wants.
//
//           Modern build only (NOLFSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __P1_FILTERS_H__
#define __P1_FILTERS_H__

// Loads our filters into the Miles Sound System.  Call it after each
// AIL_startup().  A filter that is missing or does not load is left out.
void P1_LoadSoundFilters();

#endif // __P1_FILTERS_H__

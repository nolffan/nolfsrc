// *********************************************************************** //
//
//  d3dbatch_moarray.cpp -- d3d.ren: out-of-line members of dynarray.h's
//  CMoArray<uint32>, /O2.
//
//  d3d.ren has more than one CMoArray instantiation with a 4-byte element.
//  Their members have the same bytes, and the image keeps more than one
//  copy.  The copies of CMoArray<uint32> are:
//
//    0x10009cc0  _AllocateTArray   (called by 0x1007f420, 0x1007f8e0, ...)
//    0x10009d40  Get               (called by 0x1007f790, 0x1007f7b0,
//                                   0x1007c870, 0x1007c6d0)
//
//  Their pads are /O2's (`8d b4 26 ..`, `8d bc 27 ..`), and the rest of
//  CMoArray<uint32> comes from d3dblit.cpp, which is /Os /Oi- /Qip.  The
//  linker keeps the copy of a COMDAT from the first object that defines
//  it.  This file comes before d3dblit.obj in the link (the objects link
//  in name order), so its /O2 copies are the ones in the image, as in
//  retail.  The /O2 copies are not folded with the /Os ones (/OPT:ICF
//  folds only sections with the same alignment), so CMoArray<void*>::Get
//  at 0x1001e0a0 (wmoarray_os.cpp) stays a separate copy, as in retail.
//
//  Not here: _DeleteAndDestroyArray.  Retail's CMoArray<uint32> copy,
//  0x10009cf0, is /O2-padded, calls SetCacheSize (0x1000a680) out of line,
//  and puts that call before the release block.  From dynarray.h, /O2
//  (also with /Ob1 or /Oi-) inlines SetCacheSize; /O2 /Ob0 and /O2 /Qip
//  /Qip_no_inlining give other bytes; /O2 /Qip gives the layout of
//  0x1002e6c0 (the W7Pending500a0 copy); /Os and /O1 give 52 bytes.  An
//  explicit specialization is not emitted by icl 4.0.  So the d3dblit.cpp
//  copy stays in use (progress/vtab-known.txt), and d3dbatchb.cpp's
//  stand-in Obj10009cf0 has the shipped bytes.
//
//  The two members are instantiated explicitly and the file has nothing
//  else: an out-of-line template member can change how icl compiles the
//  other functions of a file (d3dr4c.cpp, 0x1007e7c0).
//
// *********************************************************************** //

#include "ltbasedefs.h"
#include "../../LT2/lithshared/stdlith/dynarray.h"

template uint32& CMoArray<uint32>::Get(DWORD index) const;
template uint32* CMoArray<uint32>::_AllocateTArray(DWORD nElements, LAlloc *pAlloc);

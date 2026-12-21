// *********************************************************************** //
//
//  wmoarray_osoiqip.cpp -- d3d.ren: CMoArray<LTMatrix>::SetSize2 and the
//  members it calls, /Os /Oi- /Qip (the flags of d3dblit.cpp).
//
//    0x1001c7e0  SetSize2
//    0x1001c450  _AllocateTArray (`shl $0x6`: 64-byte elements)
//    0x10021a80  GetNumAllocatedElements and 0x1001cf00
//                _DeleteAndDestroyArray: their bytes do not depend on the
//                element type, so the image has one copy for all the
//                instantiations of these flags
//
//  Measured: under /Os alone, the SetSize2 bytes are not the shipped ones.
//  Every member of CMoArray<T, DefaultCache> has "DefaultCache" in its
//  decorated name, so icl's cold-name lever (w22_1007dde0_os.cpp) applies
//  to the calls in SetSize2 with no `switch` statements.
//
//  d3dbatchb.cpp's Obj1001cd10 and d3dr2a.cpp's C1001c880 call 0x1001c7e0;
//  link/aliases.rsp maps their names onto this instance.
//
// *********************************************************************** //

#include "ltbasedefs.h"
#include "../../LT2/lithshared/stdlith/dynarray.h"

template BOOL CMoArray<LTMatrix>::SetSize2(DWORD newSize, LAlloc *pAlloc);

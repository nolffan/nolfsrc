// *********************************************************************** //
//
//  wmoarray_os.cpp -- d3d.ren: out-of-line members of dynarray.h's CMoArray
//  over two element types, /Os (`8d 76 00` and 0x90 pads).
//
//  CMoArray<void*>:
//    0x1001e0a0  Get          the same bytes as CMoArray<uint32>::Get at
//                             0x10009d40, a second copy in the image
//    0x1001e0c0  operator[]   (d3dr4b.cpp's 0x100158d0 list calls it)
//
//  CMoArray<LTMatrix> (64-byte element, `shl $0x6`):
//    0x1001c790  Get
//    0x1001c8b0  operator[]   (d3dr4a.cpp's GenCopyList and GenAppendList,
//                              0x1001c5a0 and 0x1001c4c0, call it)
//
//  Its other members are in wmoarray_osoiqip.cpp.  The callers in other
//  files name these functions by their addresses; link/aliases.rsp maps
//  those names onto the instances here.  The file has only explicit
//  instantiations (see d3dbatch_moarray.cpp for why).
//
// *********************************************************************** //

#include "ltbasedefs.h"
#include "../../LT2/lithshared/stdlith/dynarray.h"

template void*& CMoArray<void*>::operator[](const DWORD index) const;
template void*& CMoArray<void*>::Get(DWORD index) const;
template LTMatrix& CMoArray<LTMatrix>::operator[](const DWORD index) const;
template LTMatrix& CMoArray<LTMatrix>::Get(DWORD index) const;

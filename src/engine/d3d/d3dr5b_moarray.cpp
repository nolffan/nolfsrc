// *********************************************************************** //
//
//  d3dr5b_moarray.cpp -- d3d.ren: CMoArray<SlotDefault1007e430>::Insert2
//  (0x1007f150) and Remove2 (0x1007ef70), /Os /Qip (the flags of d3dr5b.cpp).
//
//  The shipped 0x1007f150 and 0x1007ef70 call 0x1007eb80, the
//  _AllocateTArray of a 16-byte element WITH a constructor (it initialises
//  each element), and 0x1007ebe0.  So they are not the members of
//  d3dr5b.cpp's CMoArray<SavedVert589c4>, whose _AllocateTArray is
//  0x1000a0e0 (no constructor; 0x10009f10 calls it), although the bytes
//  are the same.  The element with a constructor is
//  w10_1007a280_os.cpp's SlotDefault1007e430.
//
//  w10_1007a280_os.cpp (/Os) has the shipped _AllocateTArray of that type
//  (BaseNew inline), but its Insert2 is not the shipped one.  In this
//  file's flags, Insert2 and Remove2 are the shipped bytes (measured: not
//  under /Os /Oi-), and _AllocateTArray is not (BaseNew is called).  So
//  _AllocateTArray and _DeleteAndDestroyArray are declared here as
//  specializations and not defined, and this file makes no copy of them;
//  link/aliases.rsp maps them onto w10_1007a280_os.obj's _AllocateTArray
//  (0x1007eb80) and d3dbatcha.cpp's 0x1007ebe0.  w10_1007a280_os.cpp spells
//  LAlloc as IAllocator, so the names of the members here do not collide
//  with its copies.
//
//  d3dr2d_os.cpp's 0x1007f120 (Remove) and d3dr2a.cpp's 0x1007f360 (Insert)
//  call them; link/aliases.rsp maps their names onto these instances.
//  This file is in build.mk's D3D_QIP_OS list.
//
// *********************************************************************** //

#include "ltbasedefs.h"
#include "../../LT2/lithshared/stdlith/dynarray.h"

struct D3DObject;

struct SlotDefault1007e430                                     // 0x10 bytes
{
	D3DObject*	m_pObject;                              // +0x00
	uint32		m_nColor;                               // +0x04
	uint32		m_nTris;                                // +0x08
	uint32		m_nStamp;                               // +0x0c  0 = free

	SlotDefault1007e430()
	{
		m_pObject = LTNULL;
		m_nColor = 0;
		m_nTris = 0;
		m_nStamp = 0;
	}
};

template<> SlotDefault1007e430* CMoArray<SlotDefault1007e430>::_AllocateTArray(DWORD nElements, LAlloc *pAlloc);
template<> void CMoArray<SlotDefault1007e430>::_DeleteAndDestroyArray(LAlloc *pAlloc, DWORD nElements);

template BOOL CMoArray<SlotDefault1007e430>::Insert2(DWORD index, const SlotDefault1007e430 &toInsert, LAlloc *pAlloc);
template void CMoArray<SlotDefault1007e430>::Remove2(DWORD index, LAlloc *pAlloc);

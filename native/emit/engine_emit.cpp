// engine_emit.cpp -- out-of-line copies of header templates that the
// engine's link aliases point at (README.md).

#include "packet.h"         // src/engine/server: CPacket
#include "collection.h"     // src/engine/server: BaseDelete, LAlloc

// CPacket::ReadType<T> / WriteType<T>: the many "views" of a packet
// (CMsgQ17::ReadTypeOOL, ServerMessage::WriteWord, ...) are these by alias.
template uint8  CPacket::ReadType<uint8>(uint8*);
template uint16 CPacket::ReadType<uint16>(uint16*);
template uint32 CPacket::ReadType<uint32>(uint32*);
template float  CPacket::ReadType<float>(float*);
template void   CPacket::WriteType<uint8>(uint8);
template void   CPacket::WriteType<uint16>(uint16);
template void   CPacket::WriteType<uint32>(uint32);
template void   CPacket::WriteType<float>(float);

// cmg_FreeArray is BaseDelete<uint8>.
template void BaseDelete<uint8>(LAlloc*, uint8*, uint32);

// ow_Ignore and ow_IgnoreToo: callbacks that do nothing, which Visual C++
// folded onto an empty destructor (CBaseHash::CHashBin's).
void ow_Ignore(void*, void*) {}
void ow_IgnoreToo(void*, void*) {}

// lithtech.exe's error hook (0x0042d760, clientworld.cpp's sub_0042d760),
// which the dsi_OnReturnError* names reach by alias: the plain C name has
// none in lithtech.exe's list (server/dsi.cpp defines it for the server
// build only), so it is defined here, empty like the hook in release.
extern "C" void dsi_OnReturnError(int) {}

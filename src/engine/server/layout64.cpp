// The engine describes some objects more than once: LTObject here, CObjBase
// there. For 32 bits the bytes prove that they agree. For 64 bits nothing
// does, so this file makes the compiler check it. It makes no code, and only
// the 64-bit build compiles it.
#ifdef NOLFSRC_64

#include <stddef.h>
#include "servermgr.h"
#include "ltobject_internal.h"
#include "objtypes.h"
#include "ltserverobj.h"

#define SAME(A, a, B, b) \
	static_assert(offsetof(A, a) == offsetof(B, b), #A "::" #a " is not where " #B "::" #b " is")

#define SAME_OBJ(f) SAME(LTObject, f, CObjBase, f)

SAME_OBJ(m_TreeLinks);
SAME(LTObject, m_Unknown54, CObjBase, m_nTreeObjType);
SAME(LTObject, m_Unknown58, CObjBase, m_Unknown58);
SAME_OBJ(m_pAttachMgr);
SAME_OBJ(m_Link60);
SAME_OBJ(m_Link6c);
SAME(LTObject, m_pTreeNode78, CObjBase, m_bLinked6c);
SAME_OBJ(m_Link7c);
SAME_OBJ(m_Flags);
SAME_OBJ(m_pAttachments);
SAME_OBJ(m_Rotation);
SAME_OBJ(m_Scale);
SAME_OBJ(m_ObjectID);
SAME_OBJ(m_ObjectType);
SAME_OBJ(m_BlockingPriority);
SAME_OBJ(m_Velocity);
SAME_OBJ(m_ForceIgnoreLimitSqr);
SAME_OBJ(m_pStandingOn);
SAME(LTObject, m_BBoxMin, CObjBase, m_vBoxMin);
SAME(LTObject, m_BBoxMax, CObjBase, m_vBoxMax);
SAME_OBJ(m_StandingOnMe);
SAME_OBJ(m_StandingLink);
SAME_OBJ(m_ChangeFlags);
SAME_OBJ(m_pSData);
SAME_OBJ(m_Pos);
SAME_OBJ(m_Dims);
SAME_OBJ(m_Radius);

// What a world model, and a light, keep after the object proper.
SAME(LTObject, m_pWorldBsp, CObjWorldModel, m_pWorldBsp);
SAME(LTObject, m_pOriginalBsp, CObjWorldModel, m_pOriginalBsp);
SAME(LTObject, m_pWMIface, CObjWorldModel, m_pWMIface);
SAME(LTObject, m_LightRadius, CObjLight, m_fLightRadius);
SAME(WorldModelObject, m_Transform1f0, CObjWorldModel, m_Transform1f0);
SAME(WorldModelObject, m_Transform230, CObjWorldModel, m_Transform230);
SAME(ContainerInstance, m_ContainerCode, CObjContainer, m_ContainerCode);

// Numbers that servermgr.h has to write out, because the class is not known there.
static_assert(sizeof(SObjData) == 0x98, "CMessageBank sizes its records");
static_assert(offsetof(CServerMgr, m_Objects) == 0x830 + sizeof(LTList) + offsetof(LTList, m_Head),
              "CServerMgr::ObjectLists is not where the lists are");

// CClassInfo is the SDK's ClassDef, or the stats record, as its comment says.
SAME(CClassInfo, m_Stats, ClassDef, m_pInternal);
SAME(CClassInfo, m_pClassDef, CClassStats, m_pClass);
static_assert(sizeof(CClassStats) == sizeof(void*) + offsetof(CClassInfo, m_pStaticObject), "the static object is the record's last field");

static_assert(offsetof(LTObject, m_pSData) == 0x250, "packet.cpp's CLinkedObject has this number");

#endif  // NOLFSRC_64

#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ACTORREC_H
#define COMMON_ACTORREC_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"

extern float g_pointCentroidUnitScale;

struct ObjNavComputeScaledPointCentroid;
struct ObjNavComputeScaledPointCentroid {
    char pad0[0x38];
    s32 count;
    char pad3C[0x138-0x3C];
    CVector3 points[10];
    CVector3 result;
    char pad1BC[0x1C4-0x1BC];
    s32 infoIndex;
};

extern float g_ballisticInverseDistanceScale;

struct NavigationStage;
struct NavigationStage {
    s32 to;
    s32 from;
    f32 distance;
};

struct NavigationStage;
typedef struct NavigationStage NavigationStage;

struct SelectionNavAppendDirectionalRouteStage;
struct SelectionNavAppendDirectionalRouteStage {
    char pad0[0xC];
    s32 node;
    char pad10[4];
    s32 ids[4];
    char pad24[0x14];
    s32 objectCount;
    void *objects[33];
#line 44
    NavigationStage stages[10];
    CVector3 dirs[10];
    CVector3 result;
    s32 stageCount;
    s32 id;
    s32 lastNode;
    s32 failed;
};


struct SelectionNavAppendDirectionalRouteStage;
typedef struct SelectionNavAppendDirectionalRouteStage SelectionNavAppendDirectionalRouteStage;

extern float g_ballisticAccelerationScale;

struct WeightSource;

struct WeightedAttackSelectionBrainView;
typedef struct WeightedAttackSelectionBrainView WeightedAttackSelectionBrainView;

extern float g_teamMarkerSeekRandomRange;

extern float g_ballisticArcSampleRate;

struct ObjNavFindSpecialLinkedCandidate;
struct ObjNavFindSpecialLinkedCandidate {
    char pad0[0x14];
    int nodes[4];
    char pad24[0x1BC - 0x24];
    int hits;
    int node;
    char pad1C4[4];
    int pending;
};

struct WeightedAttackSelectionBrainView;

struct ObjNavFindSpecialLinkedCandidate;
typedef struct ObjNavFindSpecialLinkedCandidate ObjNavFindSpecialLinkedCandidate;

struct ObjNavComputeScaledPointCentroid;
typedef struct ObjNavComputeScaledPointCentroid ObjNavComputeScaledPointCentroid;

extern float g_teamMarkerAggressionScale;

struct WeightSource;
typedef struct WeightSource WeightSource;


/* Resource sections returned by GetPackSection, selectors 1 and 2. */
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
typedef struct BallisticResourceKeys {
    s32 tag;
    s32 count;
    u32 keys[1];
} BallisticResourceKeys;
/* tag + count + one key = 12 bytes, keys at +8. */
_Static_assert(sizeof(BallisticResourceKeys) == 12, "ballistic resource key section");
_Static_assert(offsetof(BallisticResourceKeys, keys) == 8, "ballistic resource key section");
typedef struct BallisticResourceRecords {
    s32 tag;
    s32 count;
    EffectEntry records[1];
} BallisticResourceRecords;
/* tag + count + one 60 byte EffectEntry (asserted in RUNTIME_DECLARATIONS.H) = 68 bytes, records at +8. */
_Static_assert(sizeof(BallisticResourceRecords) == 68, "ballistic resource record section");
_Static_assert(offsetof(BallisticResourceRecords, records) == 8, "ballistic resource record section");

#if defined(__has_include)
#endif
#endif

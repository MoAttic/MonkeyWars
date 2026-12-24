#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ACTORREC_H
#define COMMON_ACTORREC_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

extern float g_pointCentroidUnitScale;

extern float g_ballisticInverseDistanceScale;

struct NavigationStage;
typedef struct NavigationStage NavigationStage;

extern float g_ballisticAccelerationScale;

struct WeightSource;


extern float g_teamMarkerSeekRandomRange;

extern float g_ballisticArcSampleRate;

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

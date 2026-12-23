#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_COLORENTRY_H
#define COMMON_COLORENTRY_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern float g_transitionAlphaUnsignedConversionBase;


struct StateSceneUpdateStaticEventInstances;
typedef struct StateSceneUpdateStaticEventInstances StateSceneUpdateStaticEventInstances;

struct StateSceneUpdateStaticEventInstances;
struct StateSceneUpdateStaticEventInstances {
    char pad[0xB4C];
    void *values[64];
    s32 trackedInstanceCount;
    char padc50[0x1A6CC];
    f32 eventPhase;
};



struct ColorEntry;
struct ColorEntry {
    f32 value;
    u8 red;
    u8 green;
    u8 blue;
    u8 pad;
};
/* One f32 (4) plus red, green, blue and the pad byte (4): 4 + 4 = 8. The readers index it as [selectionState]. */
_Static_assert(sizeof(struct ColorEntry) == 8, "color entry record");





struct ObjectCSceneStartEventClips;
struct StridedTable;

struct ObjectCSceneStartEventClips;
typedef struct ObjectCSceneStartEventClips ObjectCSceneStartEventClips;

struct Container;
typedef struct Container Container;


struct SceneActorMatchDescriptor;
struct SceneActorMatchDescriptor {
    s32 kindId;
    char pad4[8];
    s16 teamId;
};
_Static_assert(sizeof(struct SceneActorMatchDescriptor) == 16, "pack record");
struct SceneActorMatchDescriptor;

struct Container;



struct OwnerSceneUnlockActiveSectionResources;
typedef struct OwnerSceneUnlockActiveSectionResources OwnerSceneUnlockActiveSectionResources;







struct ColorEntry;
typedef struct ColorEntry ColorEntry;




struct ScenePackSectionTableView;

struct SceneActiveResourceCountView;
typedef struct SceneActiveResourceCountView SceneActiveResourceCountView;

struct SceneActiveResourceCountView;








struct ScenePackSectionTableView;
typedef struct ScenePackSectionTableView ScenePackSectionTableView;



extern float g_nearestRouteFrameAbsentIndex;

struct OwnerSceneUnlockActiveSectionResources;





/* Clip section 1 has a stride/count header and 0x38-byte pose records.
 * Position is used to select the nearest frame; the remaining pose data is
 * consumed by the animation routines reached through Scene_GetPlatformRoutePoint. */
typedef struct AnimationPoseFrame {
    CVector3 position;
    u8 poseData[0x38 - sizeof(CVector3)];
} AnimationPoseFrame;

#if defined(__has_include)
#endif
#endif

#ifndef COMMON_LIGHT_VOLUME_AND_TRIGGER_VIEWS_H
#define COMMON_LIGHT_VOLUME_AND_TRIGGER_VIEWS_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct WorldSectionResourceView;
typedef struct WorldSectionResourceView WorldSectionResourceView;

struct WorldSectionCountView;

struct WorldSectionCountView;
typedef struct WorldSectionCountView WorldSectionCountView;

struct SceneLightVolume;
struct SceneLightVolume {
    f32 falloff;
    f32 value;
    CVector3 direction; /* 0x08 */
    CVector3 axis; /* 0x14 */
    f32 inverse[16]; /* 0x20: world to volume, Graphu64_InvertAffineMatrix(inverse, transform) */
    f32 transform[16]; /* 0x60: volume to world */
    Box bounds; /* 0xA0: Region_ComputePointBounds_LightVolumeAndTriggerViews over the 8 corners */
    u8 flagB8;
    u8 flagB9;
    u8 animatedLight; /* 0xBA: Link_GetLightAnimationOffset */
    u8 shape; /* 0xBB */
    u8 animationSeed; /* 0xBC */
    u8 reservedWord; /* 0xBD: Lighting_DecodeBoxTransform */
};
/* A world sector's light volumes: section 2 of its model pack. */
typedef struct LightVolumeList {
    s32 stride;
    s32 count;
    struct SceneLightVolume volumes[1];
} LightVolumeList;
/* The volume ends with the byte at 0xBD, so its size is 0xBE rounded up to its 4 byte alignment: 0xC0. The list adds
 * its stride and count words: 8 + 0xC0 = 200. The reader strides by the stride word read from the pack. */
_Static_assert(offsetof(struct SceneLightVolume, bounds) == 0xA0, "light volume record");
_Static_assert(offsetof(struct SceneLightVolume, reservedWord) == 0xBD, "light volume record");
_Static_assert(sizeof(struct SceneLightVolume) == 0xC0, "light volume record");
_Static_assert(sizeof(LightVolumeList) == 200, "light volume section");
_Static_assert(offsetof(LightVolumeList, volumes) == 8, "light volume section");

struct VertexColorMeshView;

struct TriggerSoundIdView;


struct WorldSectionResourceView;


struct TriggerTargetTransformView;
typedef struct TriggerTargetTransformView TriggerTargetTransformView;

struct Record14;
typedef struct Record14 Record14;

struct Record14;
struct Record14 {
    u32 coordinates[3];
    u16 lifetime;
    u8 flags;
    u8 kind;
    u8 state;
    u8 active;
    u8 mode;
    u8 reserved13; /* +0x13: the persistent trigger bit index */
};
_Static_assert(offsetof(struct Record14, reserved13) == 0x13, "world trigger record");
/* 3 words + lifetime + 6 single bytes = 12 + 2 + 6 = 20, the element stride of the world's trigger record arrays. */
_Static_assert(sizeof(struct Record14) == 20, "world trigger record");


struct TriggerActivationView;
typedef struct TriggerActivationView TriggerActivationView;


struct TriggerSoundIdView;
typedef struct TriggerSoundIdView TriggerSoundIdView;


struct TriggerTargetTransformView;

struct TriggerActivationView;

struct Trigger;

struct VertexColorMeshView;
typedef struct VertexColorMeshView VertexColorMeshView;


struct LevelActor;




struct SceneLightVolume;
typedef struct SceneLightVolume SceneLightVolume;


struct Shared_World;
extern s32 Scene_QueueTriggerTimer(struct Shared_World *world, Record14 *trigger);
#if defined(__has_include)
#endif
#endif

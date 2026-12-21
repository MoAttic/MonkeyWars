#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WORLDSORTENTRY_H
#define COMMON_WORLDSORTENTRY_H
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
typedef struct WorldSortEntry { void *item; f32 distance; } WorldSortEntry;

struct Def;
struct Def {
    s32 type;
    s32 flags; /* 0x4 */
    char pad8[0x20];
    s16 id;
};
struct Def;

struct LevelActorArrayView;
typedef struct LevelActorArrayView LevelActorArrayView;




struct NearbySpecialActorView;

struct Shared_World;










struct LevelActor;
struct LevelActorArrayView;
struct LevelActorArrayView {
    char pad[0x138];
    void *actors;
#line 72
    s32 pad13C;
    s32 count;
};

extern float g_sceneImageVectorTolerance;



















struct IntPair;






struct OSScTask_s;


struct ImageSet;
struct ImageSet {
    u16 columns;
    u16 rows;
    u16 width;
    u16 height;
};

struct ImageSet;
typedef struct ImageSet ImageSet;








struct NearbySpecialActorView;
typedef struct NearbySpecialActorView NearbySpecialActorView;




















#if defined(__has_include)
#endif
#endif

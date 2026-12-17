#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_WORLD_H
#define COMMON_WORLD_H
#include "COMMON/SCENERECAT10C0.H"
#include "TYPES.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTS.H"
struct Shared_Pickup;
struct Record14;
struct LevelActor;
/* A world sector's model: its first word is the pack table SetN64_GetPackSection reads
   (section 2 holds the sector's light volumes). */
typedef struct WorldSectorModel {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pack;
#else
#line 14
    void *pack;
#endif
#line 15
} WorldSectorModel;
/* A world sector's x/z extent. */
typedef struct WorldSectorExtent {
    f32 minX;
    f32 minZ;
    f32 maxX;
    f32 maxZ;
} WorldSectorExtent;
typedef struct WorldSector {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 24
    WorldSectorModel *resource;
#endif
#line 25
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bounds;
#else
#line 25
    WorldSectorExtent *bounds;
#endif
#line 26
    u16 ids[2];
} WorldSector;
typedef struct Shared_World {
    s32 mode;
    u8 reservedBytes[8];
    s32 challengeFile; /* 0xC: file id of the per-level challenge table index */
    s32 challengeFileSize; /* 0x10 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resourceHandle;
#else
#line 33
    void **resourceHandle; /* 0x14 */
#endif
#line 34
    s32 resourceKey; /* 0x18 */
    s32 resourceBank; /* 0x1C */
    s32 textureBank;
    s32 indexedBank; /* 0x24 */
    s32 lookupBank; /* 0x28 */
    s32 resourceKindBank; /* +0x2C: Scene_StartWorldEffect */
    u8 reservedBytes1[4];
    s32 trackLookup; /* 0x34 */
    u8 reservedBytes2[0xC];
    s32 noteCount; /* 0x44: MENU/PAK 80409AC0, 80408870 */
    u8 unknown48[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resourceDirectory;
#else
#line 45
    s32 *resourceDirectory; /* 0x4C */
#endif
#line 46
    s32 textureDirectory;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr indexedDirectory;
#else
#line 47
    s32 *indexedDirectory; /* 0x54 */
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr lookupDirectory;
#else
#line 48
    s32 *lookupDirectory; /* 0x58 */
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resourceKindDirectory;
#else
#line 49
    s32 *resourceKindDirectory; /* +0x5C: Scene_StartWorldEffect */
#endif
#line 50
    u8 reservedBytes3[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modelSections;
#else
#line 51
    s32 *modelSections; /* 0x6C */
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr objectSections;
#else
#line 52
    s32 *objectSections; /* 0x70 */
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr trackBundle;
#else
#line 53
    s32 *trackBundle; /* 0x74: g_trackResourceDirectory */
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actorDefinitions;
#else
#line 54
    s32 *actorDefinitions; /* 0x78: count followed by record offsets */
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr routeCount;
#else
#line 55
    s32 *routeCount; /* +0x7C: PatrolRouteSet */
#endif
#line 56
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bitSections;
#else
#line 56
    void *bitSections; /* 0x80 */
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr secondaryLevels;
#else
#line 57
    void *secondaryLevels; /* 0x84 */
#endif
#line 58
    u8 reservedBytes4[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr placedObjectTable;
#else
#line 59
    void *placedObjectTable; /* 0x90: keys and 20-byte placed track objects */
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modelIds;
#else
#line 60
    struct SceneModelIdTable *modelIds; /* 0x94 */
#endif
#line 61
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr lookupTable;
#else
#line 61
    StridedTable *lookupTable; /* 0x98 */
#endif
#line 62
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resourceKindTable;
#else
#line 62
    struct SceneModelIdTable *resourceKindTable; /* +0x9C */
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr records;
#else
#line 63
    StridedTable *records; /* 0xA0 */
#endif
#line 64
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr stridedRecords;
#else
#line 64
    StridedTable *stridedRecords; /* 0xA4 */
#endif
#line 65
    u8 reservedBytes5[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actorRecords;
#else
#line 66
    StridedTable *actorRecords; /* 0xAC */
#endif
#line 67
    u8 reservedBytes6[0x38];
    s32 resource;
    u8 reservedBytes7[0x34];
    s32 counter120;
    s32 counter124;
    u8 system128[16];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actors;
#else
#line 73
    struct LevelActor *actors; /* 0x138 */
#endif
#line 74
    s32 actorCapacity; /* 0x13C */
    s32 actorCount; /* 0x140 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr interactive[512];
#else
#line 76
    struct LevelActor *interactive[512]; /* 0x144: InstHdr_CanActorReceiveInteraction accepts */
#endif
#line 77
    s32 interactiveCount; /* 0x944 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr movers[128];
#else
#line 78
    struct LevelActor *movers[128]; /* 0x948: InstHdr_HasEnabledMotionHooks accepts */
#endif
#line 79
    s32 moverCount; /* 0xB48 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr queued[64];
#else
#line 80
    struct LevelActor *queued[64]; /* 0xB4C */
#endif
#line 81
    s32 queuedCount; /* 0xC4C */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr registered[128];
#else
#line 82
    struct LevelActor *registered[128]; /* 0xC50: every registered object */
#endif
#line 83
    s32 registeredCount; /* 0xE50 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kind1[64];
#else
#line 84
    struct LevelActor *kind1[64]; /* 0xE54: definition kind 1 */
#endif
#line 85
    s32 kind1Count; /* 0xF54 */
    s32 kind1Cursor; /* 0xF58: round-robin position in kind1, wraps at kind1Count */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr flagged[32];
#else
#line 87
    struct LevelActor *flagged[32]; /* 0xF5C: flags & 2 */
#endif
#line 88
    s32 flaggedCount; /* 0xFDC */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kind5[16];
#else
#line 89
    struct LevelActor *kind5[16]; /* 0xFE0: definition kind 5 */
#endif
#line 90
    s32 kind5Count; /* 0x1020 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr model64F[32];
#else
#line 91
    struct LevelActor *model64F[32]; /* 0x1024 */
#endif
#line 92
    s32 model64FCount; /* 0x10A4 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr model64D[4];
#else
#line 93
    struct LevelActor *model64D[4]; /* 0x10A8 */
#endif
#line 94
    s32 model64DCount; /* 0x10B8 */
    s32 drawableCount; /* 0x10BC */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr drawables[64];
#else
#line 96
    void *drawables[64]; /* 0x10C0 */
#endif
#line 97
    s32 recordCount; /* 0x11C0 */
    s32 alternateRecordCount; /* 0x11C4 */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr recordIndex;
#else
#line 99
    s32 * recordIndex; /* 0x11C8 */
#endif
#line 100
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr alternateRecordIndex;
#else
#line 100
    s32 * alternateRecordIndex; /* 0x11CC */
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr recordArray;
#else
#line 101
    struct Record14 * recordArray; /* 0x11D0 */
#endif
#line 102
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr alternateRecordArray;
#else
#line 102
    struct Record14 * alternateRecordArray; /* 0x11D4 */
#endif
#line 103
    u8 reservedBytes8[0x328];
    s32 sectorEntryCount; /* 0x1500: Link_SumWorldSectionCounts */
    s32 sectorCount; /* 0x1504 */
    WorldSector sectors[128]; /* 0x1508 */
    u8 system1B08[0x11778 - 0x1B08];
    EffectSlotPool system11778;
    u8 reservedBytes9[4];
    u8 effectPool[0x1B2B0 - 0x15388]; /* 0x15388: CAnimPool */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelInfo;
#else
#line 111
    struct CROMLevel_t *levelInfo; /* 0x1B2B0 */
#endif
#line 112
    u8 reservedBytes10[0x1B308 - 0x1B2B4];
    f32 elapsed;
    u8 reservedBytes11[0xFC];
    s32 visibilityEnabled; /* 0x1B408 */
    s32 level; /* 0x1B40C */
    s32 selectionState; /* 0x1B410 */
    s32 frozen;
    f32 selectionTimer; /* 0x1B418 */
    s32 selectionFlags; /* 0x1B41C */
    Shared_Placed selectionSpawn; /* 0x1B420: selected track spawn */
    s32 selectionValues[4]; /* 0x1B434 */
    s32 previewState; /* 0x1B444 */
    s32 previewTimer; /* 0x1B448 */
    s32 previewStart; /* 0x1B44C */
    u8 reservedBytes12[0x1C4];
    CVector3 offset;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr objects[16];
#else
#line 128
    struct Shared_Pickup *objects[16];
#endif
#line 129
    s32 count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr specialActors[16];
#else
#line 130
    struct LevelActor *specialActors[16]; /* 0x1B664 */
#endif
#line 131
    s32 specialActorCount; /* 0x1B6A4 */
} Shared_World;
extern Shared_World g_world;
/* The actor count (g_world_AchieveUpdateresultsscreen + 0x140) read as its own object: each access has its own lui. */
extern s32 g_navigationPlatformActorCount;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_WORLD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_WORLD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

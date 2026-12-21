#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_WORLD_H
#define COMMON_WORLD_H
#include "COMMON/SCENERECAT10C0.H"
#include "TYPES.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESULTS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
struct Shared_Pickup;
struct Record14;
struct LevelActor;
/* A world sector's model: its first word is the pack table GetPackSection reads
   (section 2 holds the sector's light volumes). */
typedef struct WorldSectorModel {
    void *pack;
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
    void *resource;
#line 25
    void *bounds;
#line 26
    u16 ids[2];
} WorldSector;
typedef struct Shared_World {
    s32 mode;
    u8 reservedBytes[8];
    s32 challengeFile; /* 0xC: file id of the per-level challenge table index */
    s32 challengeFileSize; /* 0x10 */
    void *resourceHandle;
#line 34
    s32 resourceKey; /* 0x18 */
    s32 resourceBank; /* 0x1C */
    s32 textureBank;
    s32 indexedBank; /* 0x24 */
    s32 lookupBank; /* 0x28 */
    s32 resourceKindBank; /* +0x2C: Scene_StartWorldEffect */
    s32 sceneDirectoryKey;
    s32 trackLookup; /* 0x34 */
    u8 reservedBytes2[8];
    s32 visibilityResourceKey;
    s32 noteCount; /* 0x44: MENU/PAK 80409AC0, 80408870 */
    u8 unknown48[4];
    void *resourceDirectory;
#line 46
    void *textureDirectory;
    void *indexedDirectory;
#line 48
    void *lookupDirectory;
#line 49
    void *resourceKindDirectory;
#line 50
    void *sceneResources, *sceneIndexData, *gridBoundsAndSections;
    void *modelSections;
#line 52
    void *objectSections;
#line 53
    void *trackBundle;
#line 54
    void *actorDefinitions;
#line 55
    void *routeCount;
#line 56
    void *bitSections;
#line 57
    void *secondaryLevels;
#line 58
    u8 reservedBytes4[8];
    void *placedObjectTable;
#line 60
    void *modelIds;
#line 61
    void *lookupTable;
#line 62
    void *resourceKindTable;
#line 63
    void *records;
#line 64
    void *stridedRecords;
#line 65
    void *sectionFifteenData, *rumbleLabels;
    void *actorRecords;
#line 67
    void *slotPoolDefinition;
    u8 reservedBytes6[0x38];
    s32 resource;
    u8 reservedBytes7[0x34];
    s32 counter120;
    s32 counter124;
    EntryBlock matrixPool;
    void *actors;
#line 74
    s32 actorCapacity; /* 0x13C */
    s32 actorCount; /* 0x140 */
    void *interactive[512];
#line 77
    s32 interactiveCount; /* 0x944 */
    void *movers[128];
#line 79
    s32 moverCount; /* 0xB48 */
    void *queued[64];
#line 81
    s32 queuedCount; /* 0xC4C */
    void *registered[128];
#line 83
    s32 registeredCount; /* 0xE50 */
    void *kind1[64];
#line 85
    s32 kind1Count; /* 0xF54 */
    s32 kind1Cursor; /* 0xF58: round-robin position in kind1, wraps at kind1Count */
    void *flagged[32];
#line 88
    s32 flaggedCount; /* 0xFDC */
    void *kind5[16];
#line 90
    s32 kind5Count; /* 0x1020 */
    void *model64F[32];
#line 92
    s32 model64FCount; /* 0x10A4 */
    void *model64D[4];
#line 94
    s32 model64DCount; /* 0x10B8 */
    s32 drawableCount; /* 0x10BC */
    void *drawables[64];
#line 97
    s32 recordCount; /* 0x11C0 */
    s32 alternateRecordCount; /* 0x11C4 */
    void *recordIndex;
#line 100
    void *alternateRecordIndex;
#line 101
    void *recordArray;
#line 102
    void *alternateRecordArray;
#line 103
    IntrusiveList activeLinks, freeLinks;
    struct CActiveLink linkPool[48];
    s32 sectorEntryCount; /* 0x1500: Link_SumWorldSectionCounts */
    s32 sectorCount; /* 0x1504 */
    WorldSector sectors[128]; /* 0x1508 */
    SlotPool batchSlotPool;
    EffectSlotPool system11778;
    u8 reservedBytes9[4];
    struct CAnimPool effectPool[1];
    void *levelInfo;
#line 112
    s16 lightDirection[3];
    u8 reservedBytes10[0x1B308 - 0x1B2BA];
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
    void *objects[16];
#line 129
    s32 count;
    void *specialActors[16];
#line 131
    s32 specialActorCount; /* 0x1B6A4 */
    SceneLevelResources resources;
    void *geometryCache;
    void *geometryHandle;
    int geometryReplay[2];
    f32 maximumHeight;
} Shared_World;
extern Shared_World g_world;
/* The actor count (g_world_AchieveUpdateresultsscreen + 0x140) read as its own object: each access has its own lui. */
extern s32 g_navigationPlatformActorCount;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

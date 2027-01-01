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
struct Record14;
struct LevelActor;
/* A world sector's model: its first word is the pack table GetPackSection reads
   (section 2 holds the sector's light volumes). */
typedef struct WorldSectorModel {
    void *pack;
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
    void *bounds;
    u16 ids[2];
} WorldSector;
/* The actors that step and the loaded cells of the level: a whole arena, since no view thins them. */
enum { WORLD_REGISTERED_MAX = 512, WORLD_SECTORS_MAX = 512 };
/* The one world record (g_world). Every reader names its field: no view struct, no byte offset. */
typedef struct Shared_World {
    s32 mode;
    s32 challengeFile; /* file id of the per-level challenge table index */
    s32 challengeFileSize;
    void *resourceHandle;
    s32 resourceKey;
    s32 resourceBank;
    s32 textureBank;
    s32 indexedBank;
    s32 lookupBank;
    s32 resourceKindBank; /* Scene_StartWorldEffect */
    s32 sceneDirectoryKey;
    s32 trackLookup;
    s32 visibilityResourceKey;
    s32 noteCount;
    void *resourceDirectory;
    void *textureDirectory;
    void *indexedDirectory;
    void *lookupDirectory;
    void *resourceKindDirectory;
    void *sceneResources;
    void *sceneIndexData;
    void *gridBoundsAndSections;
    void *modelSections;
    void *objectSections;
    void *trackBundle;
    void *actorDefinitions;
    void *routeCount;
    void *bitSections;
    void *secondaryLevels;
    void *sectionStore;
    void *visibilityRegionTable; /* pack table of the visibility region grid, one section per cell */
    void *placedObjectTable;
    void *modelIds;
    void *lookupTable;
    void *resourceKindTable;
    void *records;
    void *stridedRecords;
    void *sectionFifteenData;
    void *rumbleLabels;
    void *actorRecords;
    void *slotPoolDefinition;
    void *sectionStoreHandle;
    s32 resource;
    s32 counter120;
    s32 counter124;
    EntryBlock matrixPool;
    void *actors;
    s32 actorCapacity;
    s32 actorCount;
    void *interactive[512];
    s32 interactiveCount;
    s32 moverCount;
    void *movers[128];
    void *queued[64];
    s32 queuedCount;
    s32 registeredCount;
    void *registered[WORLD_REGISTERED_MAX];
    void *kind1[64];
    s32 kind1Count;
    s32 kind1Cursor; /* round-robin position in kind1, wraps at kind1Count */
    void *flagged[32];
    s32 flaggedCount;
    s32 kind5Count;
    void *kind5[16];
    void *model64F[32];
    s32 model64FCount;
    void *model64D[4];
    s32 model64DCount;
    s32 drawableCount;
    s32 drawableCapacity;
    void **drawables; /* what the pass after the opaque ones draws, grown by Scene_KeepDrawable */
    s32 recordCount;
    s32 alternateRecordCount;
    void *recordIndex;
    void *alternateRecordIndex;
    void *recordArray;
    void *alternateRecordArray;
    IntrusiveList activeLinks, freeLinks;
    struct CActiveLink linkPool[48];
    s32 sectorEntryCount; /* Link_SumWorldSectionCounts */
    s32 sectorCount;
    WorldSector sectors[WORLD_SECTORS_MAX];
    SlotPool batchSlotPool;
    EffectSlotPool system11778;
    struct CAnimPool effectPool[1];
    void *levelInfo;
    s16 lightDirection[3];
    f32 elapsed;
    f32 eventPhase; /* the static events' own phase, apart from the world clock above */
    s32 visibilityEnabled;
    s32 level;
    s32 selectionState;
    s32 frozen;
    f32 selectionTimer;
    s32 selectionFlags;
    Shared_Placed selectionSpawn; /* selected track spawn */
    s32 selectionValues[4];
    s32 previewState;
    s32 previewTimer;
    s32 previewStart;
    CVector3 offset;
    void *objects[16];
    s32 count;
    s32 specialActorCount;
    void *specialActors[16];
    SceneLevelResources resources;
    void *geometryCache;
    void *geometryHandle;
    int geometryReplay[2];
    f32 maximumHeight;
    /* The visibility region around the viewers: the cell's pack section, its decoded grid and the cell layout. */
    void *visibilityRegion;
    u8 visibilityRegionGrid[604];
    f32 visibilityOriginX;
    f32 visibilityOriginZ;
    f32 visibilityCellX;
    f32 visibilityCellZ;
    s32 visibilityRegionPresent;
    s32 visibilityRegionEnabled;
    float spawnOffsetX; /* 0x1B614 */
    float spawnOffsetY; /* 0x1B618 */
    float spawnOffsetZ; /* 0x1B61C */
    void *list; /* 0x1B620 */
} Shared_World;
extern Shared_World g_world;
/* Keeps an instance for the pass after the opaque ones, however many a view sees. */
void Scene_KeepDrawable(Shared_World *scene, void *instance);
#if defined(__has_include)
#endif
#endif

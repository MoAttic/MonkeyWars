#include <string.h>
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/SCENERECAT10C0.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "SCENE/SCENE_STEP.H"
#include "PORT/HUMAN_SEAT.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include <stdlib.h>
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
#include "stddef.h"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "CAMERA/CAMERA_VIEW.H"
#include "PORT/GAME_FAIL.H"
#include "level/level_draw.h"
#include "renderer/r_level_light.h"
extern void Statinst_GiveWalls(PlacedProp *owner);
#include "motech/status.h"
/* SCENE_3.CPP */
/* Tag of the cell grid packs (the first .rodata of this unit; the items overlay reads it too). */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const char s_gridSectionText[] = "grid section";
#endif

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void **Cache_RequestPackSection(s32, void *, s32, s32, void *, void *, void *);
extern void Cache_LockResource(void *, CacheResourceNode *);
/* The box of the grid that is loaded: the step volume, and what a camera shows past it. */
static Box section_volume(const GameplayCamera *viewers) {
    Box box = g_stepVolumeBounds;
    if (viewers == NULL) {
        return box;
    }
    const Box *seen = &g_cameraVolumeBounds;
    box.min.x = seen->min.x < box.min.x ? seen->min.x : box.min.x;
    box.min.z = seen->min.z < box.min.z ? seen->min.z : box.min.z;
    box.max.x = seen->max.x > box.max.x ? seen->max.x : box.max.x;
    box.max.z = seen->max.z > box.max.z ? seen->max.z : box.max.z;
    return box;
}

/* Loads the cells of the level grid in that box. A match without a view loads them too, because rays and lights read them.
 * The level behind the menus has neither a view nor a fighter and loads none. */
void Scene_RequestVisibleGridSections(Shared_World *world)
{
    s32 xCount, firstX, count;
    DraftStreamCell *cells;
    GameplayCamera *viewers;
    Box volume;
    DraftStreamTable *table;
    f32 *xLow, *xHigh, *zLow, *zHigh;
    DraftStreamCell *cell;
    DraftStreamHandle *resource;
    WorldSector *entry;
    s32 zCount, lastX, firstZ, lastZ;
    s32 x, z, row, loaded, size, slot;
    viewers = g_gameSession.players->active.head;
    if (world->gridBoundsAndSections && (viewers != NULL || g_gameSession.menu[0].m_ActiveList.head != NULL)) {
        volume = section_volume(viewers);
        firstX = count = 0;
        table = GetPackSection(((void *)(world->gridBoundsAndSections)), 0);
        firstZ=0;
        xLow = table->data.coordinates;
        xCount = table->count;
        table = GetPackSection(((void *)(world->gridBoundsAndSections)), 1);
        xHigh = table->data.coordinates;
        lastX = xCount - 1;
        table = GetPackSection(((void *)(world->gridBoundsAndSections)), 2);
        zLow = table->data.coordinates;
        zCount = table->count;
        table = GetPackSection(((void *)(world->gridBoundsAndSections)), 3);
        zHigh = table->data.coordinates;
        table = GetPackSection(((void *)(world->gridBoundsAndSections)), 4);
        lastZ = zCount - 1;
        cells = table->data.cells;
        while (firstX < xCount && xHigh[firstX] < volume.min.x) firstX++;
        while (lastX >= 0 && volume.max.x < xLow[lastX]) lastX--;
        while (firstZ < zCount && zHigh[firstZ] < volume.min.z) firstZ++;
        while (lastZ >= 0 && volume.max.z < zLow[lastZ]) lastZ--;
        entry = world->sectors;
        { s32 focusX,focusZ;
        if (viewers && world->visibilityRegionEnabled == 1) {
            focusX = (s32)((viewers->position.x - world->visibilityOriginX) / world->visibilityCellX);
            focusZ = (s32)((viewers->position.z - world->visibilityOriginZ) / world->visibilityCellZ);
        } else focusZ = focusX = -1;
        if (focusX < 0 || focusX >= xCount || focusZ < 0 || focusZ >= zCount) world->visibilityRegionPresent = 0;
        else {
            world->visibilityRegionPresent = 1;
            ((world->visibilityRegion) = ((void *)Cache_RequestPackSection(0, ((void *)(world->visibilityRegionTable)), focusX + focusZ * xCount + 1,
                world->visibilityResourceKey, world, CResource_UnpackRequest, "Vis Info")));
            Cache_LockResource(0, ((void *)(world->visibilityRegion)));
            Visdata_DecodeRegionGrid(world->visibilityRegionGrid, focusX, focusZ, ((DraftStreamData *)(((DraftStreamHandle *)(world->visibilityRegion))->data)), &viewers->position);
        }
        }
        z = firstZ;
        if(z<=lastZ && xCount > 0) {
        row = z * xCount;
        do {
            for (x = firstX, slot=x+row; x <= lastX; x++,slot=x+row) {
                        cell = &cells[slot];
                if (cell->occupied) continue;
                if (volume.min.x < cell->maxX && cell->minX < volume.max.x && cell->maxZ > volume.min.z &&
                    cell->minZ < volume.max.z) {
                    loaded = LocatePackSection(((void *)(world->sceneIndexData)), world->sceneDirectoryKey, slot, &size);
                    resource = Cache_RequestResource(0, loaded, loaded, size, 8, ((uintptr_t)(world)),
                                              Scene_BuildPlacedInstances, s_gridSectionText, 0);
                    if (resource) {
                        if (((DraftStreamData *)(resource->data))->count) {
                            ((entry->resource) = (resource));
                            ((entry->bounds) = (cell));
                            entry->ids[0] = x;
                            entry->ids[1] = z;
                            entry++;
                            count++;
                            if (count == WORLD_SECTORS_MAX) goto finished;
                        } else Cache_UnlockResource(0,(void *)resource);
                    }
                }
            }
            row+=xCount; z++;
        } while(z<=lastZ);
        }
finished:
        world->sectorEntryCount = count;
        world->sectorCount = count;
    }
}
/* One geometry vertex of a prop's collision mesh (stride from its section header). */
typedef struct ScenePoint { s16 x, y, z; } ScenePoint;
extern struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, void *);
extern s32 Statinst_GetPropModelIndex(PlacedProp *object);
extern signed char Statinst_GetPropGeometryIndex(PlacedProp *object);
extern DraftStreamHandle **Statinst_CollectPropResources(PlacedProp *object, s32 model, s32 index, DraftStreamHandle **nextResource);
extern void Statinst_DrawModel(PlacedProp *object);
extern DraftStreamHandle *Statinst_AcquireGeometry(PlacedProp *object, s32 index);
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
/* The resource list keeps its last slot for the null that ends it. */
enum { CACHED_RESOURCE_SLOTS = 3000 };

static void requireResourceSlot(void *const *list, void *const *next) {
    if (next - list >= CACHED_RESOURCE_SLOTS - 1) {
        G_Fatal("cached geometry holds more than %d resources", CACHED_RESOURCE_SLOTS - 1);
    }
}

void Scene_BuildCachedGeometry(Shared_World *world) {
    f32 matrix[16];
    CVector3 position;
    CVector3 transformed;
    void * resources[CACHED_RESOURCE_SLOTS];
    void * props[512];
    s32 resourceSize;
    s32 xCount;
    s32 z;
    s32 lastX;
    s32 lastZ;
    DraftStreamCell *cells;
    DraftStreamCell *cell;
    s32 propCount;
    void * *nextProp;
    s32 row;
    void * *nextResource;
    DraftStreamHandle *resource;
    struct CacheResourceBlockView *handle;
    DraftStreamHandle *geometry;
    DraftStreamTable *table;
    DraftStreamData *resourceData;
    DraftStreamTable *points;
    PlacedProp *prop;
    PlacedProp *objects;
    ScenePoint *point;
    s32 zCount;
    s32 x;
    s32 slot;
    s32 key;
    s32 p;
    s32 i;
    s32 count;
    s32 model;
    s32 resourceBytes;
    s32 propBytes;
    s32 offset;
    s32 *cache;
    f32 height;
    f32 maximum;
    s32 firstX;
    s32 size;
    nextResource = resources;
    nextProp = props;
    firstX = 0;
    z = 0;
    xCount = ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 0))->count;
    zCount = ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 2))->count;
    cells = ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 4))->data.cells;
    lastZ = zCount - 1;
    lastX = xCount - 1;
    if (z <= lastZ && xCount > 0) {
        row = z * xCount;
        do {
            for (x = firstX; x <= lastX; x++) {
                slot = x + row;
                cell = &cells[slot];
                if (cell->occupied == 0) {
                    key = LocatePackSection(((void *)(world->sceneIndexData)), world->sceneDirectoryKey, slot, &resourceSize);
                    resource = Cache_RequestResource(0, key, key, resourceSize, 4, ((uintptr_t)(world)), Scene_BuildPlacedInstances, s_gridSectionText, 1);
                    if (resource != 0) {
                        resourceData = ((DraftStreamData *)(resource->data));
                        if (resourceData->count != 0) {
                            Cache_LockResource(0, (CacheResourceNode *)resource);
                            requireResourceSlot(resources, nextResource);
                            ((*nextResource++) = (resource));
                            table = GetPackSection(resourceData, 0);
                            propCount = table->count;
                            objects = (PlacedProp *)table->data.bytes;
                            for (p = 0; p < propCount; p++) {
                                prop = &objects[p];
                                if (!((u32)prop->flags & 0x40u)) {
                                    ((prop->resource) = (resource));
                                    prop->bake = R_LevelLightPiece((uint32_t)slot, (uint32_t)p);
                                    Statinst_GiveWalls(prop);
                                    if (((u32)prop->flags & 4u) ||Statinst_GetPropModelIndex(prop) < 0) {
                                        ((*nextProp++) = (prop));
                                    } else {
                                        model = Statinst_GetPropModelIndex(prop);
                                        /* The collect call adds at most one resource. */
                                        requireResourceSlot(resources, nextResource);
                                        nextResource = (void * *)Statinst_CollectPropResources(prop, model, Statinst_GetPropGeometryIndex(prop), (DraftStreamHandle **)nextResource);
                                        /* A model prop draws each frame with the rest, so the list keeps it. */
                                        ((*nextProp++) = (prop));
                                    }
                                    if (nextProp - props >= (ptrdiff_t)(sizeof props / sizeof props[0]) - 1) {
                                        G_Fatal("cached geometry holds more than %d props", (int)(sizeof props / sizeof props[0]) - 1);
                                    }
                                    if (prop->min.y < world->maximumHeight) {
                                        world->maximumHeight = prop->min.y;
                                    }
                                }
                            }
                        }
                        Cache_UnlockResource(0, (CacheResourceNode *)resource);
                    }
                }
            }
            row += xCount;
            z++;
        } while (z <= lastZ);
    }
    ((*nextResource++) = (void *)(uintptr_t)(0));
    ((*nextProp++) = (void *)(uintptr_t)(0));
    /* The cache owns the resource and prop arrays. Native meshes live in the renderer. */
    resourceBytes = (s32)((u8 *)nextResource - (u8 *)resources);
    offset = (s32)(((u32)resourceBytes + 7u) & ~7u) + 24;
    propBytes = (s32)((u8 *)nextProp - (u8 *)props);
    size = (s32)(((u32)propBytes + 7u) & ~7u);
    count = offset;
    offset += size;
    handle = Cache_AllocateResource(0, offset, 3, "Multi player data");
    if (!handle)
        abort();
    ((world->geometryHandle) = (handle));
    cache = ((s32 *)(handle->data));
    ((world->geometryCache) = (cache));
    cache[0] = 2;
    cache[1] = 24;
    ((s32 *)(world->geometryCache))[2] = count;
    ((s32 *)(world->geometryCache))[3] = offset;
    memcpy(GetPackSection(((void *)(world->geometryCache)), 0), (const void *)resources, resourceBytes);
    memcpy(GetPackSection(((void *)(world->geometryCache)), 1), (const void *)props, propBytes);
}
void Scene_DrawCachedOpaqueGeometry(Shared_World *scene, void *camera) {
    PlacedProp *object;
    s32 pass;
    if (scene->geometryHandle == 0) {
        Cache_DrainAndCompactResources(0);
        Scene_BuildCachedGeometry(scene);
        if (scene->geometryHandle == 0) {
            return;
        }
    }
    /* The props draw natively each frame: opaque ones first, then the flagged pass. */
    for (pass = 0; pass < 2; pass++) {
        void **gobjects = (void **)GetPackSection(((void *)(scene->geometryCache)), 1);
        Geometry_BeginModelBatch();
        while (((uintptr_t)(*gobjects)) != 0) {
            object = ((PlacedProp *)(*gobjects++));
            /* A wall whose model was still on the way when the level was built is handed over here. */
            Statinst_GiveWalls(object);
            if (pass == 0 ? !((u32)object->flags & 4u) : ((u32)object->flags & 4u) != 0u) {
                Statinst_DrawModel(object);
            }
        }
        Geometry_FlushModelBatch();
    }
}
extern void Cache_ReleaseResource(void *cacheContext, void *resource);
/* One sector of the world: its model resource, its x/z extent and its cell in the streaming grid. */
typedef struct CBoundsRect_t {
    f32 m_MinX;
    f32 m_MinZ;
    f32 m_MaxX;
    f32 m_MaxZ;
} CBoundsRect_t;
/* The two instance sections of a sector's model pack as the loader builds them in memory: a kind word, a count and
 * then the instance array (placed props, then simple instances). */
typedef struct ScenePropSection {
    s32 kind;
    s32 count;
    PlacedProp props[1];
} ScenePropSection;
typedef struct SceneStaticSection {
    s32 kind;
    s32 count;
    StaticObject statics[1];
} SceneStaticSection;
extern s32 g_textureVariationBypassEnabled;
extern s32 g_gameLoopFrameCount;
extern s32 g_geometryFogEffectEnabled;
extern SharedPlayer *Gsky_FindScreenMessage(GameplayCamera *camera);
extern s32 Visdata_TestVisibilityGridBit(void *grid, s32 x, s32 z, s32 index);
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern void Statinst_RegisterGeometryResources(PlacedProp *prop);
extern s32 Statinst_UpdateDistanceFade(PlacedProp *prop, GameplayCamera *camera);
extern void Statinst_DrawDistanceFadedModel(PlacedProp *prop);
extern void Simpinst_RegisterModelVariantResources(StaticObject *object, void *camera);
extern void Simple_DrawCachedModel(StaticObject *object);
static __inline__ s32 SceneFindShip(SceneModelIdTable *table) {
    s32 i;
    s32 count = table->count;
    u16 *p = table->entries;
    for (i = 0; i < count; i++) {
        if (p[i] == 51) {
            return i;
        }
    }
    return -1;
}
/* Whether a fighter that a person plays is near enough for an event prop to run. */
static bool near_person(const PlacedProp *prop) {
    const f32 range = g_sceneActorVisibilityDistance;
    for (const SharedPlayer *player = (const SharedPlayer *)g_gameSession.menu[0].m_ActiveList.head; player != NULL;
         player = player->next) {
        const CVector3 at = player->actor.position0;
        if (Player_IsHumanSeat(player) && prop->min.x - range < at.x && at.x < prop->max.x + range &&
            prop->min.y - range < at.y && at.y < prop->max.y + range && prop->min.z - range < at.z &&
            at.z < prop->max.z + range) {
            return true;
        }
    }
    return false;
}

void Scene_QueueEventProps(Shared_World *world) {
    const s32 room = sizeof world->queued / sizeof world->queued[0];
    /* A match draws its level from the cached geometry, which runs no event prop. */
    if (g_textureVariationBypassEnabled == 0 && g_gameSettings.local != 0) {
        return;
    }
    const s32 ship = SceneFindShip((SceneModelIdTable *)world->modelIds);
    for (s32 i = 0; i < world->sectorCount; i++) {
        const ScenePropSection *section =
            GetPackSection(((struct CacheResourceNode *)world->sectors[i].resource)->data, 0);
        for (s32 p = 0; p < section->count; p++) {
            PlacedProp *prop = (PlacedProp *)&section->props[p];
            const ActorDefinitionHeader *definition = (const ActorDefinitionHeader *)prop->model;
            if (((u32)definition->gate & (u32)g_gameSettings.sceneMask) == 0 || ((u32)prop->flags & 8u) == 0 ||
                (prop->id == ship && g_gameSettings.local != 0)) {
                continue;
            }
            if (world->queuedCount < room && (((u32)definition->flags & 4u) != 0 || near_person(prop))) {
                world->queued[world->queuedCount++] = prop;
            }
        }
    }
}
/* Draws the pack arena in play for one view, with the viewport, scissor and fog the camera solved for it. A cartridge
 * level has none. */
static void Scene_DrawPackArena(const GameplayCamera *camera) {
    const Level *level = Level_InPlay();
    const CameraViewState *active;
    R_ModelState state = {0};
    if (level == NULL) {
        return;
    }
    active = Camera_ActiveViewState();
    if (active == NULL) {
        G_Fatal("the pack arena is drawn outside a camera view");
    }
    state.view = active->viewport;
    state.scissor = active->scissor;
    if (g_geometryFogEffectEnabled != 0) {
        state.fog = active->fog;
    }
    state.clock = (uint32_t)g_gameLoopFrameCount;
    const int status = LevelDraw_View(level, camera->viewProjection, camera->farPlane, &state);
    if (status != MOTECH_OK) {
        G_Fatal("%s did not draw, status %d", Level_ArenaOf(level)->name, status);
    }
}
void Scene_DrawVisibleInstances(Shared_World *world, GameplayCamera *camera) {
    Shared_World *scene;
    PlacedProp *props;
    PlacedProp *prop;
    void *model;
    s32 sectorIndex;
    s32 sectorCount;
    u32 mask;
    s32 viewMask;
    WorldSector *sector;
    WorldSector *sectors;
    StaticObject *statics;
    ScenePropSection *propSection;
    SceneStaticSection *staticSection;
    s32 propCount;
    s32 staticCount;
    s32 i;
    mask = g_gameSettings.sceneMask;
    viewMask = camera->floorSurface;
    world->drawableCount = 0;
    Scene_DrawPackArena(camera);
    if (g_textureVariationBypassEnabled == 0 && g_gameSettings.local != 0) {
        Scene_DrawCachedOpaqueGeometry(world, camera);
        return;
    }
    scene = world;
    Geometry_BeginModelBatch();
    scene->drawableCount = 0;
    sectorCount = scene->sectorCount;
    sectors = scene->sectors;
    /* An entry of the scene index is a cell of the streaming grid, row by row. */
    const s32 gridColumns =
        ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 0))->count;
    for (sectorIndex = 0; sectorIndex < sectorCount; sectorIndex++) {
        sector = &sectors[sectorIndex];
        if (!(((CBoundsRect_t *)(sector->bounds))->m_MaxX > camera->clipBounds[0].x && ((CBoundsRect_t *)(sector->bounds))->m_MinX < camera->clipBounds[1].x &&
              ((CBoundsRect_t *)(sector->bounds))->m_MaxZ > camera->clipBounds[0].z && ((CBoundsRect_t *)(sector->bounds))->m_MinZ < camera->clipBounds[1].z)) {
            continue;
        }
        Cache_MarkResourceInUse(0, ((struct CacheResourceNode *)(sector->resource)));
        model = ((struct CacheResourceNode *)(sector->resource))->data;
        propSection = GetPackSection(model, 0);
        propCount = propSection->count;
        props = propSection->props;
        for (i = 0; i < propCount; i++) {
            prop = props;
            prop += i;
            if (!((u32)((ActorDefinitionHeader *)(prop->model))->gate & (u32)mask)) {
                continue;
            }
            prop->resource = sector->resource;
            prop->bake = R_LevelLightPiece((uint32_t)(sector->ids[0] + sector->ids[1] * gridColumns), (uint32_t)i);
            Statinst_GiveWalls(prop);
            if (g_gameLoopFrameCount == 0) {
                Statinst_RegisterGeometryResources(prop);
            }
            if (scene->visibilityRegionPresent != 0 &&
                Visdata_TestVisibilityGridBit(scene->visibilityRegionGrid, sector->ids[0], sector->ids[1], i) == 0) {
                continue;
            }
            /* min and max are consecutive CVector3 members, which is the Box the frustum test takes. */
            if (camera->clipBounds[1].x > prop->min.x && camera->clipBounds[0].x < prop->max.x &&
                camera->clipBounds[1].z > prop->min.z && camera->clipBounds[0].z < prop->max.z &&
                camera->clipBounds[1].y > prop->min.y && camera->clipBounds[0].y < prop->max.y &&
                Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &prop->min)) {
                if (Statinst_UpdateDistanceFade(prop, camera)) {
                    if ((u32)prop->flags & 4u) {
                        if (scene->drawableCount != 64) {
                            ((scene->drawables[scene->drawableCount++]) = (prop));
                        }
                    } else {
                        Statinst_DrawDistanceFadedModel(prop);
                    }
                }
                prop->flags = (u16)((u32)prop->flags & ~0x200u);
            } else {
                prop->flags = (u16)((u32)prop->flags | 0x200u);
            }
        }
        staticSection = GetPackSection(model, 1);
        staticCount = staticSection->count;
        statics = staticSection->statics;
        for (i = 0; i < staticCount; i++) {
            statics[i].renderResource = sector->resource;
            if (g_gameLoopFrameCount == 0) {
                Simpinst_RegisterModelVariantResources(&statics[i], camera);
            }
            if (((u32)((ActorDefinitionHeader *)(statics[i].type))->gate & (u32)mask) &&!((u32)statics[i].flags & 1u) && ((u32)viewMask & (u32)statics[i].scene) &&
                camera->clipBounds[1].x > statics[i].bounds.min.x && camera->clipBounds[0].x < statics[i].bounds.max.x &&
                camera->clipBounds[1].z > statics[i].bounds.min.z && camera->clipBounds[0].z < statics[i].bounds.max.z &&
                camera->clipBounds[1].y > statics[i].bounds.min.y && camera->clipBounds[0].y < statics[i].bounds.max.y &&
                ((u32)statics[i].flags & 2u) && Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &statics[i].bounds)) {
                if ((u32)statics[i].flags & 0x20u) {
                    if (scene->drawableCount != 64) {
                        ((scene->drawables[scene->drawableCount++]) = (&statics[i]));
                    }
                } else {
                    Simple_DrawCachedModel(&statics[i]);
                }
            }
        }
    }
    Geometry_FlushModelBatch();
    if (scene->visibilityRegionPresent != 0) {
        Cache_UnlockResource(NULL, ((struct CacheResourceNode *)(scene->visibilityRegion)));
        Cache_ReleaseResource(NULL, ((struct CacheResourceNode *)(scene->visibilityRegion)));
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

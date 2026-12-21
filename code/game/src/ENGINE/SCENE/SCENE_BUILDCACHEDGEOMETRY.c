#include "PORT/STORAGE_VIEW.H"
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
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
#include "stddef.h"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ACTOR_DEFINITION.H"

/* SCENE_3.CPP */
/* Tag of the cell grid packs (the first .rodata of this unit; the items overlay reads it too). */
#if !defined(RAGE_NO_SDK_AUDIO) || defined(RAGE_BOOT_IMAGE_SOURCE)
const char s_gridSectionText[] = "grid section";
#endif
extern unsigned char g_cameraVolumeBoundsMinZ[];
#define g_cameraVolumeBoundsMinZ STORAGE_VIEW(g_cameraVolumeBoundsMinZ, DraftStreamPair)
#undef g_cResource_UnpackRequestEntry
extern unsigned char g_cResource_UnpackRequestEntry[];
#define g_cResource_UnpackRequestEntry STORAGE_VIEW(g_cResource_UnpackRequestEntry, char[])
extern s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);
extern void **Cache_RequestPackSection(s32, void *, s32, s32, void *, void *, void *);
extern void Cache_LockResource(void *, CacheResourceNode *);

void Scene_RequestVisibleGridSections(DraftStreamWorld *world)
{
    s32 xCount, firstX, count;
    DraftStreamCell *cells;
    DraftStreamViewer *viewers, *viewer;
    DraftStreamTable *table;
    f32 *xLow, *xHigh, *zLow, *zHigh;
    DraftStreamCell *cell;
    DraftStreamHandle *resource;
    DraftStreamEntry *entry;
    s32 zCount, lastX, firstZ, lastZ;
    s32 x, z, row, loaded, size, visible, slot;

#if __SIZEOF_POINTER__ > 4
    viewers = GUEST_GET(g_gameplayCameraList.camera, void *);
#else
#line 49
    viewers = (void *)g_gameplayCameraList.camera;
#endif
#line 50
    if (viewers) {
        firstX = count = 0;
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(world->grid, void *), 0);
#else
#line 52
        table = SetN64_GetPackSection(world->grid, 0);
#endif
#line 53
        firstZ=0;
        xLow = table->data.coordinates;
        xCount = table->count;
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(world->grid, void *), 1);
#else
#line 56
        table = SetN64_GetPackSection(world->grid, 1);
#endif
#line 57
        xHigh = table->data.coordinates;
        lastX = xCount - 1;
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(world->grid, void *), 2);
#else
#line 59
        table = SetN64_GetPackSection(world->grid, 2);
#endif
#line 60
        zLow = table->data.coordinates;
        zCount = table->count;
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(world->grid, void *), 3);
#else
#line 62
        table = SetN64_GetPackSection(world->grid, 3);
#endif
#line 63
        zHigh = table->data.coordinates;
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(world->grid, void *), 4);
#else
#line 64
        table = SetN64_GetPackSection(world->grid, 4);
#endif
#line 65
        lastZ = zCount - 1;
        cells = table->data.cells;
        while (firstX < xCount && xHigh[firstX] < g_cameraVolumeBounds.min.x) firstX++;
        while (lastX >= 0 && g_cameraVolumeBoundsMinZ.second < xLow[lastX]) lastX--;
        while (firstZ < zCount && zHigh[firstZ] < g_cameraVolumeBoundsMinZ.first) firstZ++;
        while (lastZ >= 0 && g_cameraVolumeMaxYzPair.second < zLow[lastZ]) lastZ--;
        entry = world->entries;
        { s32 focusX,focusZ;
        if (world->specialEnabled == 1) {
            focusX = (s32)((viewers->position.x - world->originX) / world->cellX);
            focusZ = (s32)((viewers->position.z - world->originZ) / world->cellZ);
        } else focusZ = focusX = -1;
        if (focusX < 0 || focusX >= xCount || focusZ < 0 || focusZ >= zCount) world->specialPresent = 0;
        else {
            world->specialPresent = 1;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(world->special, (void *)Cache_RequestPackSection(0, GUEST_GET(world->specialTable, void *), focusX + focusZ * xCount + 1,
                world->resourceKey, world, g_cResource_UnpackRequestEntry, "Vis Info"));
#else
#line 80
            world->special = (void *)Cache_RequestPackSection(0, world->specialTable, focusX + focusZ * xCount + 1,
                world->resourceKey, world, g_cResource_UnpackRequestEntry, "Vis Info");
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
            Cache_LockResource(0, GUEST_GET(world->special, void *));
#else
#line 82
            Cache_LockResource(0, (void *)world->special);
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
            Visdata_DecodeRegionGrid(world->specialState, focusX, focusZ, GUEST_GET(GUEST_GET(world->special, DraftStreamHandle *)->data, DraftStreamData *), &viewers->position);
#else
#line 83
            Visdata_DecodeRegionGrid(world->specialState, focusX, focusZ, world->special->data, &viewers->position);
#endif
#line 84
        }
        }
        z = firstZ;
        if(z<=lastZ) {
        row = z * xCount;
        do {
            for (x = firstX, slot=x+row; x <= lastX; x++,slot=x+row) {
                        cell = &cells[slot];
                if (cell->occupied) continue;
                visible = 0;
#if __SIZEOF_POINTER__ > 4
                for (viewer = viewers; viewer; viewer = GUEST_GET(viewer->next, DraftStreamViewer *)) {
#else
#line 94
                for (viewer = viewers; viewer; viewer = viewer->next) {
#endif
#line 95
                    if (viewer->minimum.x < cell->maxX && cell->minX < viewer->maximum.x &&
                        cell->maxZ > viewer->minimum.z && cell->minZ < viewer->maximum.z) {
                        visible = 1;
                        break;
                    }
                }
                if (visible) {
#if __SIZEOF_POINTER__ > 4
                    loaded = SetN64_LocatePackSection(GUEST_GET(world->table, void *), world->key, slot, &size);
#else
#line 102
                    loaded = SetN64_LocatePackSection(world->table, world->key, slot, &size);
#endif
#line 103
#if __SIZEOF_POINTER__ > 4
                    resource = Cache_RequestResource(0, loaded, loaded, size, 8, GUEST_WORD(s32, world),
#else
#line 103
                    resource = Cache_RequestResource(0, loaded, loaded, size, 8, GUEST_WORD(int, world),
#endif
#line 104
                                              g_scene_BuildPlacedInstancesEntry, s_gridSectionText, 0);
                    if (resource) {
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET(resource->data, DraftStreamData *)->count) {
#else
#line 106
                        if (resource->data->count) {
#endif
#line 107
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(entry->resource, resource);
#else
#line 107
                            entry->resource = resource;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(entry->cell, cell);
#else
#line 108
                            entry->cell = cell;
#endif
#line 109
                            entry->x = x;
                            entry->z = z;
                            entry++;
                            count++;
                            if (count == 128) goto finished;
                        } else Cache_UnlockResource(0,(void *)resource);
                    }
                }
            }
            row+=xCount; z++;
        } while(z<=lastZ);
        }
finished:
        world->entryCount = count;
        world->activeCount = count;
    }
}

/* One geometry vertex of a prop's collision mesh (stride from its section header). */
typedef struct ScenePoint { s16 x, y, z; } ScenePoint;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 220
extern Gfx *g_displayListCursor;
#endif
extern struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, void *);
extern s32 Statinst_GetPropModelIndex(ObjectSceneDrawCachedOpaqueGeometry *object);
extern signed char Statinst_GetPropGeometryIndex(ObjectSceneDrawCachedOpaqueGeometry *object);
extern DraftStreamHandle **Statinst_CollectPropResources(ObjectSceneDrawCachedOpaqueGeometry *object, s32 model, s32 index, DraftStreamHandle **nextResource);
extern void Statinst_DrawModel(ObjectSceneDrawCachedOpaqueGeometry *object);
extern DraftStreamHandle *Statinst_AcquireGeometry(ObjectSceneDrawCachedOpaqueGeometry *object, s32 index);
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);

#if __SIZEOF_POINTER__ > 4
extern void R_CaptureModelRecording(_Bool on); /* render/r_model_capture.h */
extern void R_CaptureReplayBegin(const void *key);
extern void R_CaptureReplayEnd(void);
extern unsigned long R_CaptureReplaySubmit(const void *key, const void *at);
#endif
void Scene_BuildCachedGeometry(DraftStreamWorld *world) {
    f32 matrix[16];
    CVector3 position;
    CVector3 transformed;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resources[3000];
    N64cGuestPtr props[512];
#else
#line 238
    DraftStreamHandle *resources[3000];
    ObjectSceneDrawCachedOpaqueGeometry *props[512];
#endif
    s32 resourceSize;
    s32 xCount;
    s32 z;
    s32 lastX;
    s32 lastZ;
    DraftStreamCell *cells;
    DraftStreamCell *cell;
    s32 propCount;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr *nextProp;
#else
#line 248
    ObjectSceneDrawCachedOpaqueGeometry **nextProp;
#endif
    Gfx *firstGfx;
    s32 row;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr *nextResource;
#else
#line 251
    DraftStreamHandle **nextResource;
#endif
    DraftStreamHandle *resource;
    struct CacheResourceBlockView *handle;
    DraftStreamHandle *geometry;
    DraftStreamTable *table;
    DraftStreamData *resourceData;
    DraftStreamTable *points;
    ObjectSceneDrawCachedOpaqueGeometry *prop;
    ObjectSceneDrawCachedOpaqueGeometry *objects;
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
    s32 gfxBytes;
    s32 offset;
    s32 *cache;
    f32 height;
    f32 maximum;
    s32 firstX;
    s32 size;

    nextResource = resources;
    nextProp = props;
    firstX = 0;
#if __SIZEOF_POINTER__ > 4
    firstGfx = GUEST_GET(g_displayListCursor, Gfx *);
    R_CaptureReplayBegin(world); /* the cache keeps its display list calls and a native replay of its parts */
#else
#line 277
    firstGfx = g_displayListCursor;
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 278
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 279
    gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_2);
#else
#line 280
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_2);
#else
#line 281
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_2);
#else
#line 282
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_2);
#else
#line 283
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_2);
#endif
    z = 0;
    Geometry_BeginModelBatch();
#if __SIZEOF_POINTER__ > 4
    xCount = ((DraftStreamTable *)SetN64_GetPackSection(GUEST_GET(world->grid, void *), 0))->count;
#else
#line 195
    xCount = ((DraftStreamTable *)SetN64_GetPackSection(world->grid, 0))->count;
#endif
#line 196
#if __SIZEOF_POINTER__ > 4
    zCount = ((DraftStreamTable *)SetN64_GetPackSection(GUEST_GET(world->grid, void *), 2))->count;
#else
#line 196
    zCount = ((DraftStreamTable *)SetN64_GetPackSection(world->grid, 2))->count;
#endif
#line 197
#if __SIZEOF_POINTER__ > 4
    cells = ((DraftStreamTable *)SetN64_GetPackSection(GUEST_GET(world->grid, void *), 4))->data.cells;
#else
#line 197
    cells = ((DraftStreamTable *)SetN64_GetPackSection(world->grid, 4))->data.cells;
#endif
#line 198
    lastZ = zCount - 1;
    lastX = xCount - 1;
    if (z <= lastZ) {
        row = z * xCount;
        do {
            for (x = firstX; x <= lastX; x++) {
                slot = x + row;
                cell = &cells[slot];
                if (cell->occupied == 0) {
#if __SIZEOF_POINTER__ > 4
                    key = SetN64_LocatePackSection(GUEST_GET(world->table, void *), world->key, slot, &resourceSize);
#else
#line 207
                    key = SetN64_LocatePackSection(world->table, world->key, slot, &resourceSize);
#endif
#line 208
#if __SIZEOF_POINTER__ > 4
                    resource = Cache_RequestResource(0, key, key, resourceSize, 4, GUEST_WORD(s32, world), g_scene_BuildPlacedInstancesEntry, s_gridSectionText, 1);
#else
#line 208
                    resource = Cache_RequestResource(0, key, key, resourceSize, 4, (s32)world, g_scene_BuildPlacedInstancesEntry, s_gridSectionText, 1);
#endif
#line 209
                    if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
                        resourceData = GUEST_GET(resource->data, DraftStreamData *);
#else
#line 210
                        resourceData = resource->data;
#endif
#line 211
                        if (resourceData->count != 0) {
                            Cache_LockResource(0, (CacheResourceNode *)resource);
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(*nextResource++, resource);
#else
#line 213
                            *nextResource++ = resource;
#endif
                            table = SetN64_GetPackSection(resourceData, 0);
                            propCount = table->count;
                            objects = table->data.objects;
                            for (p = 0; p < propCount; p++) {
                                prop = &objects[p];
                                if (!(prop->flags & 0x40)) {
#if __SIZEOF_POINTER__ > 4
                                    GUEST_SET(prop->resource, resource);
#else
#line 220
                                    prop->resource = resource;
#endif
#line 221
                                    if ((prop->flags & 4) || Statinst_GetPropModelIndex(prop) < 0) {
#if __SIZEOF_POINTER__ > 4
                                        GUEST_SET(*nextProp++, prop);
#else
#line 222
                                        *nextProp++ = prop;
#endif
                                    } else {
                                        model = Statinst_GetPropModelIndex(prop);
#if __SIZEOF_POINTER__ > 4
                                        nextResource = (N64cGuestPtr *)Statinst_CollectPropResources(prop, model, Statinst_GetPropGeometryIndex(prop), (DraftStreamHandle **)nextResource);
#else
#line 225
                                        nextResource = Statinst_CollectPropResources(prop, model, Statinst_GetPropGeometryIndex(prop), nextResource);
#endif
                                        Statinst_DrawModel(prop);
                                    }
                                    geometry = Statinst_AcquireGeometry(prop, Statinst_GetPropGeometryIndex(prop));
                                    if (geometry != 0) {
#if __SIZEOF_POINTER__ > 4
                                        points = SetN64_GetPackSection(GUEST_GET(geometry->data, void *), 0);
#else
#line 230
                                        points = SetN64_GetPackSection(geometry->data, 0);
#endif
#line 231
                                        count = points->count;
                                        Graphu64_ConvertMatrixToFloat(matrix, &prop->transform);
                                        for (i = 0; i < count; i++) {
                                            point = (ScenePoint *)(points->data.bytes + i * points->stride);
                                            position.x = (f32)point->x;
                                            position.y = (f32)point->y;
                                            position.z = (f32)point->z;
                                            Graphu64_TransformPoint(matrix, &position, &transformed);
                                            height = transformed.y;
                                            maximum = world->maximumHeight;
                                            if (!(height <= maximum)) height = maximum;
                                            world->maximumHeight = height;
                                        }
                                        Cache_UnlockResource(0, (CacheResourceNode *)geometry);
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
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(*nextResource++, 0);
    GUEST_SET_WORD(*nextProp++, 0);
#else
#line 258
    *nextResource++ = 0;
    *nextProp++ = 0;
#endif
    Geometry_FlushModelBatch();
    /* Cache blob: header {3 sections, offsets}, then the resource list, the prop list and the display list, each 8-aligned. */
    resourceBytes = (u8 *)nextResource - (u8 *)resources;
    offset = ((resourceBytes + 7) & ~7) + 24;
    propBytes = (u8 *)nextProp - (u8 *)props;
    size = propBytes + 7;
    size &= ~7;
    count = offset;
    offset += size;
#if __SIZEOF_POINTER__ > 4
    gSPEndDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 268
    gSPEndDisplayList(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gfxBytes = (u8 *)GUEST_GET(g_displayListCursor, Gfx *) - (u8 *)firstGfx;
#else
#line 269
    gfxBytes = (u8 *)g_displayListCursor - (u8 *)firstGfx;
#endif
    handle = Cache_AllocateResource(0, offset + ((gfxBytes + 7) & ~7), 3, "Multi player data");
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(world->cacheHandle, handle);
#else
#line 271
    world->cacheHandle = handle;
#endif
#line 272
#if __SIZEOF_POINTER__ > 4
    cache = GUEST_GET(handle->data, s32 *);
#else
#line 272
    cache = handle->data;
#endif
#line 273
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(world->cache, cache);
#else
#line 273
    world->cache = cache;
#endif
#line 274
    cache[0] = 3;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(world->cache, s32 *)[1] = 24;
#else
#line 275
    world->cache[1] = 24;
#endif
#line 276
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(world->cache, s32 *)[2] = count;
#else
#line 276
    world->cache[2] = count;
#endif
#line 277
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(world->cache, s32 *)[3] = offset;
#else
#line 277
    world->cache[3] = offset;
#endif
#line 278
#if __SIZEOF_POINTER__ > 4
    Libc_CopyBytes(SetN64_GetPackSection(GUEST_GET(world->cache, void *), 0), resources, resourceBytes);
#else
#line 278
    Libc_CopyBytes(SetN64_GetPackSection(world->cache, 0), resources, resourceBytes);
#endif
#line 279
#if __SIZEOF_POINTER__ > 4
    Libc_CopyBytes(SetN64_GetPackSection(GUEST_GET(world->cache, void *), 1), props, propBytes);
#else
#line 279
    Libc_CopyBytes(SetN64_GetPackSection(world->cache, 1), props, propBytes);
#endif
#line 280
#if __SIZEOF_POINTER__ > 4
    Libc_CopyBytes(SetN64_GetPackSection(GUEST_GET(world->cache, void *), 2), firstGfx, gfxBytes);
#else
#line 280
    Libc_CopyBytes(SetN64_GetPackSection(world->cache, 2), firstGfx, gfxBytes);
#endif
#line 281
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_displayListCursor, firstGfx);
    R_CaptureReplayEnd();
#else
#line 281
    g_displayListCursor = firstGfx;
#endif
}

/* SCENE_4.CPP */
/* Draws a scene through cached display lists: loads the scene if needed (returning if that fails), calls the model's base list, and on first use records two lists in the frame's command stream, one for objects without flag 4 and one for objects with it, each drawn through Statinst_DrawModel inside a Geometry_BeginModelBatch pass and preceded by a branch past its end; finally calls the first cached list. */

void Scene_DrawCachedOpaqueGeometry(SceneSceneDrawCachedOpaqueGeometry *scene, void *camera) {
    ObjectSceneDrawCachedOpaqueGeometry **objects;
    ObjectSceneDrawCachedOpaqueGeometry *object;
    Gfx *branch;
    s32 pass;

    if (scene->loaded == 0) {
        Cache_DrainAndCompactResources(0);
        Scene_BuildCachedGeometry(scene);
        if (scene->loaded == 0) {
            return;
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (R_CaptureReplaySubmit(scene, GUEST_GET(g_displayListCursor, Gfx *)) == 0) {
        gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(unsigned int, SetN64_GetPackSection(GUEST_GET(scene->model, void *), 2)));
    }
#else
#line 300
    gSPDisplayList(g_displayListCursor++, (unsigned int)SetN64_GetPackSection(scene->model, 2));
#endif
#line 301
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(scene->lists[0])== 0) {
#else
#line 301
    if (scene->lists[0] == 0) {
#endif
#line 302
        for (pass = 0; pass < 2; pass++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(scene->lists[pass], GUEST_GET(g_displayListCursor, Gfx *));
            R_CaptureReplayBegin(&scene->lists[pass]); /* the kept list of the pass and its native replay */
#else
#line 303
            scene->lists[pass] = g_displayListCursor;
#endif
#line 304
#if __SIZEOF_POINTER__ > 4
            gSPBranchList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0);
#else
#line 304
            gSPBranchList(g_displayListCursor++, 0);
#endif
            Geometry_BeginModelBatch();
#if __SIZEOF_POINTER__ > 4
            {
                N64cGuestPtr *gobjects = SetN64_GetPackSection(GUEST_GET(scene->model, void *), 1);
                while (GUEST_GET_WORD(*gobjects) != 0) {
                    object = GUEST_GET(*gobjects++, ObjectSceneDrawCachedOpaqueGeometry *);
                    switch (pass) {
                    case 0:
                        if (!(object->flags & 4)) {
                            Statinst_DrawModel(object);
                        }
                        break;
                    case 1:
                        if (object->flags & 4) {
                            Statinst_DrawModel(object);
                        }
                        break;
                    }
                }
            }
#else
#line 306
            objects = SetN64_GetPackSection(scene->model, 1);
#line 307
            while (*objects != 0) {
                object = *objects++;
                switch (pass) {
                case 0:
                    if (!(object->flags & 4)) {
                        Statinst_DrawModel(object);
                    }
                    break;
                case 1:
                    if (object->flags & 4) {
                        Statinst_DrawModel(object);
                    }
                    break;
                }
            }
#endif
            Geometry_FlushModelBatch();
#if __SIZEOF_POINTER__ > 4
            gSPEndDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 323
            gSPEndDisplayList(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
            R_CaptureReplayEnd();
            gSPBranchList(((Gfx *)n64c_guest_postinc(&(scene->lists[pass]), (long)sizeof(Gfx))), GUEST_WORD(unsigned int, GUEST_GET(g_displayListCursor, Gfx *)));
        }
    }
    if (R_CaptureReplaySubmit(&scene->lists[0], GUEST_GET(g_displayListCursor, Gfx *)) == 0) {
        gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((unsigned int)GUEST_GET_WORD(scene->lists[0])));
    }
#else
#line 324
            gSPBranchList(scene->lists[pass]++, (unsigned int)g_displayListCursor);
        }
    }
    gSPDisplayList(g_displayListCursor++, (unsigned int)scene->lists[0]);
#endif
#line 328
}

extern void Cache_ReleaseResource(void *cacheContext, void *resource);

/* One sector of the world: its model resource, its x/z extent and its cell in the streaming grid. */
/* Views of the SN debug records this pass reads, with their original member names: CScene_t (0x1B930 bytes),
 * CActiveGridSection_t (0xC), CBoundsRect_t (0x10), CGameStaticInstance_t (0xE8) and CGameSimpleInstance_t (0x1C8). */
typedef struct CBoundsRect_t {
    f32 m_MinX;
    f32 m_MinZ;
    f32 m_MaxX;
    f32 m_MaxZ;
} CBoundsRect_t;
#if __SIZEOF_POINTER__ > 4
typedef struct CActiveGridSection_t {
    N64cGuestPtr m_pmeGridSection;
    N64cGuestPtr m_pBoundsRect;
    u16 gridSectionX;
    u16 gridSectionZ;
} CActiveGridSection_t;
#else
#line 341
typedef struct CActiveGridSection_t {
    struct CacheResourceNode *m_pmeGridSection;
    CBoundsRect_t *m_pBoundsRect;
    u16 gridSectionX;
    u16 gridSectionZ;
} CActiveGridSection_t;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct CGameStaticInstance_t {
    char pad0[0x4];
    u16 m_nObjType; /* ih.m_nObjType */
    char pad6[0x18 - 0x6];
    N64cGuestPtr m_pI; /* ih.m_pI */
    char pad1C[0x4];
    N64cGuestPtr m_pmeGridSection;
    char pad24[0xB8 - 0x24];
    Box m_Bounds;
    char padD0[0xD8 - 0xD0];
    u16 m_wFlags; /* 4 drawn late, 8 static event, 0x200 culled */
    char padDA[0xE8 - 0xDA];
} CGameStaticInstance_t;
#else
#line 347
typedef struct CGameStaticInstance_t {
    char pad0[0x4];
    u16 m_nObjType; /* ih.m_nObjType */
    char pad6[0x18 - 0x6];
    ActorDefinitionHeader *m_pI; /* ih.m_pI */
    char pad1C[0x4];
    struct CacheResourceNode *m_pmeGridSection;
    char pad24[0xB8 - 0x24];
    Box m_Bounds;
    char padD0[0xD8 - 0xD0];
    u16 m_wFlags; /* 4 drawn late, 8 static event, 0x200 culled */
    char padDA[0xE8 - 0xDA];
} CGameStaticInstance_t;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct CGameSimpleInstance_t {
    char pad0[0x18];
    N64cGuestPtr m_pI; /* ah.ih.m_pI */
    char pad1C[0x60 - 0x1C];
    N64cGuestPtr m_pmeGridSection;
    char pad64[0x17C - 0x64];
    Box m_Bounds;
    char pad194[0x19C - 0x194];
    u16 m_wFlags; /* 1 hidden, 2 frustum tested, 0x20 drawn late */
    char pad19E[0x1C0 - 0x19E];
    s32 m_VisBits;
    char pad1C4[0x4];
} CGameSimpleInstance_t;
#else
#line 360
typedef struct CGameSimpleInstance_t {
    char pad0[0x18];
    ActorDefinitionHeader *m_pI; /* ah.ih.m_pI */
    char pad1C[0x60 - 0x1C];
    struct CacheResourceNode *m_pmeGridSection;
    char pad64[0x17C - 0x64];
    Box m_Bounds;
    char pad194[0x19C - 0x194];
    u16 m_wFlags; /* 1 hidden, 2 frustum tested, 0x20 drawn late */
    char pad19E[0x1C0 - 0x19E];
    s32 m_VisBits;
    char pad1C4[0x4];
} CGameSimpleInstance_t;
#endif
typedef struct ScenePropSection {
    s32 kind;
    s32 count;
    CGameStaticInstance_t props[1];
} ScenePropSection;
typedef struct SceneStaticSection {
    s32 kind;
    s32 count;
    CGameSimpleInstance_t statics[1];
} SceneStaticSection;
#if __SIZEOF_POINTER__ > 4
typedef struct CScene_t {
    char pad0[0x94];
    N64cGuestPtr m_pusObjectTypes;
    char pad98[0xB4C - 0x98];
    N64cGuestPtr m_pStaticEventsInstances[64];
    s32 m_nStaticEventsInstances;
    char padC50[0x10BC - 0xC50];
    s32 m_nTransparentInstances;
    N64cGuestPtr m_pTransparentInstances[64];
    char pad11C0[0x1504 - 0x11C0];
    s32 m_nActiveGridSections;
    CActiveGridSection_t m_ActiveGridSections[128];
    char pad1B08[0x1B6B0 - 0x1B08];
    N64cGuestPtr m_pmeVisibilityData;
    char m_VisData[604]; /* CVisibilityData_t */
    char pad1B910[0x1B928 - 0x1B910];
    s32 m_bVisibilityValid;
    char pad1B92C[0x1B930 - 0x1B92C];
} CScene_t;
#else
#line 383
typedef struct CScene_t {
    char pad0[0x94];
    SceneModelIdTable *m_pusObjectTypes;
    char pad98[0xB4C - 0x98];
    CGameStaticInstance_t *m_pStaticEventsInstances[64];
    s32 m_nStaticEventsInstances;
    char padC50[0x10BC - 0xC50];
    s32 m_nTransparentInstances;
    void *m_pTransparentInstances[64];
    char pad11C0[0x1504 - 0x11C0];
    s32 m_nActiveGridSections;
    CActiveGridSection_t m_ActiveGridSections[128];
    char pad1B08[0x1B6B0 - 0x1B08];
    struct CacheResourceNode *m_pmeVisibilityData;
    char m_VisData[604]; /* CVisibilityData_t */
    char pad1B910[0x1B928 - 0x1B910];
    s32 m_bVisibilityValid;
    char pad1B92C[0x1B930 - 0x1B92C];
} CScene_t;
#endif

extern s32 g_textureVariationBypassEnabled;
extern s32 g_gameLoopFrameCount;
extern SharedCameraOwnerView *Gsky_FindScreenMessage(GameplayCamera *camera);
extern s32 Visdata_TestVisibilityGridBit(void *grid, s32 x, s32 z, s32 index);
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern void Statinst_RegisterGeometryResources(CGameStaticInstance_t *prop);
extern s32 Statinst_UpdateDistanceFade(CGameStaticInstance_t *prop, GameplayCamera *camera);
extern void Statinst_DrawDistanceFadedModel(CGameStaticInstance_t *prop);
extern void Simpinst_RegisterModelVariantResources(CGameSimpleInstance_t *object, int camera);
extern void Simple_DrawCachedModel(CGameSimpleInstance_t *object);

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
void Scene_DrawVisibleInstances(CScene_t *world, GameplayCamera *camera) {
    CScene_t *scene;
    CGameStaticInstance_t *props;
    CGameStaticInstance_t *prop;
    s32 model;
    s32 sectorIndex;
    s32 sectorCount;
    u32 mask;
    s32 viewMask;
    s32 shipModel;
    s32 showShip;
    SharedCameraOwnerView *player;
    CActiveGridSection_t *sector;
    CActiveGridSection_t *sectors;
    CGameSimpleInstance_t *statics;
    ScenePropSection *propSection;
    SceneStaticSection *staticSection;
    s32 propCount;
    s32 staticCount;
    s32 queued;
    s32 i;

    mask = g_gameSettings.sceneMask;
    viewMask = camera->floorSurface;
    world->m_nTransparentInstances = 0;
#if defined(VERSION_US_REV1)
    if (g_textureVariationBypassEnabled == 0 && g_gameSettings.local != 0) {
#else
    if (g_gameSettings.local != 0) {
#endif
        Scene_DrawCachedOpaqueGeometry(world, camera);
        return;
    }
    player = Gsky_FindScreenMessage(camera);
#if __SIZEOF_POINTER__ > 4
    shipModel = SceneFindShip(GUEST_GET(world->m_pusObjectTypes, SceneModelIdTable *));
#else
#line 459
    shipModel = SceneFindShip(world->m_pusObjectTypes);
#endif
    showShip = 0;
    if (player != NULL && shipModel != -1) {
        showShip = g_gameSettings.local == 0;
    }
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 464
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 465
    gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
    scene = world;
    Geometry_BeginModelBatch();
    scene->m_nTransparentInstances = 0;
    if (player != NULL && (player->movementFlags & 0x100)) {
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_1);
#else
#line 470
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_1);
#else
#line 471
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_1);
#else
#line 472
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_1);
#else
#line 473
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_1);
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_2);
#else
#line 475
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_2);
#else
#line 476
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_2);
#else
#line 477
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_2);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_2);
#else
#line 478
        gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_2);
#endif
    }
    sectorCount = scene->m_nActiveGridSections;
    sectors = scene->m_ActiveGridSections;
    for (sectorIndex = 0; sectorIndex < sectorCount; sectorIndex++) {
        sector = &sectors[sectorIndex];
#if __SIZEOF_POINTER__ > 4
        if (!(GUEST_GET(sector->m_pBoundsRect, CBoundsRect_t *)->m_MaxX > camera->clipBounds[0].x && GUEST_GET(sector->m_pBoundsRect, CBoundsRect_t *)->m_MinX < camera->clipBounds[1].x &&
#else
#line 484
        if (!(sector->m_pBoundsRect->m_MaxX > camera->clipBounds[0].x && sector->m_pBoundsRect->m_MinX < camera->clipBounds[1].x &&
#endif
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(sector->m_pBoundsRect, CBoundsRect_t *)->m_MaxZ > camera->clipBounds[0].z && GUEST_GET(sector->m_pBoundsRect, CBoundsRect_t *)->m_MinZ < camera->clipBounds[1].z)) {
#else
#line 485
              sector->m_pBoundsRect->m_MaxZ > camera->clipBounds[0].z && sector->m_pBoundsRect->m_MinZ < camera->clipBounds[1].z)) {
#endif
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        Cache_MarkResourceInUse(0, GUEST_GET(sector->m_pmeGridSection, struct CacheResourceNode *));
#else
#line 488
        Cache_MarkResourceInUse(0, sector->m_pmeGridSection);
#endif
#if __SIZEOF_POINTER__ > 4
        model = GUEST_GET(sector->m_pmeGridSection, struct CacheResourceNode *)->data;
#else
#line 489
        model = sector->m_pmeGridSection->data;
#endif
        propSection = SetN64_GetPackSection(GUEST_PTR(model, void *), 0);
#line 491
        propCount = propSection->count;
        props = propSection->props;
        for (i = 0; i < propCount; i++) {
            prop = props;
            prop += i;
            queued = 0;
#if __SIZEOF_POINTER__ > 4
            if (!(GUEST_GET(prop->m_pI, ActorDefinitionHeader *)->gate & mask)) {
#else
#line 497
            if (!(prop->m_pI->gate & mask)) {
#endif
                continue;
            }
            prop->m_pmeGridSection = sector->m_pmeGridSection;
            if (g_gameLoopFrameCount == 0) {
                Statinst_RegisterGeometryResources(prop);
            }
#if __SIZEOF_POINTER__ > 4
            if ((prop->m_wFlags & 8) && (GUEST_GET(prop->m_pI, ActorDefinitionHeader *)->flags & 4)) {
#else
#line 504
            if ((prop->m_wFlags & 8) && (prop->m_pI->flags & 4)) {
#endif
                queued = 1;
                if (prop->m_nObjType == shipModel) {
                    if (showShip && scene->m_nStaticEventsInstances != 64) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++], prop);
#else
#line 508
                        scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++] = prop;
#endif
                    }
                } else if (scene->m_nStaticEventsInstances != 64) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++], prop);
#else
#line 511
                    scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++] = prop;
#endif
                }
            }
            if (scene->m_bVisibilityValid != 0 &&
                Visdata_TestVisibilityGridBit(scene->m_VisData, sector->gridSectionX, sector->gridSectionZ, i) == 0) {
                continue;
            }
            if (camera->clipBounds[1].x > prop->m_Bounds.min.x && camera->clipBounds[0].x < prop->m_Bounds.max.x &&
                camera->clipBounds[1].z > prop->m_Bounds.min.z && camera->clipBounds[0].z < prop->m_Bounds.max.z &&
                camera->clipBounds[1].y > prop->m_Bounds.min.y && camera->clipBounds[0].y < prop->m_Bounds.max.y &&
                Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &prop->m_Bounds)) {
                if ((prop->m_wFlags & 8) && !queued && (prop->m_nObjType != shipModel || showShip)) {
                    if (scene->m_nStaticEventsInstances != 64) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++], prop);
#else
#line 524
                        scene->m_pStaticEventsInstances[scene->m_nStaticEventsInstances++] = prop;
#endif
                    }
                }
                if (Statinst_UpdateDistanceFade(prop, camera)) {
                    if (prop->m_wFlags & 4) {
                        if (scene->m_nTransparentInstances != 64) {
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(scene->m_pTransparentInstances[scene->m_nTransparentInstances++], prop);
#else
#line 530
                            scene->m_pTransparentInstances[scene->m_nTransparentInstances++] = prop;
#endif
                        }
                    } else {
                        Statinst_DrawDistanceFadedModel(prop);
                    }
                }
                prop->m_wFlags &= ~0x200;
            } else {
                prop->m_wFlags |= 0x200;
            }
        }
        staticSection = SetN64_GetPackSection(GUEST_PTR(model, void *), 1);
#line 542
        staticCount = staticSection->count;
        statics = staticSection->statics;
        for (i = 0; i < staticCount; i++) {
            statics[i].m_pmeGridSection = sector->m_pmeGridSection;
            if (g_gameLoopFrameCount == 0) {
                Simpinst_RegisterModelVariantResources(&statics[i], GUEST_WORD(int, camera));
            }
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(statics[i].m_pI, ActorDefinitionHeader *)->gate & mask) && !(statics[i].m_wFlags & 1) && (viewMask & statics[i].m_VisBits) &&
#else
#line 549
            if ((statics[i].m_pI->gate & mask) && !(statics[i].m_wFlags & 1) && (viewMask & statics[i].m_VisBits) &&
#endif
                camera->clipBounds[1].x > statics[i].m_Bounds.min.x && camera->clipBounds[0].x < statics[i].m_Bounds.max.x &&
                camera->clipBounds[1].z > statics[i].m_Bounds.min.z && camera->clipBounds[0].z < statics[i].m_Bounds.max.z &&
                camera->clipBounds[1].y > statics[i].m_Bounds.min.y && camera->clipBounds[0].y < statics[i].m_Bounds.max.y &&
                (statics[i].m_wFlags & 2) && Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &statics[i].m_Bounds)) {
                if (statics[i].m_wFlags & 0x20) {
                    if (scene->m_nTransparentInstances != 64) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(scene->m_pTransparentInstances[scene->m_nTransparentInstances++], &statics[i]);
#else
#line 556
                        scene->m_pTransparentInstances[scene->m_nTransparentInstances++] = &statics[i];
#endif
                    }
                } else {
                    Simple_DrawCachedModel(&statics[i]);
                }
            }
        }
    }
    Geometry_FlushModelBatch();
    if (scene->m_bVisibilityValid != 0) {
#if __SIZEOF_POINTER__ > 4
        Cache_UnlockResource(NULL, GUEST_GET(scene->m_pmeVisibilityData, struct CacheResourceNode *));
#else
#line 566
        Cache_UnlockResource(NULL, scene->m_pmeVisibilityData);
#endif
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(scene->m_pmeVisibilityData, struct CacheResourceNode *));
#else
#line 567
        Cache_ReleaseResource(NULL, scene->m_pmeVisibilityData);
#endif
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_BUILDCACHEDGEOMETRY_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_BUILDCACHEDGEOMETRY_C.H"
#endif
#endif
/* end of guest layout checks */

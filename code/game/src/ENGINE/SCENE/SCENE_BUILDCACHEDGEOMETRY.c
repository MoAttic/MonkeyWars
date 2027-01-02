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
#include "renderer/r_world.h"
#include "COMMON/MODEL_RENDER.H"
#include "LIGHTING/LIT_MODEL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "qcommon/com_note.h"
#include "qcommon/com_opaque.h"
#include "ENGINE/SCENE/SCENE_BUILDCACHEDGEOMETRY.H"
extern void Statinst_GiveWalls(PlacedProp *owner);
#include "motech/status.h"
/* SCENE_3.CPP */
/* Tag of the cell grid packs (the first .rodata of this unit; the items overlay reads it too). */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const char s_gridSectionText[] = "grid section";
#endif

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void **Cache_RequestPackSection(s32, void *, s32, s32, void *, void *, const void *);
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

/* The first and the last of a count of spans along one axis that a range touches. */
static void clip_spans(const f32 *low, const f32 *high, f32 from, f32 to, s32 count, s32 *first, s32 *last) {
    *first = 0;
    *last = count - 1;
    while (*first < count && high[*first] < from) ++*first;
    while (*last >= 0 && to < low[*last]) --*last;
}

/* Loads what can be seen from the cell of the visibility grid a view stands in. The region is absent without a view, with
 * the grid off and outside the grid. */
static void load_visibility_region(Shared_World *world, GameplayCamera *viewers, s32 xCount, s32 zCount) {
    s32 focusX = -1, focusZ = -1;
    if (viewers && world->visibilityRegionEnabled == 1) {
        focusX = (s32)((viewers->position.x - world->visibilityOriginX) / world->visibilityCellX);
        focusZ = (s32)((viewers->position.z - world->visibilityOriginZ) / world->visibilityCellZ);
    }
    const bool offX = focusX < 0 || focusX >= xCount;
    const bool offZ = focusZ < 0 || focusZ >= zCount;
    if (offX || offZ) {
        world->visibilityRegionPresent = 0;
        return;
    }
    world->visibilityRegionPresent = 1;
    ((world->visibilityRegion) = ((void *)Cache_RequestPackSection(0, ((void *)(world->visibilityRegionTable)), focusX + focusZ * xCount + 1,
        world->visibilityResourceKey, world, (void *)CResource_UnpackRequest, "Vis Info")));
    Cache_LockResource(0, ((void *)(world->visibilityRegion)));
    Visdata_DecodeRegionGrid((struct ResourceBitGrid *)(void *)world->visibilityRegionGrid, focusX, focusZ, ((DraftStreamData *)(((DraftStreamHandle *)(world->visibilityRegion))->data)), &viewers->position);
}

/* Whether a grid cell with something in it reaches into a volume. */
static bool spans_meet(f32 low, f32 high, f32 otherLow, f32 otherHigh) {
    return low < otherHigh && otherLow < high;
}

static bool cell_is_wanted(const DraftStreamCell *cell, const Box *volume) {
    if (cell->occupied) {
        return false;
    }
    return spans_meet(volume->min.x, volume->max.x, cell->minX, cell->maxX) &&
           spans_meet(volume->min.z, volume->max.z, cell->minZ, cell->maxZ);
}

/* Requests one cell of the grid as the given sector of the world, and tells whether the sector is filled. A cell with
 * nothing placed in it fills none. */
static bool load_sector(Shared_World *world, WorldSector *entry, DraftStreamCell *cell, s32 x, s32 z, s32 slot) {
    s32 size;
    const s32 loaded = LocatePackSection(((void *)(world->sceneIndexData)), world->sceneDirectoryKey, slot, &size);
    DraftStreamHandle *resource = Cache_RequestResource(0, (u32)loaded, (u32)loaded, (u32)size, 8, ((uintptr_t)(world)),
                                                        (void *)Scene_BuildPlacedInstances, s_gridSectionText, 0);
    if (!resource) {
        return false;
    }
    if (!((DraftStreamData *)(resource->data))->count) {
        Cache_UnlockResource(0,(void *)resource);
        return false;
    }
    entry->resource = resource;
    entry->bounds = cell;
    entry->ids[0] = (u16)x;
    entry->ids[1] = (u16)z;
    return true;
}

/* Loads the cells of the level grid in the box of section_volume. A match without a view loads them too, because rays and lights read them.
 * The level behind the menus has neither a view nor a fighter and loads none. */
void Scene_RequestVisibleGridSections(Shared_World *world)
{
    s32 xCount, zCount, firstX, lastX, firstZ, lastZ;
    s32 count = 0;
    GameplayCamera *viewers;
    Box volume;
    DraftStreamTable *xLow, *xHigh, *zLow, *zHigh;
    DraftStreamCell *cells;
    viewers = g_gameSession.players->active.head;
    const bool nobody = viewers == NULL && g_gameSession.menu[0].m_ActiveList.head == NULL;
    if (!world->gridBoundsAndSections || nobody) {
        return;
    }
    volume = section_volume(viewers);
    xLow = GetPackSection(((void *)(world->gridBoundsAndSections)), 0);
    xHigh = GetPackSection(((void *)(world->gridBoundsAndSections)), 1);
    zLow = GetPackSection(((void *)(world->gridBoundsAndSections)), 2);
    zHigh = GetPackSection(((void *)(world->gridBoundsAndSections)), 3);
    cells = (DraftStreamCell *)(void *)((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 4))->data;
    xCount = xLow->count;
    zCount = zLow->count;
    clip_spans((f32 *)(void *)xLow->data, (f32 *)(void *)xHigh->data, volume.min.x, volume.max.x, xCount, &firstX, &lastX);
    clip_spans((f32 *)(void *)zLow->data, (f32 *)(void *)zHigh->data, volume.min.z, volume.max.z, zCount, &firstZ, &lastZ);
    load_visibility_region(world, viewers, xCount, zCount);
    for (s32 z = firstZ; z <= lastZ && count < WORLD_SECTORS_MAX; z++) {
        for (s32 x = firstX; x <= lastX && count < WORLD_SECTORS_MAX; x++) {
            const s32 slot = x + z * xCount;
            if (slot >= 0 && cell_is_wanted(&cells[slot], &volume) && load_sector(world, &world->sectors[count], &cells[slot], x, z, slot)) {
                count++;
            }
        }
    }
    world->sectorEntryCount = count;
    world->sectorCount = count;
}
/* One geometry vertex of a prop's collision mesh (stride from its section header). */
typedef struct ScenePoint { s16 x, y, z; } ScenePoint;
extern struct CacheResourceBlockView *Cache_AllocateResource(s32, s32, u32, const void *);
extern s32 Statinst_GetPropModelIndex(PlacedProp *object);
extern signed char Statinst_GetPropGeometryIndex(PlacedProp *object);
extern DraftStreamHandle **Statinst_CollectPropResources(PlacedProp *object, s32 model, s32 index, DraftStreamHandle **nextResource);
extern LitModel *Statinst_RequestLight(PlacedProp *owner, void **geometry);
extern s32 Statinst_FadedModel(PlacedProp *owner, bool *faded, f32 *alpha);
extern s32 g_gameFrameCounter;
extern s32 g_menuModelFillEnabled;
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
extern s32 g_gameLoopFrameCount;
extern s32 g_geometryFogEffectEnabled;
extern s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds);
extern DraftStreamHandle *Statinst_AcquireGeometry(PlacedProp *object, s32 index);
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
/* The resource list keeps its last slot for the null that ends it. */
enum { CACHED_RESOURCE_SLOTS = 3000 };

static void forget_world(void);

static void requireResourceSlot(void *const *list, void *const *next) {
    if (next - list >= CACHED_RESOURCE_SLOTS - 1) {
        G_Fatal("cached geometry holds more than %d resources", CACHED_RESOURCE_SLOTS - 1);
    }
}

void Scene_BuildCachedGeometry(Shared_World *world) {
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
    DraftStreamTable *table;
    DraftStreamData *resourceData;
    PlacedProp *prop;
    PlacedProp *objects;
    s32 zCount;
    s32 x;
    s32 slot;
    s32 key;
    s32 p;
    s32 count;
    s32 model;
    s32 resourceBytes;
    s32 propBytes;
    s32 offset;
    s32 *cache;
    s32 firstX;
    s32 size;
    /* The world holds the props of the level that is left. */
    forget_world();
    nextResource = resources;
    nextProp = props;
    firstX = 0;
    z = 0;
    xCount = ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 0))->count;
    zCount = ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 2))->count;
    cells = (DraftStreamCell *)(void *)((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 4))->data;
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
                    resource = Cache_RequestResource(0, (u32)key, (u32)key, (u32)resourceSize, 4, ((uintptr_t)(world)), (void *)Scene_BuildPlacedInstances, s_gridSectionText, 1);
                    if (resource != 0) {
                        resourceData = ((DraftStreamData *)(resource->data));
                        if (resourceData->count != 0) {
                            Cache_LockResource(0, (CacheResourceNode *)resource);
                            requireResourceSlot(resources, nextResource);
                            ((*nextResource++) = (resource));
                            table = GetPackSection(resourceData, 0);
                            propCount = table->count;
                            objects = (PlacedProp *)(void *)table->data;
                            for (p = 0; p < propCount; p++) {
                                prop = &objects[p];
                                if (!((u32)prop->flags & 0x40U)) {
                                    ((prop->resource) = (resource));
                                    prop->bake = R_LevelLightPiece((uint32_t)slot, (uint32_t)p);
                                    Statinst_GiveWalls(prop);
                                    if (((u32)prop->flags & 4U) ||Statinst_GetPropModelIndex(prop) < 0) {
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
    offset = (s32)(((u32)resourceBytes + 7u) & ~7U) + 24;
    propBytes = (s32)((u8 *)nextProp - (u8 *)props);
    size = (s32)(((u32)propBytes + 7u) & ~7U);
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
    memcpy(GetPackSection(((void *)(world->geometryCache)), 0), (const void *)resources, (size_t)resourceBytes);
    memcpy(GetPackSection(((void *)(world->geometryCache)), 1), (const void *)props, (size_t)propBytes);
}
/* Whether a box reaches into the box a camera sees and into its frustum. */
static bool box_in_view(CVector3 *min, const CVector3 *max, GameplayCamera *camera) {
    const bool across = spans_meet(min->x, max->x, camera->clipBounds[0].x, camera->clipBounds[1].x) &&
                        spans_meet(min->z, max->z, camera->clipBounds[0].z, camera->clipBounds[1].z);
    /* min and max are consecutive CVector3 members, which is the Box the frustum test takes. */
    return across && spans_meet(min->y, max->y, camera->clipBounds[0].y, camera->clipBounds[1].y) &&
           Visdata_TestBoxAgainstFrustum(camera->clipPlanes, min);
}
/* Gives the viewport, scissor, fog and clock the camera solved for its view. False for a view that covers no pixel, as
 * every view of the dedicated server does. */
static bool solved_view(R_ModelState *state) {
    const CameraViewState *active = Camera_ActiveViewState();
    if (active == NULL) {
        return false;
    }
    state->view = active->viewport;
    state->scissor = active->scissor;
    if (g_geometryFogEffectEnabled != 0) {
        state->fog = active->fog;
    }
    state->clock = (uint32_t)g_gameLoopFrameCount;
    return true;
}
/* The static world of renderer/r_world.h holds one prop for each part of a prop model, added the first time the part
 * shows. A level prop is named by its model and placement, so a sector that streams in again finds its parts. */
/* All that the look and the light of a prop model come from. The world keeps both, so a view that finds them unchanged asks
 * for neither. */
typedef struct WorldWorn {
    uint32_t moment; /* Geometry_LookStamp, or 0 before a view saw the prop */
    uint32_t light;  /* the revision of its light, or 0 for none */
    uint32_t bake;
    s32 variation;
    f32 alpha;
    bool faded;
} WorldWorn;
typedef struct WorldModel {
    uint32_t key;
    unsigned char transform[64];
    uint32_t first; /* its first part in s_parts */
    uint32_t count;
    WorldWorn worn;
} WorldModel;
typedef struct WorldPart {
    uint32_t id;    /* the number R_WorldAdd gave, or UINT32_MAX before */
    uint32_t view;  /* the last view that saw it */
    bool shown;
    bool refused;   /* the world does not take it, so it is left out */
    bool worn;      /* it shows while the prop wears what its model notes */
} WorldPart;
typedef struct WorldLook {
    uint32_t part;
    R_ModelState look;
} WorldLook;

static WorldModel *s_world_models;
static size_t s_world_model_count, s_world_model_room;
static uint32_t *s_world_slots; /* a model by hash, its index plus one, at most half full */
static size_t s_world_slot_count;
static WorldPart *s_parts;
static size_t s_part_count, s_part_room;
static WorldLook *s_looks; /* what the view being built shows */
static size_t s_look_count, s_look_room;
static uint32_t s_added;
static uint32_t s_view;
static uint32_t s_moment; /* Geometry_LookStamp of the view being built */
static const void *s_world_level;

static void forget_world(void) {
    R_WorldForget();
    s_world_model_count = s_part_count = s_look_count = 0;
    s_added = 0;
    if (s_world_slot_count != 0) {
        memset(s_world_slots, 0, s_world_slot_count * sizeof *s_world_slots);
    }
}

static void *with_room(void *list, size_t *room, size_t wanted, size_t size) {
    if (wanted <= *room) {
        return list;
    }
    size_t grown = *room ? *room : 64u;
    while (grown < wanted) {
        grown *= 2u;
    }
    void *moved = realloc(list, grown * size);
    if (moved == NULL) {
        /* invariant: the host holds a few bytes for each part of a level */
        G_Fatal("the static world: out of memory for %zu entries", grown);
    }
    *room = grown;
    return moved;
}

static size_t model_slot(uint32_t key, const unsigned char *transform) {
    uint64_t words[8], hash = 14695981039346656037u ^ key;
    memcpy(words, transform, sizeof words);
    for (s32 i = 0; i < 8; i++) {
        hash = (hash ^ words[i]) * 0x9E3779B97F4A7C15u;
        hash ^= hash >> 32u;
    }
    size_t at = (size_t)hash & (s_world_slot_count - 1u);
    while (s_world_slots[at] != 0) {
        const WorldModel *held = &s_world_models[s_world_slots[at] - 1u];
        if (held->key == key && memcmp(held->transform, transform, sizeof held->transform) == 0) {
            break;
        }
        at = (at + 1u) & (s_world_slot_count - 1u);
    }
    return at;
}

static WorldModel *world_model(uint32_t key, const unsigned char *transform) {
    if ((s_world_model_count + 1u) * 2u > s_world_slot_count) {
        const size_t grown = s_world_slot_count ? s_world_slot_count * 2u : 1024u;
        free(s_world_slots);
        s_world_slots = calloc(grown, sizeof *s_world_slots);
        if (s_world_slots == NULL) {
            /* invariant: the host holds a few bytes for each part of a level */
            G_Fatal("the static world: out of memory for %zu slots", grown);
        }
        s_world_slot_count = grown;
        for (size_t i = 0; i < s_world_model_count; i++) {
            s_world_slots[model_slot(s_world_models[i].key, s_world_models[i].transform)] = (uint32_t)i + 1u;
        }
    }
    const size_t at = model_slot(key, transform);
    if (s_world_slots[at] != 0) {
        return &s_world_models[s_world_slots[at] - 1u];
    }
    s_world_models = with_room(s_world_models, &s_world_model_room, s_world_model_count + 1u, sizeof *s_world_models);
    WorldModel *model = &s_world_models[s_world_model_count];
    *model = (WorldModel){.key = key, .first = (uint32_t)s_part_count, .count = Geometry_ModelPartCount(key)};
    memcpy(model->transform, transform, sizeof model->transform);
    s_parts = with_room(s_parts, &s_part_room, s_part_count + model->count, sizeof *s_parts);
    for (uint32_t part = 0; part < model->count; part++) {
        s_parts[s_part_count++] = (WorldPart){.id = UINT32_MAX};
    }
    s_world_slots[at] = (uint32_t)++s_world_model_count;
    return model;
}

static bool same_worn(const WorldWorn *a, const WorldWorn *b) {
    const bool lit = a->moment == b->moment && a->light == b->light && a->bake == b->bake;
    const bool filled = a->alpha == b->alpha && a->faded == b->faded;
    return lit && filled && a->variation == b->variation;
}

/* Marks the parts of a prop that shows what it showed before as seen. */
static void wear_again(const WorldModel *model) {
    for (uint32_t part = model->first; part < model->first + model->count; part++) {
        if (s_parts[part].worn) {
            s_parts[part].view = s_view;
        }
    }
}

/* Puts a part into the world the first time it shows. False for one that the world does not take. */
static bool world_takes(WorldPart *held, const PlacedProp *prop, R_ModelHandle handle, uint32_t key, uint32_t part,
                        const R_ModelState *look) {
    float world[16];
    if (held->id != UINT32_MAX || held->refused) {
        return !held->refused;
    }
    Graphu64_UnpackFixedMatrix(world, Com_Opaque(prop->transform));
    const int status = R_WorldAdd(handle, part, world, look, &held->id);
    if (status != MOTECH_OK) {
        /* A level may hold a part that no static world takes, such as one without faces. The rest is drawn. */
        Com_Note("level: part %u of model key %u is left out, the renderer refused it with status %d", (unsigned)part,
                 (unsigned)key, status);
        held->refused = true;
        return false;
    }
    held->shown = true;
    s_added++;
    return true;
}

/* Puts the parts of one prop model into the world and, for a prop in view, notes how this view draws them. */
static void world_prop(PlacedProp *prop, s32 variant, bool faded, f32 alpha, bool seen) {
    const StaticModelAnimationDescriptor *descriptor = (const StaticModelAnimationDescriptor *)(prop->model);
    void **instance = (void **)Statinst_AcquireGeometry(prop, variant);
    if (instance == NULL) {
        return;
    }
    LitModel *light = Statinst_RequestLight(prop, instance);
    const uint32_t key = Geometry_ModelBlockKey(*instance);
    WorldModel *model = world_model(key, (const unsigned char *)prop->transform);
    const WorldWorn worn = {.moment = s_moment, .light = light != NULL ? light->revision : 0u, .bake = prop->bake,
                            .variation = descriptor->variation, .alpha = alpha, .faded = faded};
    /* A flickering variation shows another image with nothing here changed. */
    if (seen && worn.variation != GEOMETRY_VARIATION_FLICKER && same_worn(&worn, &model->worn)) {
        wear_again(model);
        Cache_UnlockResource(0, (void *)instance);
        prop->colorFrame = (u8)g_gameFrameCounter;
        return;
    }
    if (seen) {
        model->worn = worn;
    }
    g_menuModelFillEnabled = faded;
    g_menuModelFillColor[3] = alpha;
    for (uint32_t part = 0; part < model->count; part++) {
        R_ModelHandle handle;
        WorldLook pending = {.part = model->first + part};
        WorldPart *held = &s_parts[pending.part];
        const bool shows = Geometry_ModelLook(key, part, light, descriptor->variation, prop->bake, &handle, &pending.look) &&
                           world_takes(held, prop, handle, key, part, &pending.look);
        if (!seen) {
            continue;
        }
        held->worn = shows;
        if (shows) {
            held->view = s_view;
            s_looks = with_room(s_looks, &s_look_room, s_look_count + 1u, sizeof *s_looks);
            s_looks[s_look_count++] = pending;
        }
    }
    g_menuModelFillEnabled = 0;
    g_menuModelFillColor[3] = g_staticObjectOpaqueAlpha;
    Cache_UnlockResource(0, (void *)instance);
    prop->colorFrame = (u8)g_gameFrameCounter;
}

/* Starts the props of one view. The world of another level is forgotten. */
static void world_open(const Shared_World *world) {
    const bool moved = s_world_level != (const void *)world->sceneIndexData;
    const bool lost = s_added != 0 && !R_WorldBuilt();
    if (moved || lost) {
        forget_world();
        s_world_level = (const void *)world->sceneIndexData;
    }
    s_look_count = 0;
    s_view++;
    s_moment = Geometry_LookStamp();
}

/* Shows what the view saw, hides what it did not and draws the world. */
static void world_close(void) {
    if (s_added == 0) {
        return;
    }
    Geometry_ModelsWatch(forget_world);
    int status = R_WorldBuilt() ? MOTECH_OK : R_WorldBuild();
    for (size_t i = 0; status == MOTECH_OK && i < s_look_count; i++) {
        WorldPart *held = &s_parts[s_looks[i].part];
        status = R_WorldShade(held->id, &s_looks[i].look);
        if (status == MOTECH_OK) {
            status = R_WorldShow(held->id, &s_looks[i].look);
        }
        held->shown = true;
    }
    for (size_t i = 0; status == MOTECH_OK && i < s_part_count; i++) {
        WorldPart *held = &s_parts[i];
        const bool seen = held->view == s_view;
        if (held->id != UINT32_MAX && held->shown != seen) {
            status = seen ? R_WorldReveal(held->id) : R_WorldShow(held->id, NULL);
            held->shown = seen;
        }
    }
    R_ModelState frame = {0};
    if (status == MOTECH_OK && solved_view(&frame)) {
        status = R_WorldDraw(&frame);
    }
    if (status != MOTECH_OK) {
        /* invariant: R_WorldAdd took each part of the world, and the camera has set the view that draws */
        G_Fatal("the static world did not draw, status %d", status);
    }
}

void Scene_DrawCachedOpaqueGeometry(Shared_World *scene, void *camera) {
    GameplayCamera *viewer = camera;
    if (scene->geometryHandle == 0) {
        Cache_DrainAndCompactResources(0);
        Scene_BuildCachedGeometry(scene);
        if (scene->geometryHandle == 0) {
            return;
        }
    }
    void **props = (void **)GetPackSection(((void *)(scene->geometryCache)), 1);
    world_open(scene);
    /* The first view of a level puts every prop in, so one upload serves the match. */
    const bool first = s_added == 0;
    for (s32 i = 0; props[i] != NULL; i++) {
        PlacedProp *prop = props[i];
        /* A wall whose model was still on the way when the level was built is handed over here. */
        Statinst_GiveWalls(prop);
        const bool seen = box_in_view(&prop->min, &prop->max, viewer);
        if (seen || first) {
            const StaticModelAnimationDescriptor *descriptor = (const StaticModelAnimationDescriptor *)(prop->model);
            world_prop(prop, descriptor->key, false, g_staticObjectOpaqueAlpha, seen);
        }
    }
    world_close();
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
    PlacedProp props[];
} ScenePropSection;
extern s32 g_textureVariationBypassEnabled;
extern SharedPlayer *Gsky_FindScreenMessage(GameplayCamera *camera);
extern s32 Visdata_TestVisibilityGridBit(void *grid, s32 x, s32 z, s32 index);
extern void Statinst_RegisterGeometryResources(PlacedProp *prop);
extern s32 Statinst_UpdateDistanceFade(PlacedProp *prop, GameplayCamera *camera);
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
static bool near_axis(f32 low, f32 high, f32 range, f32 at) {
    return low - range < at && at < high + range;
}

static bool near_person(const PlacedProp *prop) {
    const f32 range = g_sceneActorVisibilityDistance;
    for (const SharedPlayer *player = (const SharedPlayer *)g_gameSession.menu[0].m_ActiveList.head; player != NULL;
         player = player->next) {
        const CVector3 at = player->actor.position0;
        const bool across = near_axis(prop->min.x, prop->max.x, range, at.x) && near_axis(prop->min.y, prop->max.y, range, at.y);
        if (Player_IsHumanSeat(player) && across && near_axis(prop->min.z, prop->max.z, range, at.z)) {
            return true;
        }
    }
    return false;
}

/* An event prop runs everywhere when its definition says so, else near a person. */
static bool runs_now(const ActorDefinitionHeader *definition, const PlacedProp *prop) {
    return ((u32)definition->flags & 4U) != 0 || near_person(prop);
}

void Scene_QueueEventProps(Shared_World *world) {
    const s32 room = sizeof world->queued / sizeof world->queued[0];
    /* A match draws its level from the cached geometry, which runs no event prop. */
    if (g_textureVariationBypassEnabled == 0 && g_gameSettings.local != 0) {
        return;
    }
    const s32 ship = SceneFindShip((SceneModelIdTable *)world->modelIds);
    for (s32 i = 0; i < world->sectorCount; i++) {
        ScenePropSection *section =
            GetPackSection(((struct CacheResourceNode *)world->sectors[i].resource)->data, 0);
        for (s32 p = 0; p < section->count; p++) {
            PlacedProp *prop = &section->props[p];
            const ActorDefinitionHeader *definition = (const ActorDefinitionHeader *)prop->model;
            const bool absent = ((u32)definition->gate & (u32)g_gameSettings.sceneMask) == 0 || ((u32)prop->flags & 8U) == 0;
            const bool grounded = prop->id == ship && g_gameSettings.local != 0;
            if (absent || grounded) {
                continue;
            }
            if (world->queuedCount < room && runs_now(definition, prop)) {
                world->queued[world->queuedCount++] = prop;
            }
        }
    }
}
/* Draws the pack arena in play for one view, with the viewport, scissor and fog the camera solved for it. A cartridge
 * level has none. A view that covers no pixel has no solved state and shows no arena, and so is every view of the
 * dedicated server. */
static void Scene_DrawPackArena(const GameplayCamera *camera) {
    const Level *level = Level_InPlay();
    R_ModelState state = {0};
    if (level == NULL || !solved_view(&state)) {
        return;
    }
    const int status = LevelDraw_View(level, camera->viewProjection, camera->farPlane, &state);
    if (status != MOTECH_OK) {
        G_Fatal("%s did not draw, status %d", Level_ArenaOf(level)->name, status);
    }
}
/* Whether a sector of the world reaches into the box a camera sees. */
static bool sector_in_view(const WorldSector *sector, const GameplayCamera *camera) {
    const CBoundsRect_t *bounds = sector->bounds;
    return spans_meet(bounds->m_MinX, bounds->m_MaxX, camera->clipBounds[0].x, camera->clipBounds[1].x) &&
           spans_meet(bounds->m_MinZ, bounds->m_MaxZ, camera->clipBounds[0].z, camera->clipBounds[1].z);
}
/* Draws a prop the camera sees and marks one it does not see. */
static void draw_prop(PlacedProp *prop, GameplayCamera *camera) {
    if (!box_in_view(&prop->min, &prop->max, camera)) {
        prop->flags = (u16)((u32)prop->flags | 0x200U);
        return;
    }
    if (Statinst_UpdateDistanceFade(prop, camera)) {
        bool faded;
        f32 alpha;
        const s32 variant = Statinst_FadedModel(prop, &faded, &alpha);
        if (variant != -1) {
            world_prop(prop, variant, faded, alpha, true);
        }
    }
    prop->flags = (u16)((u32)prop->flags & ~0x200U);
}
/* Draws the placed props of a sector that the match shows and the visibility grid lets through. */
static void draw_sector_props(Shared_World *scene, const WorldSector *sector, ScenePropSection *section, s32 firstPiece, GameplayCamera *camera) {
    const u32 mask = g_gameSettings.sceneMask;
    for (s32 i = 0; i < section->count; i++) {
        PlacedProp *prop = section->props;
        prop += i;
        if (!((u32)((ActorDefinitionHeader *)(prop->model))->gate & mask)) {
            continue;
        }
        prop->resource = sector->resource;
        prop->bake = R_LevelLightPiece((uint32_t)firstPiece, (uint32_t)i);
        Statinst_GiveWalls(prop);
        if (g_gameLoopFrameCount == 0) {
            Statinst_RegisterGeometryResources(prop);
        }
        if (scene->visibilityRegionPresent == 0 ||
            Visdata_TestVisibilityGridBit(scene->visibilityRegionGrid, sector->ids[0], sector->ids[1], i) != 0) {
            draw_prop(prop, camera);
        }
    }
}
/* Whether a simple instance is shown in the match and on the floor of the camera, and the camera sees it. */
static bool static_in_view(StaticObject *instance, GameplayCamera *camera) {
    if (!((u32)((ActorDefinitionHeader *)(instance->type))->gate & (u32)g_gameSettings.sceneMask) ||
        ((u32)instance->flags & 3U) != 2u || !((u32)camera->floorSurface & (u32)instance->scene)) {
        return false;
    }
    return box_in_view(&instance->bounds.min, &instance->bounds.max, camera);
}
/* Draws the simple instances of a sector. */
static void draw_sector_statics(Shared_World *scene, const WorldSector *sector, SceneStaticSection *section, GameplayCamera *camera) {
    StaticObject *statics = section->statics;
    for (s32 i = 0; i < section->count; i++) {
        statics[i].renderResource = sector->resource;
        if (g_gameLoopFrameCount == 0) {
            Simpinst_RegisterModelVariantResources(&statics[i], camera);
        }
        if (!static_in_view(&statics[i], camera)) {
            continue;
        }
        if ((u32)statics[i].flags & 0x20U) {
            Scene_KeepDrawable(scene, &statics[i]);
        } else {
            Simple_DrawCachedModel(&statics[i]);
        }
    }
}
void Scene_DrawVisibleInstances(Shared_World *world, GameplayCamera *camera) {
    world->drawableCount = 0;
    Scene_DrawPackArena(camera);
    if (g_textureVariationBypassEnabled == 0 && g_gameSettings.local != 0) {
        Scene_DrawCachedOpaqueGeometry(world, camera);
        return;
    }
    Geometry_BeginModelBatch();
    world_open(world);
    /* An entry of the scene index is a cell of the streaming grid, row by row. */
    const s32 gridColumns =
        ((DraftStreamTable *)GetPackSection(((void *)(world->gridBoundsAndSections)), 0))->count;
    const s32 sectorCount = world->sectorCount;
    for (s32 index = 0; index < sectorCount; index++) {
        const WorldSector *sector = &world->sectors[index];
        if (!sector_in_view(sector, camera)) {
            continue;
        }
        Cache_MarkResourceInUse(0, ((struct CacheResourceNode *)(sector->resource)));
        void *model = ((struct CacheResourceNode *)(sector->resource))->data;
        draw_sector_props(world, sector, GetPackSection(model, 0), sector->ids[0] + sector->ids[1] * gridColumns, camera);
        draw_sector_statics(world, sector, GetPackSection(model, 1), camera);
    }
    world_close();
    Geometry_FlushModelBatch();
    if (world->visibilityRegionPresent != 0) {
        Cache_UnlockResource(NULL, ((struct CacheResourceNode *)(world->visibilityRegion)));
        Cache_ReleaseResource(NULL, ((struct CacheResourceNode *)(world->visibilityRegion)));
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

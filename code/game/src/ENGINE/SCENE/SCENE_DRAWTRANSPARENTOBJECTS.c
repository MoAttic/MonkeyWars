#include "COMMON/FLOOR_RESOURCE.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "include_asm.h"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "TYPES.H"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "TYPES.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "RENDER/EFFECT_POOL_OPERATIONS.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "ENGINE/SCENE_LOADLEVELRESOURCES.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
#include "WEAPONS/PLAYER_UPDATEFRAGTAGSELECTION.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "VOICE/VOICE.H"

void Scene_UpdateAndDrawWorld(void *world) {
    Shared_World *state;
    Shared_Game *input;
    s32 old_flags;

    state = world;
    input = &g_gameSettings;
    old_flags = g_litGeometryResourceKeyFlags;
    g_litGeometryResourceKeyFlags = input->lightingGamma;
    if (input->flags & 0x4000) {
        g_litGeometryResourceKeyFlags |= 0x100;
    }
    if (input->flags & 0x8000) {
        g_litGeometryResourceKeyFlags |= 0x200;
    }
    if (old_flags != g_litGeometryResourceKeyFlags) {
        g_litGeometryResourceKeysChanged = 1;
        Cache_SetResourceActivityState(8);
    } else {
        g_litGeometryResourceKeysChanged = 0;
    }

    Scene_UpdateSelectionTransition(state);
    Scene_ClearSceneObjectCounts(state);
    state->counter120 = 0;
    state->counter124 = 0;
    Map_ResetFramePool(state->system128);
#if __SIZEOF_POINTER__ > 4
    Cache_MarkResourceInUse(0, GUEST_PTR(state->resource, struct CacheResourceNode *));
#else
#line 51
    Cache_MarkResourceInUse(0, GUEST_PTR(state->resource, void *));
#endif
#line 52
    {
        void *manager;

        manager = &g_actorParticleScene;
        Fx_ResetRibbonVertexPool(manager);
        Playerai_RotatePlayerPoseBuffers(&g_playerViewRenderContext);
        Scene_UpdateActorVisibility(state);
        Scene_RequestVisibleGridSections(state);
#if __SIZEOF_POINTER__ > 4
        Scene_CollectVisibleEffects(GUEST_WORD(s32, state));

        if ((state->frozen == 0) && (g_frontendScreenStatus.status[7] == 0)) {
            Fx_UpdateEffectLists(GUEST_WORD(s32, manager));
#else
#line 60
        Scene_CollectVisibleEffects(GUEST_WORD(int, state));

        if ((state->frozen == 0) && (g_frontendScreenStatus.status[7] == 0)) {
            Fx_UpdateEffectLists(GUEST_WORD(int, manager));
#endif
#line 64
            Scene_UpdateActorsAndRoundState(state);
            SetN64_UpdateEffectPool(&state->system11778);
            state->elapsed += g_frameElapsedTime * g_sceneElapsedTimeScaleDe;
            Scene_UpdateTriggerTimers(state);
        }
    }

    Particle_UpdateSystem(state->system1B08);
    if (state->frozen == 0) {
        Playerai_StopInactivePlayerSounds(&g_playerViewRenderContext);
    }

#if __SIZEOF_POINTER__ > 4
    Camera_DrawActiveViews(&g_frontendScreenStatus, GUEST_WORD(s32, state));
#else
#line 76
    Camera_DrawActiveViews(&g_frontendScreenStatus, GUEST_WORD(int, state));
#endif
#line 77
    if ((state->frozen == 0) && (g_frontendScreenStatus.status[7] == 0)) {
        Scene_UpdateStaticEventInstances(state);
    }
    Scene_UnlockActiveSectionResources(state);
    Scene_DrawTransitionColorOverlay(state);
}



extern void Gobjinst_UpdateActorController(void *base);
extern void Gobjinst_UpdateActorRootDisplacement(char *);
extern s32 SetN64_IsModeThirteen(void);
extern void Player_UpdateWorldPlayers(void *world);
extern s32 Playerai_BeginRoundEnd(void *forcePlayerList);



extern void *SoundVoicePool_GetGlobalState(void);









void Scene_UpdateActorsAndRoundState(void *world) {
    s32 count;
    s32 total;
    u32 skip_mask;
    s32 *objects;
    s32 *objectp;
    void *object;
    f32 saved_delta;
    u32 flags;
    s32 object_type;
    u32 remove_mask;
    u32 remove_value;

    count = 0;
    total = ((SceneActorUpdateLists *)world)->count;
    objects = &((SceneActorUpdateLists *)(world))->objects[0];
    if (total > 0) {
        object_type = 2;
        skip_mask = 0x40000000;
        remove_mask = 0x40002000;
        remove_value = 0x2000;
        objectp = objects;
        do {
            void *next_object;

#if __SIZEOF_POINTER__ > 4
            next_object = GUEST_PTR(*objectp, void *);
#else
#line 129
            next_object = (void *)*objectp;
#endif
#line 130
#if __SIZEOF_POINTER__ > 4
            if (*GUEST_GET(((SceneNearestActorView *)(next_object))->kind, s32 *) != object_type) {
#else
#line 130
            if (*((SceneNearestActorView *)(next_object))->kind != object_type) {
#endif
#line 131
                goto first_pass_done;
            }
            object = next_object;
            objectp++;
            flags = ((Shared_Actor *)object)->weaponFlags;
            saved_delta = g_frameElapsedTime;
            count++;
            if (!(flags & skip_mask)) {
                Gobjinst_UpdateActorController(object);
            }
            if ((((Shared_Actor *)object)->weaponFlags & remove_mask) == remove_value) {
                Gobjinst_UpdateActorRootDisplacement(object);
            }
            g_frameElapsedTime = saved_delta;
        } while (count < total);
    }

first_pass_done:
    if (SetN64_IsModeThirteen()) {
        Player_UpdateWorldPlayers(&g_playerViewRenderContext);
    }
    if (Playerai_BeginRoundEnd(&g_playerViewRenderContext)) {
        SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
        {
        s32 sw_mode_value = ((GlobalMode *)&g_playerViewRenderContext)->mode;
        if ((unsigned int)sw_mode_value > 4) {
            goto sw_mode_default;
        }
        switch (sw_mode_value) {
        case 0: goto sw_mode_0;
        case 1: goto sw_mode_1;
        case 2: goto sw_mode_0;
        case 3: goto sw_mode_1;
        case 4: goto sw_mode_1;
        }
    }
    do {
        sw_mode_0:
        sw_mode_2:
            Frontend_InitMatchResultsMenu();
            break;
        sw_mode_1:
        sw_mode_3:
        sw_mode_4:
            Achieve_OpenResultsFrontend();
            break;

    sw_mode_default:;
    } while (0);
    }

    if (count < total) {
#if __SIZEOF_POINTER__ > 4
        objectp = GUEST_PTR(((count * 4) + GUEST_WORD(s32, objects)), s32 *);
        do {
            object = GUEST_PTR(*objectp, void *);
#else
#line 183
        objectp = (s32 *)((count * 4) + (s32)objects);
        do {
            object = (void *)*objectp;
#endif
#line 186
            objectp++;
            saved_delta = g_frameElapsedTime;
            Gobjinst_UpdateActorController(object);
            count++;
            if (((Shared_Actor *)object)->weaponFlags & 0x2000) {
                Gobjinst_UpdateActorRootDisplacement(object);
            }
            g_frameElapsedTime = saved_delta;
        } while (count < total);
    }
    SoundVoicePool_RetireFinishedSounds(SoundVoicePool_GetGlobalState());
}

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 240
extern Gfx *g_displayListCursor;
#endif
extern char g_scene_SwapDistanceSortEntriesEntry[], g_scene_CompareDistanceDescendingEntry[];
#if __SIZEOF_POINTER__ > 4
typedef struct SortEntry { N64cGuestPtr object; f32 distance; } SortEntry;
#else
#line 247
typedef struct SortEntry { void *object; f32 distance; } SortEntry;
#endif
extern void Gsky_GetObjectPositionAt260(void *, void *);
extern void PpDecom_QuickSortRecords(void *, s32, s32, void *, void *);
extern void Statinst_DrawForGameMode(void *);
extern void Simple_DrawCachedModel(void *);
extern void Gobjinst_DrawVisibleCachedActor(void *, void *);
/* Draws a world's scene objects back to front: emits the world's static display list if there is one, then
 * measures each object's squared distance to the camera (offset by a jittered vector from Gsky_GetObjectPositionAt260De),
 * sorts the list with PpDecom_QuickSortRecords and draws each object by its kind (0 actor, 1 prop, 3 effect). */
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "gbi.h"
/* The static-instance bounds view also used by the adjacent scene pass. */
typedef struct SceneStaticBounds {
    u8 pad0[0xB8];
    Box bounds;
} SceneStaticBounds;
#if __SIZEOF_POINTER__ > 4
extern unsigned long R_CaptureReplaySubmit(const void *key, const void *at); /* render/r_model_capture.h */
#endif
void Scene_DrawTransparentObjects(Shared_World *world, void *camera) {
    LevelActor *object;
    SortEntry entries[2048];
    CVector3 jitter;
    s32 count;
    s32 i;
    f32 ox;
    f32 oy;
    f32 oz;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_PTR(world->counter124, void *) != 0) {
        /* the scene's second kept object list (scene->lists[1]), from its native replay when it has one */
        if (R_CaptureReplaySubmit(&world->counter124, GUEST_GET(g_displayListCursor, Gfx *)) == 0) {
            gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_PTR(world->counter124, void *));
        }
#else
#line 227
    if ((void *)world->counter124 != 0) {
        gSPDisplayList(g_displayListCursor++, (void *)world->counter124);
#endif
#line 229
    }
    count = world->drawableCount;
    if (count == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_1);
#else
#line 234
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNX, FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_1);
#else
#line 235
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RNY, FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_1);
#else
#line 236
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPX, (u16)-FRUSTRATIO_1);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_1);
#else
#line 237
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, G_MWO_CLIP_RPY, (u16)-FRUSTRATIO_1);
#endif
    Gsky_GetObjectPositionAt260(&jitter, camera);
    ox = jitter.x * -2.0f;
    Gsky_GetObjectPositionAt260(&jitter, camera);
    oy = jitter.y * -2.0f;
    Gsky_GetObjectPositionAt260(&jitter, camera);
    oz = jitter.z * -2.0f;
    for (i = 0; i < count; i++) {
        f32 x;
        f32 y;
        f32 z;
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(world->drawables[i], LevelActor *);
#else
#line 248
        object = world->drawables[i];
#endif
#line 249
        switch (object->kind) {
        case 0:
            x = ((SceneStaticBounds *)object)->bounds.min.x + ((SceneStaticBounds *)object)->bounds.max.x + ox;
            y = ((SceneStaticBounds *)object)->bounds.min.y + ((SceneStaticBounds *)object)->bounds.max.y + oy;
            z = ((SceneStaticBounds *)object)->bounds.min.z + ((SceneStaticBounds *)object)->bounds.max.z + oz;
            break;
        case 1:
        case 3:
        default:
            x = object->position0.x + object->position0.x + ox;
            y = object->position0.y + object->position0.y + oy;
            z = object->position0.z + object->position0.z + oz;
            break;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(entries[i].object, object);
#else
        entries[i].object = object;
#endif
        entries[i].distance = x * x + y * y + z * z;
    }
    PpDecom_QuickSortRecords(entries, count, 8, g_scene_CompareDistanceDescendingEntry, g_scene_SwapDistanceSortEntriesEntry);
    Geometry_BeginModelBatch();
    for (i = 0; i < count; i++) {
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(entries[i].object, LevelActor *);
#else
        object = entries[i].object;
#endif
        switch (object->kind) {
        case 0:
            Statinst_DrawForGameMode(object);
            break;
        case 3:
            Simple_DrawCachedModel(object);
            break;
        case 1:
            Gobjinst_DrawVisibleCachedActor(object, camera);
            break;
        }
    }
    Geometry_FlushModelBatch();
}


#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/WORLD.H"
#include "stddef.h"
f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
f32 Graphu64_GetTrianglePlaneHeight(Node75 *node, f32 x, f32 z);

/* The floor polygon under pos: a volume polygon (flag 0x40) that holds pos, else the one nearest in height. */
/* Finds the containing solid volume, or the nearest floor polygon, as a legacy 32-bit handle. */
s32 Scene_FindFloorPolygon(Shared_World *world, CVector3 *pos) {
    Node75 *polys;
    FloorPolygonTable *polygonTable;
    FloorGrid *grid;
    FloorCell *cell;
    FloorCell *cells;
    Node75 *poly;
    Node75 *best;
    f32 bestDist;
    f32 floor;
    f32 ceiling;
    f32 x;
    f32 z;
    f32 dist;
    s32 cellCount;
    s32 index;
    s32 i;
    u32 j;
    if (g_screenImageResourcesEnabled == 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    polygonTable = SetN64_GetPackSection(GUEST_GET(world->modelSections, void *), 2);
#else
#line 315
    polygonTable = SetN64_GetPackSection(world->modelSections, 2);
#endif
#line 316
    polys = polygonTable->polygons;
    index = 0;
    i = 0;
    bestDist = 0.0f;
    best = NULL;
#if __SIZEOF_POINTER__ > 4
    grid = SetN64_GetPackSection(GUEST_GET(world->modelSections, void *), 3);
#else
#line 321
    grid = SetN64_GetPackSection(world->modelSections, 3);
#endif
#line 322
    cellCount = grid->cellCount;
    cells = grid->cells;
    if (cellCount > 0) {
        do {
            cell = &cells[i];
            x = pos->x;
            if (!(cell->bounds.minX <= x && x <= cell->bounds.maxX)) goto skip_cell;
            z = pos->z;
            if (!(cell->bounds.minZ <= z && z <= cell->bounds.maxZ)) goto skip_cell;
            j = 0;
            if (cell->count != 0) {
                /* Preserve the index-first address add emitted by the original compiler. */
                poly = polys - -index;
                do {
                    if (Region_IsPointInTriangleXZ(poly, pos->x, pos->z) != 0) {
                        floor = Region_GetPolygonHeight(poly, pos->x, pos->z);
                        if (poly->flags & 0x40) {
                            ceiling = Graphu64_GetTrianglePlaneHeight(poly, pos->x, pos->z);
                            if (floor <= pos->y && pos->y <= ceiling) {
#if __SIZEOF_POINTER__ > 4
                                return GUEST_WORD(s32, poly);
#else
#line 341
                                return (s32)poly;
#endif
#line 342
                            }
                        } else {
                            dist = pos->y - floor;
                            if (dist < 0.0f) {
                                dist = -dist;
                            }
                            if (best == NULL || dist < bestDist) {
                                best = poly;
                                bestDist = dist;
                            }
                        }
                    }
                    poly++;
                    index++;
                } while (cell->count > ++j);
            }
            goto advance_cell;
        skip_cell:
            index += cell->count;
        advance_cell:
            i++;
        } while (i < cellCount);
    }
#if __SIZEOF_POINTER__ > 4
    return GUEST_WORD(s32, best);
#else
#line 365
    return (s32)best;
#endif
#line 366
}
#include "gfx/n64c_lava_lights.h"
/* The region record a floor polygon names (Scene_GetModelRecordByIndexPointer, the record InstHdr_FindActorModelEntry
 * reads for the polygon an actor stands on): its flags word, whose N64C_LAVA_REGION_FLAG marks lava. */
typedef struct LavaRegionView {
    u8 pad0[0x44];
    s32 flags; /* +0x44 */
} LavaRegionView;
extern void *Scene_GetModelRecordByIndexPointer(Shared_World *world, u16 *modelIndex);

/* Hands every lava floor polygon of a level that is new to the lava glow once (n64c_lava_lights.h), walking the
 * polygons in the order Scene_FindFloorPolygon walks them, then adds the lava lights of the camera at (x, y, z). */
void Scene_NativeLavaLights(f32 x, f32 y, f32 z) {
    FloorPolygonTable *polygonTable;
    FloorGrid *grid;
    Node75 *polys;
    void *sections;
    u32 total;
    u32 key;
    s32 i;
    if (g_screenImageResourcesEnabled == 0) {
        return;
    }
    sections = GUEST_GET(g_world.modelSections, void *);
    if (sections == 0) {
        return;
    }
    polygonTable = SetN64_GetPackSection(sections, 2);
    grid = SetN64_GetPackSection(sections, 3);
    if (polygonTable == 0 || grid == 0) {
        return;
    }
    total = 0;
    for (i = 0; i < grid->cellCount; i++) {
        total += grid->cells[i].count;
    }
    /* The level is its polygon table, its polygon count and its first and last polygon. */
    key = GUEST_WORD(u32, polygonTable) ^ (total * 2654435761u);
    polys = polygonTable->polygons;
    if (total != 0) {
        key ^= (u32)polys[0].reservedHalf * 40503u;
        key ^= (u32)polys[total - 1].reservedHalf * 2246822519u;
    }
    if (n64c_lava_needs_scan(key)) {
        n64c_lava_scan_begin(key);
        for (i = 0; i < (s32)total; i++) {
            Node75 *poly = polys + i;
            const LavaRegionView *region = Scene_GetModelRecordByIndexPointer(&g_world, &poly->reservedHalf);
            const CVector3 *a;
            const CVector3 *b;
            const CVector3 *c;
            if (region == 0 || !((u32)region->flags & N64C_LAVA_REGION_FLAG)) {
                continue;
            }
            a = GUEST_GET(poly->prev, const CVector3 *);
            b = GUEST_GET(poly->cur, const CVector3 *);
            c = GUEST_GET(poly->next, const CVector3 *);
            if (a != 0 && b != 0 && c != 0) {
                const float va[3] = {a->x, a->y, a->z};
                const float vb[3] = {b->x, b->y, b->z};
                const float vc[3] = {c->x, c->y, c->z};
                n64c_lava_add_triangle(va, vb, vc);
            }
        }
        n64c_lava_scan_end();
    }
    n64c_lava_emit(x, y, z, n64c_lava_clock());
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_DRAWTRANSPARENTOBJECTS_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_SCENE_SCENE_DRAWTRANSPARENTOBJECTS_C.H"
#endif
#endif
/* end of guest layout checks */

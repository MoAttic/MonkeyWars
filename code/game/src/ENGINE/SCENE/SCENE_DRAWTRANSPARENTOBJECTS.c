#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAME_SESSION.H"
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
#include "RENDER/GETPACKSECTION.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/FIGHTER_SOUND.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include <stdint.h>
#include <string.h>
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "PORT/GAME_FAIL.H"
#include "SCENE/SCENE_STEP.H"
#include "PORT/PACK_ARMS.H"
#include "ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.H"
extern s32 IsModeThirteen(void);
extern void Gobjinst_PoseForPicture(bool on);
void Scene_StepWorld(void *world) {
    Shared_World *state;
    Shared_Game *input;
    s32 old_flags;
    state = world;
    input = &g_gameSettings;
    old_flags = g_litGeometryResourceKeyFlags;
    g_litGeometryResourceKeyFlags = (s32)input->lightingGamma;
    if ((u32)input->flags & 0x4000u) {
        g_litGeometryResourceKeyFlags = (s32)((u32)g_litGeometryResourceKeyFlags | 0x100u);
    }
    if ((u32)input->flags & 0x8000u) {
        g_litGeometryResourceKeyFlags = (s32)((u32)g_litGeometryResourceKeyFlags | 0x200u);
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
    Scene_StepVolumeUpdate();
    Map_ResetFramePool(&state->matrixPool);
    Cache_MarkResourceInUse(0, state->resources.matrixPoolResourceHandle);
    {
        void *manager;
        manager = &g_actorParticleScene;
        Fx_ResetRibbonVertexPool(manager);
        Playerai_RotatePlayerPoseBuffers((void *)g_gameSession.menu);
        Scene_UpdateActorVisibility(state);
        Scene_RequestVisibleGridSections(state);
        Scene_CollectVisibleEffects(state);
        if ((state->frozen == 0) && (g_gameSession.simFrozen == 0)) {
            Fx_UpdateEffectLists(manager);
            Scene_UpdateActorsAndRoundState(state);
            UpdateEffectPool(&state->system11778);
            state->elapsed += g_frameElapsedTime * g_sceneElapsedTimeScaleDe;
            Scene_UpdateTriggerTimers(state);
        }
    }
    Particle_UpdateSystem(&state->batchSlotPool);
    if ((state->frozen == 0) && (g_gameSession.simFrozen == 0) && IsModeThirteen()) {
        Fighter_FallenStep();
        Fighter_SoundStep();
        PackArms_Step();
    }
    if (state->frozen == 0) {
        Playerai_StopInactivePlayerSounds((void *)g_gameSession.menu);
    }
    Scene_StepActorPoses(state);
    if ((state->frozen == 0) && (g_gameSession.simFrozen == 0)) {
        Scene_StepGlints(state);
        Scene_QueueEventProps(state);
        Scene_UpdateStaticEventInstances(state);
    }
}

static bool s_drawTookSharedRandom;

/** Writes the Shared record. */
static void shared_record(uint8_t bytes[COM_RNG_SNAPSHOT_BYTES]) {
    if (Com_RngSharedWrite(bytes) != MOTECH_OK) {
        G_Fatal("the shared random record cannot be written");
    }
}

void Scene_DrawWorld(void *world) {
    uint8_t before[COM_RNG_SNAPSHOT_BYTES];
    uint8_t after[COM_RNG_SNAPSHOT_BYTES];
    shared_record(before);
    Gobjinst_PoseForPicture(true);
    Camera_DrawActiveViews(g_gameSession.players, world);
    Gobjinst_PoseForPicture(false);
    shared_record(after);
    s_drawTookSharedRandom = memcmp(before, after, sizeof before) != 0;
}

bool Scene_DrawTookSharedRandom(void) {
    return s_drawTookSharedRandom;
}

void Scene_FinishWorld(void *world) {
    Shared_World *state = world;
    Scene_UnlockActiveSectionResources(state);
    Scene_DrawTransitionColorOverlay(state);
}
extern f32 Gobjinst_UpdateActorController(void *base, f32 frameStep);
extern void Gobjinst_UpdateActorRootDisplacement(char *, f32);
extern void Player_UpdateWorldPlayers(void *world);
extern s32 Playerai_BeginRoundEnd(void *forcePlayerList);
/** Opens the results the play mode has. */
static void openRoundResults(void) {
    switch (g_gameSettings.controllerMode) {
    case 0:
    case 2:
        Frontend_InitMatchResultsMenu();
        break;
    case 1:
    case 3:
    case 4:
        Achieve_OpenResultsFrontend();
        break;
    case PLAY_MODE_TRIALS_GRAPH:
        TrialsFlow_EndMatch();
        break;
    default:
        break;
    }
}

/** Keeps the loop of an actor where the actor is. */
static void moveActorSound(const LevelActor *actor) {
    G_SoundMove(actor->behavior.sound, actor->position0);
}

void Scene_UpdateActorsAndRoundState(void *world) {
    s32 count;
    s32 total;
    u32 skip_mask;
    void **objects;
    void **objectp;
    void *object;
    f32 animationStep;
    u32 flags;
    s32 object_type;
    u32 remove_mask;
    u32 remove_value;
    count = 0;
    total = ((Shared_World *)world)->registeredCount;
    objects = &((Shared_World *)(world))->registered[0];
    if (total > 0) {
        object_type = 2;
        skip_mask = 0x40000000;
        remove_mask = 0x40002000;
        remove_value = 0x2000;
        objectp = objects;
        do {
            void *next_object;
            next_object = ((void *)(uintptr_t)(*objectp));
            if (*((s32 *)(((LevelActor *)(next_object))->definition)) != object_type) {
                goto first_pass_done;
            }
            object = next_object;
            objectp++;
            flags = (u32)((LevelActor *)object)->flags;
            animationStep = g_frameElapsedTime;
            count++;
            if (!(flags & skip_mask)) {
                animationStep = Gobjinst_UpdateActorController(object, g_frameElapsedTime);
            }
            if (((u32)((LevelActor *)object)->flags & remove_mask) == remove_value) {
                Gobjinst_UpdateActorRootDisplacement(object, animationStep);
            }
            moveActorSound(object);
        } while (count < total);
    }
first_pass_done:
    if (IsModeThirteen()) {
        Player_UpdateWorldPlayers((void *)g_gameSession.menu);
        TrialsMatch_Frame();
    }
    if (Playerai_BeginRoundEnd((void *)g_gameSession.menu)) {
        G_MusicPlay(MUSIC_TRACK_MENU);
        openRoundResults();
    }
    if (count < total) {
        objectp = objects + count;
        do {
            object = ((void *)(uintptr_t)(*objectp));
            objectp++;
            animationStep = Gobjinst_UpdateActorController(object, g_frameElapsedTime);
            count++;
            if ((u32)((LevelActor *)object)->flags & 0x2000u) {
                Gobjinst_UpdateActorRootDisplacement(object, animationStep);
            }
            moveActorSound(object);
        } while (count < total);
    }
}
extern void Scene_SwapDistanceSortEntries(void *, void *);
extern s32 Scene_CompareDistanceDescending(void *, void *);
typedef struct SortEntry { void * object; f32 distance; } SortEntry;
extern void Gsky_GetObjectPositionAt260(void *, void *);
#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
extern void Statinst_DrawForGameMode(void *);
extern void Simple_DrawCachedModel(void *);
extern void Gobjinst_DrawVisibleCachedActor(void *, void *);
/* Draws a world's scene objects back to front: then
 * measures each object's squared distance to the camera (offset by a jittered vector from Gsky_GetObjectPositionAt260De),
 * sorts the list with PpDecom_QuickSortRecords and draws each object by its kind (0 actor, 1 prop, 3 effect). */
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
void Scene_DrawTransparentObjects(Shared_World *world, void *camera) {
    LevelActor *object;
    struct StaticObject *staticObject;
    SortEntry entries[2048];
    CVector3 jitter;
    s32 count;
    s32 i;
    f32 ox;
    f32 oy;
    f32 oz;
    count = world->drawableCount;
    if (count == 0) {
        return;
    }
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
        object = ((LevelActor *)(world->drawables[i]));
        switch (object->kind) {
        case 0:
            staticObject = world->drawables[i];
            x = staticObject->bounds.min.x + staticObject->bounds.max.x + ox;
            y = staticObject->bounds.min.y + staticObject->bounds.max.y + oy;
            z = staticObject->bounds.min.z + staticObject->bounds.max.z + oz;
            break;
        default:
            x = object->position0.x + object->position0.x + ox;
            y = object->position0.y + object->position0.y + oy;
            z = object->position0.z + object->position0.z + oz;
            break;
        }
        ((entries[i].object) = (object));
        entries[i].distance = x * x + y * y + z * z;
    }
    PpDecom_QuickSortRecords((char *)entries, (u32)count, sizeof entries[0], Scene_CompareDistanceDescending, Scene_SwapDistanceSortEntries);
    Geometry_BeginModelBatch();
    for (i = 0; i < count; i++) {
        object = ((LevelActor *)(entries[i].object));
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
        default:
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
void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *pos) {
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
    s32 polyCount;
    s32 index;
    s32 i;
    u32 j;
    if (g_screenImageResourcesEnabled == 0) {
        return 0;
    }
    polygonTable = GetPackSection(((void *)(world->modelSections)), 2);
    polys = polygonTable->polygons;
    polyCount = polygonTable->count;
    index = 0;
    i = 0;
    bestDist = 0.0f;
    best = NULL;
    grid = GetPackSection(((void *)(world->modelSections)), 3);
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
            if (cell->count != 0 && index < polyCount) {
                /* Preserve the index-first address add emitted by the original compiler. */
                poly = polys - -index;
                do {
                    if (Region_IsPointInTriangleXZ(poly, pos->x, pos->z) != 0) {
                        floor = Region_GetPolygonHeight(poly, pos->x, pos->z);
                        if ((u32)poly->flags & 0x40u) {
                            ceiling = Graphu64_GetTrianglePlaneHeight(poly, pos->x, pos->z);
                            if (floor <= pos->y && pos->y <= ceiling) {
                                return poly;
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
                } while (cell->count > ++j && index < polyCount);
            }
            goto advance_cell;
        skip_cell:
            /* A cell list that runs past the polygon table ends at it. */
            index = index < polyCount && cell->count < (u32)(polyCount - index) ? index + (s32)cell->count : polyCount;
        advance_cell:
            i++;
        } while (i < cellCount);
    }
    return best;
}
#include "renderer/r_lava_lights.h"
/* The region record a floor polygon names (Scene_GetModelRecordByIndexPointer, the record InstHdr_FindActorModelEntry
 * reads for the polygon an actor stands on): its flags word, whose R_LAVA_REGION_FLAG marks lava. */
/* Hands every lava floor polygon of a level that is new to the lava glow once (r_lava_lights.h), walking the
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
    sections = ((void *)(g_world.modelSections));
    if (sections == 0) {
        return;
    }
    polygonTable = GetPackSection(sections, 2);
    grid = GetPackSection(sections, 3);
    if (polygonTable == 0 || grid == 0) {
        return;
    }
    total = 0;
    for (i = 0; i < grid->cellCount; i++) {
        total += grid->cells[i].count;
    }
    if (polygonTable->count < 0) {
        total = 0;
    } else if (total > (u32)polygonTable->count) {
        total = (u32)polygonTable->count;
    }
    /* The level is its polygon table, its polygon count and its first and last polygon. */
    {
        const uint64_t tableAddress = (uintptr_t)polygonTable; /* 64 bits, so the shift is defined on 32-bit too. */
        key = (u32)(tableAddress ^ (tableAddress >> 32u)) ^ (total * 2654435761u);
    }
    polys = polygonTable->polygons;
    if (total != 0) {
        key ^= (u32)polys[0].reservedHalf * 40503u;
        key ^= (u32)polys[total - 1].reservedHalf * 2246822519u;
    }
    if (R_LavaNeedsScan(key)) {
        R_LavaScanBegin(key);
        for (i = 0; i < (s32)total; i++) {
            Node75 *poly = polys + i;
            const Shared_Surface *region = Scene_GetModelRecordByIndexPointer(&g_world, &poly->reservedHalf);
            const CVector3 *a;
            const CVector3 *b;
            const CVector3 *c;
            if (region == 0 || !((u32)region->flags & R_LAVA_REGION_FLAG)) {
                continue;
            }
            a = ((const CVector3 *)(poly->prev));
            b = ((const CVector3 *)(poly->cur));
            c = ((const CVector3 *)(poly->next));
            if (a != 0 && b != 0 && c != 0) {
                const float va[3] = {a->x, a->y, a->z};
                const float vb[3] = {b->x, b->y, b->z};
                const float vc[3] = {c->x, c->y, c->z};
                R_LavaAddTriangle(va, vb, vc);
            }
        }
        R_LavaScanEnd();
    }
    R_LavaEmit(x, y, z, R_LavaClock());
}
#include "COMMON/RUNTIME_GLOBALS.H"
#include "renderer/r_lights.h"
#include "renderer/r_prop_glow.h"
#include "COMMON/RESULTS.H"
#include "COMMON/SCENE_CALLS.H"
/* Flags of a level actor: it takes part in the level, and it is drawn. */
enum { ACTOR_ACTIVE = 0x100, ACTOR_DRAWN = 0x2000 };
/* The flag of a teleporter definition that switches it off. */
enum { TELEPORTER_OFF = 4 };
/* The model of the flag of Capture the Flag. */
enum { FLAG_MODEL = 3031 };
enum {
    PROP_PLATFORMS = sizeof g_sceneSpecialActorTables.platformActors / sizeof g_sceneSpecialActorTables.platformActors[0],
    PROP_TELEPORTERS = sizeof g_world.objects / sizeof g_world.objects[0],
    PROP_ROOM = PROP_PLATFORMS + PROP_TELEPORTERS + EFFECT_SLOTS + R_LAVA_MAX_LIGHTS
};
static R_PropPlace prop_place(R_PropKind kind, const LevelActor *actor) {
    return (R_PropPlace){.kind = kind, .base = {actor->position0.x, actor->position0.y, actor->position0.z},
                         .source = (uintptr_t)actor};
}
/* The flags that stand or lie in the level. A taken flag leaves the list, and none shows while one is carried. No stand
 * belongs to a team (every base takes any carrier), so each shows in the flag's own violet, the colour of its pickup row
 * in r_particle_lights.c. */
static int flag_places(R_PropPlace *places) {
    const SceneEffect *effect = g_world.system11778.head;
    int count = 0;
    if (G_FlagIsCarried()) {
        return 0;
    }
    for (s32 i = 0; effect != 0 && i < EFFECT_SLOTS; i++, effect = effect->next) {
        if (Scene_GetModelIdAtIndex(&g_world, effect->model) != FLAG_MODEL) {
            continue;
        }
        places[count++] = (R_PropPlace){.kind = R_PROP_FLAG,
                                        .base = {effect->position.x, effect->position.y, effect->position.z},
                                        .source = (uintptr_t)effect,
                                        .color = {0.90f, 0.34f, 1.00f}};
    }
    return count;
}
/* The pools of lava nearest the camera, each with its foot on the surface. */
static int lava_places(const f32 eye[3], R_PropPlace *places) {
    int picked[R_LAVA_MAX_LIGHTS];
    int clusterCount = 0;
    const R_LavaCluster *clusters = R_LavaClusters(&clusterCount);
    const int count = R_LavaSelect(eye[0], eye[1], eye[2], picked);
    for (int i = 0; i < count; i++) {
        const R_LavaCluster *cluster = &clusters[picked[i]];
        places[i] = (R_PropPlace){.kind = R_PROP_LAVA,
                                  .base = {cluster->pos[0], cluster->pos[1], cluster->pos[2]},
                                  .source = (uintptr_t)cluster,
                                  .color = R_LAVA_SUNBEAM_COLOR};
    }
    return count;
}
/* Collects the features of the level that shine for the camera at (x, y, z): in Monkey Tag each platform that still waits
 * for the monkey, each teleporter that works, each flag that nobody carries and the nearest lava. Adds the lights of the
 * nearest props and keeps the places for the glow of this view. Original lighting collects nothing. */
void Scene_NativePropLights(f32 x, f32 y, f32 z) {
    R_PropPlace places[PROP_ROOM];
    const f32 eye[3] = {x, y, z};
    int count = 0;
    R_PropGlow_Keep(0, 0, 0);
    if (!R_LightsPropsShine() || g_screenImageResourcesEnabled == 0 || g_world.modelSections == 0) {
        return;
    }
    for (s32 i = 0; G_FragTagRuns() && i < PROP_PLATFORMS; i++) {
        const LevelActor *platform = g_sceneSpecialActorTables.platformActors[i];
        if (platform != 0 && platform->behavior.state == 0 && ((u32)platform->flags & ACTOR_ACTIVE) &&
            ((u32)platform->flags & ACTOR_DRAWN)) {
            places[count++] = prop_place(R_PROP_TAG_PLATFORM, platform);
        }
    }
    for (s32 i = 0; i < g_world.count && i < PROP_TELEPORTERS; i++) {
        const LevelActor *teleporter = g_world.objects[i];
        const SceneSwitchDescriptor *link = teleporter->definition;
        if (!((u32)link->flags & TELEPORTER_OFF)) {
            places[count++] = prop_place(R_PROP_TELEPORTER, teleporter);
        }
    }
    count += flag_places(&places[count]);
    count += lava_places(eye, &places[count]);
    R_PropLightsEmit(eye, places, count);
    R_PropGlow_Keep(eye, places, count);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

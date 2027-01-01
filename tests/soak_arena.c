/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soak_arena.h"

#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/PROBE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "ENGINE/CACHE/CACHE/CACHE_INITIALIZERESOURCECACHE.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "OVLGAME/OVLGAME_INITIALIZEPLAYERPOOL.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "UTIL/HEAP.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "motech/cvar.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

enum { STARTS = 32, HEAP_BYTES = 32 * 1024 * 1024, DEFINITION_BYTES = 1024, STAND = 2 };

/* ---- the calls of the game that the linker sends here */

#define WRAPS(symbol) __asm__("__wrap_" #symbol)
#define QUIET(symbol)                                                                              \
    int quiet_##symbol(void) WRAPS(symbol);                                                        \
    int quiet_##symbol(void) {                                                                     \
        return 0;                                                                                  \
    }
QUIET(Portal_UpdateActorCurrentNode)
QUIET(Scene_UpdateMovementTriggers)
QUIET(G_LevelThingsKill)
QUIET(G_SpawnCrowded)
QUIET(G_EffectMix)
QUIET(G_SoundAt)
QUIET(G_SoundFlat)
QUIET(G_SoundStop)
QUIET(G_MusicRetaliation)
QUIET(G_MusicRetaliationEnd)
QUIET(G_MusicRoundEnd)
QUIET(Player_UpdatePlayerCamera)
QUIET(Player_UpdatePlayerEffectLights)
QUIET(Playerai_UpdateModelBlend)
QUIET(TeamSelect_UpdateDraftPanel)
QUIET(ItemMenu_UpdateToggleMenu)
QUIET(ContPad_BuildControllerState)
QUIET(ContPad_PlaceController)
QUIET(Actor_RequestActorState)
QUIET(Actor_ApplySupportingPlatformMotion)
QUIET(Gobjinst_DispatchActorTypeUpdate)
QUIET(Gobjinst_RotatePoseMatrixBuffers)
QUIET(Gobjinst_UpdateActorGroundRotation)
QUIET(Gobjinst_UpdateActorRootDisplacement)
QUIET(Gobjinst_ChooseAnimationVariant)
QUIET(Gobjinst_RequestAnimationKind)
QUIET(Gobjinst_DrawVisibleCachedActor)
QUIET(Gobjinst_LoadModel)
QUIET(Geometry_BeginModelBatch)
QUIET(Geometry_FlushModelBatch)
QUIET(Scene_SampleWorldLighting)
QUIET(Fighter_DrawFallen)
QUIET(PackArms_DrawWorld)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)

/** The arena is one flat floor that no polygon describes. */
void *no_polygon(Shared_World *world, CVector3 *place) WRAPS(Scene_FindFloorPolygon);
void *no_polygon(Shared_World *world, CVector3 *place) {
    return (void)world, (void)place, nullptr;
}
void *no_model_entry(void *actor) WRAPS(InstHdr_FindActorModelEntry);
void *no_model_entry(void *actor) {
    return (void)actor, nullptr;
}
s32 on_ground(void *actor) WRAPS(InstHdr_GetActorMotionState);
s32 on_ground(void *actor) {
    return (void)actor, 1;
}
f32 actor_height(void *actor) WRAPS(Gobjinst_GetActorHeight);
f32 actor_height(void *actor) {
    return (void)actor, 1.0f;
}
int move(LevelActor *actor, CVector3 to, void *collision, f32 step)
    WRAPS(Unicol_MoveActorWithCollision);
int move(LevelActor *actor, CVector3 to, void *collision, f32 step) {
    (void)collision, (void)step;
    actor->position0 = to;
    return 0;
}

/** The starting places stand in a ring. */
s32 start_places(void *world, s32 kind, s32 key, Shared_Placed *out, s32 most)
    WRAPS(Scene_FindPlacedObjectsByKey);
s32 start_places(void *world, s32 kind, s32 key, Shared_Placed *out, s32 most) {
    (void)world, (void)kind, (void)key;
    const s32 count = most < STARTS ? most : STARTS;
    for (s32 i = 0; i < count; ++i) {
        const f32 turn = 6.2831853f * (f32)i / (f32)STARTS;
        out[i] = (Shared_Placed){.pos = {2000.0f * cosf(turn), 0.0f, 2000.0f * sinf(turn)},
                                 .heading = turn};
    }
    return count;
}

/** A computer player walks and turns on. */
void think(AiController *brain) WRAPS(Nav_UpdateComputerPlayerStatus);
void think(AiController *brain) {
    SharedPlayer *player = (SharedPlayer *)brain->player;
    player->liftInput = 1.0f;
    player->strafe = 0.25f;
    player->actor.yaw += 0.05f;
}

/** The preview of a menu takes the definition that the menu chose. */
void preview_actor(LevelActor *actor, s32 model, s32 kind, s32 surface, void *definition,
                   s32 effect, void *owner, f32 heading, CVector3 place, s32 flags, CVector3 extent,
                   CVector3 offset) WRAPS(Gobjinst_InitializeActor);
void preview_actor(LevelActor *actor, s32 model, s32 kind, s32 surface, void *definition,
                   s32 effect, void *owner, f32 heading, CVector3 place, s32 flags, CVector3 extent,
                   CVector3 offset) {
    (void)model, (void)kind, (void)surface, (void)effect, (void)owner, (void)heading, (void)place,
        (void)flags, (void)extent, (void)offset;
    actor->definition = definition;
}

/* ---- the parts of a pack that the players read */

static _Alignas(16) struct {
    uint32_t words[SOAK_SLOTS + 2];
    _Alignas(16) u8 body[SOAK_SLOTS][DEFINITION_BYTES];
} s_definitions;
static struct {
    s32 unused, count;
    u16 entries[SOAK_SPECIAL_SLOTS + 1];
} s_models = {.count = SOAK_SPECIAL_SLOTS + 1,
              .entries = {SOAK_BODY_MODEL, SOAK_SPECIAL_MODEL, SOAK_SPECIAL_MODEL + 1, SOAK_TAG_MODEL}};
static WeaponRecord s_weapon;
static const ActorStateTable s_weapon_states;

/** Fills in a definition for each character, the models and one weapon. */
static void open_world(void) {
    s_definitions.words[0] = SOAK_SLOTS;
    for (int slot = 0; slot <= SOAK_SLOTS; ++slot) {
        s_definitions.words[1 + slot] =
            (uint32_t)(offsetof(typeof(s_definitions), body) + (size_t)slot * DEFINITION_BYTES);
    }
    for (int slot = 0; slot < SOAK_SLOTS; ++slot) {
        u8 *body = s_definitions.body[slot];
        ((ActorHealthDefinition *)(void *)body)->header.kind = SOAK_FIGHTER_CLASS;
        ((ActorHealthDefinition *)(void *)body)->header.character = (s16)slot;
        ((ActorHealthDefinition *)(void *)body)->health = SOAK_HEALTH / 256;
        ((struct Model *)(void *)body)->flags = 2;
        ((struct Model *)(void *)body)->height = 91.0f;
        ((Resource_u1 *)(void *)body)->value20 = 1.0f;
    }
    g_world.actorDefinitions = &s_definitions;
    g_world.modelIds = &s_models;
    static char *names[] = {"WEAPON", "WEAPON", "WEAPON", "WEAPON", "WEAPON", "WEAPON"};
    s_weapon.name = (void *)names;
    s_weapon.states = &s_weapon_states;
    for (int i = 0; i < SOAK_WEAPONS; ++i) {
        g_weaponInfoByType[i] = &s_weapon;
    }
    struct Shared_MenuContext *track = g_cinemaSequenceState;
    track->resourceDC = -1;
}

MoTechEngine *Soak_ArenaOpen(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the options of the game");
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "g_rngSeed", "1") == MOTECH_OK,
               "every run plays alike");
    Sys_EngineBind(engine);
    static _Alignas(16) char arena[HEAP_BYTES];
    Heap_InitializeArena(&g_runtimeHeap, arena, HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);
    Pools_ResetPlayers(g_gameSession.players);
    open_world();
    return engine;
}

void Soak_ArenaClose(MoTechEngine *engine) {
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
}

void Soak_ArenaStand(CPlayerPool *pool) {
    for (SharedPlayer *player = pool->m_ActiveList.head; player != nullptr; player = player->next) {
        player->actor.kind = 1;
        player->actor.rotation.w = 1.0f;
        player->actionState = player->previousActionState = STAND;
        player->animationId = 1;
        Player_PlacePlayerAtSpawnPoint(player, 0, 0, 1);
    }
    Player_RefreshActivePlayerSceneState(pool);
}

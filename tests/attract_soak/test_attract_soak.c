/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Attract matches of every mode with one to sixteen views, without a window or a pack. The
 * computer plays each seat, as in the demo behind the title. The player pool, the start of the round, the step of the
 * players, the rules of the modes, the monkeys of Frag Tag, the platform that frees one and the
 * choice of each model are the game's own. The arena, the clips, the routes of the bots and the
 * renderer are stand ins.
 *
 * The seats of a match take the characters in turn, and each match of a mode starts further on, so each mode
 * shows every character. The test stands beside the sanitizers: a definition whose character has no
 * entry in the model table ends it.
 */
#include "AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.H"
#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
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
#include "LEVEL/ACTION_UPDATEBREAKABLEPROXIMITY.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "OVLGAME/OVLGAME_INITIALIZEPLAYERPOOL.H"
#include "OVLGAME/PLAYER/PLAYER_STARTPLAYERANIMATION.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/MATCH_ROLES.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "UTIL/HEAP.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "modes/modes.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

extern float g_frameElapsedTime;
extern void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);
extern MenuEntryDrawCallback Menu_DrawMenuModel;

/* The numbers stand here and not in the headers of the game, so the test also builds against a game
 * whose table is short. */
enum { SLOTS = 20, SPECIAL_SLOTS = 3, TAG_SLOT = SLOTS - 1, FIGHTER_CLASS = 11 };
enum { BODY_MODEL = 1120, SPECIAL_MODEL = 1121, TAG_MODEL = 1123 };
static const int k_views[] = {1, 2, 3, 4, 8, 16}; /* the views of each match of a mode */
enum { SEATS = COM_SEAT_MAX, STARTS = 32, MATCHES = sizeof k_views / sizeof k_views[0] };
enum {
    TAG_PLATFORM = 1614,
    FREED_WANTED = 3,
    FREED_EVERY = 45,
    FRAMES = 300,
    HEAP_BYTES = 32 * 1024 * 1024
};
enum { WEAPONS = 22, DEFINITION_BYTES = 1024, MATCH_MODE = 13, STAND = 2 };

/* The linker sends these calls of the game here (see CMakeLists.txt). */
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

static _Alignas(16) struct {
    uint32_t words[SLOTS + 2];
    _Alignas(16) u8 body[SLOTS][DEFINITION_BYTES];
} s_definitions;
static struct {
    s32 unused, count;
    u16 entries[SPECIAL_SLOTS + 1];
} s_models = {.count = SPECIAL_SLOTS + 1,
              .entries = {BODY_MODEL, SPECIAL_MODEL, SPECIAL_MODEL + 1, TAG_MODEL}};
static WeaponRecord s_weapon;
static uintptr_t s_weapon_states[8];
static bool s_shown[SLOTS]; /* the characters that a draw of the mode has shown */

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

/** Gives the model that a character must wear. */
static int model_of(int slot) {
    return slot < SLOTS - SPECIAL_SLOTS ? BODY_MODEL
                                        : SPECIAL_MODEL + slot - (SLOTS - SPECIAL_SLOTS);
}

static int slot_of(const LevelActor *actor) {
    return ((const ActorDefinitionHeader *)actor->definition)->character;
}

/** Fills the parts of a pack that the players read: a definition for each character, the models and
 * one weapon. */
static void open_world(void) {
    s_definitions.words[0] = SLOTS;
    for (int slot = 0; slot <= SLOTS; ++slot) {
        s_definitions.words[1 + slot] =
            (uint32_t)(offsetof(typeof(s_definitions), body) + (size_t)slot * DEFINITION_BYTES);
    }
    for (int slot = 0; slot < SLOTS; ++slot) {
        u8 *body = s_definitions.body[slot];
        ((ActorHealthDefinition *)(void *)body)->header.kind = FIGHTER_CLASS;
        ((ActorHealthDefinition *)(void *)body)->header.character = (s16)slot;
        ((ActorHealthDefinition *)(void *)body)->health = 100;
        ((struct Model *)(void *)body)->flags = 2;
        ((struct Model *)(void *)body)->height = 91.0f;
        ((Resource_u1 *)(void *)body)->value20 = 1.0f;
    }
    g_world.actorDefinitions = &s_definitions;
    g_world.modelIds = &s_models;
    static char *names[] = {"WEAPON", "WEAPON", "WEAPON", "WEAPON", "WEAPON", "WEAPON"};
    s_weapon.name = (void *)names;
    s_weapon.states = s_weapon_states;
    for (int i = 0; i < WEAPONS; ++i) {
        g_weaponInfoByType[i] = &s_weapon;
    }
    struct Shared_MenuContext *track = g_cinemaSequenceState;
    track->resourceDC = -1;
}

/** Brings up what the program has before its first match. */
static MoTechEngine *boot(void) {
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

/** Starts an attract match: some seats of people, each with a view, which the computer plays too, and
 * bots on all others. */
static void start_match(int kind, int first_slot, int people) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed((uint64_t)(kind * SLOTS + first_slot) + 1u);
    g_gameSession.mode = MATCH_MODE;
    g_gameSettings.local = 1;
    g_gameSettings.counters.transitionActive = 1;
    g_gameSettings.counters.m_FragTagSelectionType = 3;
    g_gameSettings.counters.mask = 2560;
    g_gameSettings.counters.teams =
        kind == MODES_KIND_TEAM_BLOOD_LUST || kind == MODES_KIND_CAPTURE_THE_FLAG;
    g_currentResultMode.kind = kind;
    for (int seat = 0; seat < SEATS; ++seat) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        record->enabled = 1;
        record->locked = seat >= people;
        record->slot = (u8)seat;
        record->character = (s8)((first_slot + seat) % SLOTS);
        record->variant = (u8)(seat % 3);
        record->rank = (u8)(seat % 2);
        record->yawSensitivity = record->sensitivity = 128;
    }
    Pools_ResetActorPools(g_gameSession.players, people);
    CPlayerPool *pool = g_gameSession.menu;
    G_GameModeStart(kind);
    Player_InitializePlayerPool(pool, SEATS, 0);
    for (SharedPlayer *player = pool->m_ActiveList.head; player != nullptr; player = player->next) {
        player->actor.kind = 1;
        player->actor.rotation.w = 1.0f;
        player->actionState = player->previousActionState = STAND;
        player->animationId = 1;
        Player_PlacePlayerAtSpawnPoint(player, 0, 0, 1);
    }
    Player_RefreshActivePlayerSceneState(pool);
    Test_Check(pool->m_ActiveList.count == SEATS, "every seat is in play");
    Test_Check(g_gameSession.players->active.count == people, "each seat of a person has a view");
}

/** Draws the players in every view, and checks what each wears. */
static void draw(void) {
    CPlayerPool *pool = g_gameSession.menu;
    for (GameplayCamera *view = g_gameSession.players->active.head; view != nullptr;
         view = view->next) {
        Playerai_DrawPlayersForView(pool, view);
    }
    for (const SharedPlayer *player = pool->m_ActiveList.head; player != nullptr;
         player = player->next) {
        const int slot = slot_of(&player->actor);
        Test_Check(player->actor.type == (G_IsMonkey(player->record) ? TAG_MODEL : model_of(slot)),
                   "a player wears the model of its character");
        s_shown[slot] = true;
    }
}

/**
 * Lets the monkey step on the platform that frees it, after the players took their step.
 * @return The player it freed, or nullptr.
 */
static SharedPlayer *touch_platform(void) {
    static ActorDefinitionHeader base;
    LevelActor platform = {.type = TAG_PLATFORM, .definition = &base};
    Dest touched = {.requestedState = 1};
    SharedPlayer *monkey = g_gameSession.menu->m_ActiveList.head;
    while (monkey != nullptr && !G_IsMonkey(monkey->record)) {
        monkey = monkey->next;
    }
    Action_UpdateBreakableProximity(&platform, &touched);
    Test_Check((monkey != nullptr) == (touched.triggered == 1),
               "the platform frees the monkey and nobody else");
    Test_Check(monkey == nullptr || !G_IsMonkey(monkey->record),
               "who leaves the platform is no monkey");
    return monkey;
}

/** Plays one match. A Frag Tag match runs until enough monkeys were freed. */
static void play(int kind) {
    int freed = 0, held = 0;
    for (int frame = 0; frame < FRAMES || (kind == MODES_KIND_FRAG_TAG && freed < FREED_WANTED);
         ++frame) {
        Test_Check(frame < 10 * FRAMES, "the monkeys reach their platform");
        g_frameElapsedTime = GAME_AUTHORED_STEP;
        Game_AuthoredFrameNote(true);
        Com_RngSharedAdvance();
        Player_UpdateWorldPlayers(g_gameSession.menu);
        held = g_gameSettings.counters.m_FragTagMode == 7 ? held + 1 : 0;
        if (kind == MODES_KIND_FRAG_TAG && held == FREED_EVERY) {
            const SharedPlayer *monkey = touch_platform();
            Test_Check(monkey != nullptr && slot_of(&monkey->actor) == TAG_SLOT,
                       "a freed monkey keeps its definition until the round goes on");
            ++freed;
        }
        draw();
    }
}

/** Changes the character of a living player, as the menu of a paused match does. */
static void change_characters(void) {
    SharedPlayer *player = g_gameSession.menu->m_ActiveList.head;
    for (int slot = 0; slot < SLOTS; ++slot) {
        G_MonkeyFree(player->record);
        Player_StartPlayerAnimation(player, slot);
        Test_Check(player->actor.type == model_of(slot), "a new character brings its model");
    }
}

/** Draws every character in the preview of a menu. */
static void draw_menu(void) {
    static struct {
        s32 kind, model, variant;
        CVector3 offset, scale;
        f32 turn;
    } wanted = {.model = FIGHTER_CLASS, .scale = {1.0f, 1.0f, 1.0f}};
    static GameplayCamera screen = {.viewWidth = 320.0f, .viewHeight = 240.0f};
    for (int slot = 0; slot < SLOTS; ++slot) {
        static MenuCharacterPreviewState preview;
        memset(&preview, 0, sizeof preview);
        preview.active = 1;
        wanted.variant = slot;
        MenuBuildEntry entry = {.resource = (intptr_t)&wanted, .extra = &preview};
        MenuBuildState menu = {.context = &screen, .openA = 1.0f, .openB = 1.0f};
        CItemInfo cursor = {0}, bounds = {0};
        Menu_DrawMenuModel(&entry, &cursor, &bounds, &menu);
        Test_Check(preview.actor.type == model_of(slot), "the menu shows the model of a character");
    }
}

int main(void) {
    static bool shown[MODES_KIND_FIRST][SLOTS];
    MoTechEngine *engine = boot();
    for (int match = 0; match < MATCHES; ++match) {
        for (int kind = 0; kind < MODES_KIND_FIRST; ++kind) {
            const MoTechGameModeDef *mode = Modes_Cartridge(kind);
            const int first = match * SLOTS / MATCHES;
            (void)fprintf(stderr, "attract_soak: %s, %d seats, %d views, from character %d\n", mode->id, (int)SEATS,
                          k_views[match], first);
            memset(s_shown, 0, sizeof s_shown);
            start_match(kind, first, k_views[match]);
            play(kind);
            for (int slot = 0; slot < SLOTS; ++slot) {
                shown[kind][slot] |= s_shown[slot];
            }
        }
    }
    for (int kind = 0; kind < MODES_KIND_FIRST; ++kind) {
        for (int slot = 0; slot < SLOTS; ++slot) {
            Test_Check(shown[kind][slot], "every mode shows every character");
        }
    }
    change_characters();
    draw_menu();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    (void)printf("attract_soak: %d modes, %d characters each\n", (int)MODES_KIND_FIRST, SLOTS);
    return 0;
}

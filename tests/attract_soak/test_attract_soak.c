/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Attract matches of every mode with one to sixteen views, without a window or a pack. The
 * computer plays each seat, as in the demo behind the title. The player pool, the start of the round, the step of the
 * players, the rules of the modes, the monkeys of Frag Tag, the platform that frees one and the
 * choice of each model are the game's own. What surrounds the players is the arena of soak_arena.h.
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
#include "qcommon/com_rng.h"
#include "soak_arena.h"
#include "test_check.h"

#include <string.h>

extern float g_frameElapsedTime;
extern void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);
extern MenuEntryDrawCallback Menu_DrawMenuModel;

enum { SLOTS = SOAK_SLOTS, TAG_SLOT = SLOTS - 1 };
static const int k_views[] = {1, 2, 3, 4, 8, 16}; /* the views of each match of a mode */
enum { SEATS = COM_SEAT_MAX, MATCHES = sizeof k_views / sizeof k_views[0] };
enum {
    TAG_PLATFORM = 1614,
    FREED_WANTED = 3,
    FREED_EVERY = 45,
    FRAMES = 300
};

static bool s_shown[SLOTS]; /* the characters that a draw of the mode has shown */

/** Gives the model that a character must wear. */
static int model_of(int slot) {
    return slot < SLOTS - SOAK_SPECIAL_SLOTS ? SOAK_BODY_MODEL
                                             : SOAK_SPECIAL_MODEL + slot - (SLOTS - SOAK_SPECIAL_SLOTS);
}

static int slot_of(const LevelActor *actor) {
    return ((const ActorDefinitionHeader *)actor->definition)->character;
}

/** Starts an attract match: some seats of people, each with a view, which the computer plays too, and
 * bots on all others. */
static void start_match(int kind, int first_slot, int people) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed((uint64_t)(kind * SLOTS + first_slot) + 1u);
    g_gameSession.mode = SOAK_MATCH_MODE;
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
    Soak_ArenaStand(pool);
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
        Test_Check(player->actor.type == (G_IsMonkey(player->record) ? SOAK_TAG_MODEL : model_of(slot)),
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
    } wanted = {.model = SOAK_FIGHTER_CLASS, .scale = {1.0f, 1.0f, 1.0f}};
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
    MoTechEngine *engine = Soak_ArenaOpen();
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
    Soak_ArenaClose(engine);
    (void)printf("attract_soak: %d modes, %d characters each\n", (int)MODES_KIND_FIRST, SLOTS);
    return 0;
}

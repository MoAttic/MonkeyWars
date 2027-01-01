#include <string.h>
#include <stddef.h>
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "OVLGAME/OVLGAME_INITIALIZEPLAYERPOOL.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/S1.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AI/NAV/SCALED_INITPLAYERSTATE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "FX/CONTPAD_INITCONTROLLERINPUT.H"
#include "input/in_players.h"
#include "RESMGR/X_PLUS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "CINEMA/CINEMA.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/SHARED_MENUREPLY.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

enum { PLAYER_POOL_LIMIT = sizeof(g_gameSettings.playerSettings) / sizeof(g_gameSettings.playerSettings[0]) };

/* The two ammo packs a player leaves behind take turns in two rows of the bundle table. */
enum { AMMO_ROWS_EACH = 2 };

/**
 * Gives the first ammo pack row of a player. The cartridge has pack items for eight players, so each player past them
 * shares the rows of one of the first eight.
 * @param slot The place of the player in the pool.
 * @return The row in g_pickupAmmoDefinitions.
 */
static s32 first_ammo_row(s32 slot) {
    return slot * AMMO_ROWS_EACH % PICKUP_BUNDLE_COUNT;
}

extern void Cache_DrainAndCompactResources(s32);


extern void Player_AllocPlayerList(CPlayerPool *, s32);
#include "COMMON/PLAYER_ACTION_STATE.H"
extern void Player_ResetPlayerForRound(void *actor, s32 character);



/* Resets a 0x44-byte record: clears it through XPlus_FillMemory, initialises the two lists at offsets
   0xC and 0x20 through List_InitializeIntrusive with 0x16DC and 0x16E0, and clears the words at 0 to 8 and
   0x34 to 0x40. */

/* Refreshes every instance owned by the holder and clears their pending flag. */



void Player_UpdatePlayerCamera(SharedPlayer *, SharedPlayer *);

                 /* extern */

                            /* extern */

                            /* extern */
                           /* extern */
                           /* extern */
                    /* extern */
s32 IsModeThirteen(void);

                            /* extern */
void Player_InitActorHudState(SharedPlayer *);

/* Sets the byte at offset 0x78 of the object at 0x5D8 of an actor, calls Player_ResetPlayerForRound with the
   actor, its second argument and one, then Actor_RequestActorState_Damageai on offsets 0x2E8 and 0x458 with two and
   Player_PlacePlayerAtSpawnPoint with g_playerSpawnSelector, zero and one. */







extern void ItemMenu_ResetEntries(CItemMenu *);

/* Gives a player the controller of its seat. A computer player and one past the seats take the profile of the computer
 * and the index their options name. */
static void give_controller(SharedPlayer *player, s32 slot, const CPlayerOptions *options) {
    player->computerControlled = options->locked;
    player->controlKind = 0;
    if (player->computerControlled != 0 || slot < 0 || slot >= IN_PLAYERS) {
        ContPad_InitControllerInput(player->tuning, &g_botControllerProfile);
        player->playerIndex = (s32)options->controller;
    } else {
        ContPad_InitControllerInput(player->tuning, &g_controllerProfiles[slot]);
        player->playerIndex = slot;
    }
}

/* Forgets what a player did in the match before. */
static void clear_match_state(SharedPlayer *player, s32 slot) {
    player->roundResetWordB = 0;
    player->projectileBase = first_ammo_row(slot);
    player->projectileIndex = 0;
    player->fxFlags = 0;
    player->scoreFrame = 0;
    player->impactTwistPending = 0;
    for (s32 i = 0; i < 8; i++) {
        player->killHistory[i] = 0;
        player->killHistoryTimers[i] = 0;
    }
    player->killHistoryIndex = -1;
    player->lastCountRuleVictim = 0;
    player->lastSquadVictim = 0;
    player->killHistoryTail = 0;
}

/* Sets up a player of the pool from its options. */
static void initialize_player(SharedPlayer *player, s32 slot, CPlayerOptions *options) {
    give_controller(player, slot, options);
    player->record = (Shared_PlayerSettingsRecord *)options;
    player->firstHandle = 0;
    player->startupSoundNode = 0;
    player->currentItem = 0;
    player->pendingItem = 0;
    player->actor.behavior.animation = player;
    player->actor.renderPass = options->characterSkin;
    Scaled_InitPlayerState((int *)player->aiController, player);
    clear_match_state(player, slot);
    player->character = g_playerActionStateHandlers;
    Playerai_InitializeMovementAndAim(player);
    player->score = 0;
    player->forceMarkerCounter = 0;
    ItemMenu_ResetEntries(&player->toggleMenu);
}

/* Starts the round for a player and moves it to the players in play. */
static void enter_match(CPlayerPool *pool, SharedPlayer *player, const CPlayerOptions *options) {
    Player_ResetPlayerForRound(player, options->character);
    List_RemoveIntrusive(&pool->m_FreeList, player);
    List_PrependIntrusive(&pool->m_ActiveList, player);
}

/* Fills the pool from the settings of the match and puts every player whose seat is taken in play. With force_active a free
 * seat, or one a bot holds, puts a person in play too, who has a camera: the arena behind the menus is seen before anybody
 * has a seat. */
void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active) {
    SharedPlayer *players;
    CPlayerOptions *options;

    List_InitializeIntrusive(&pool->m_FreeList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    List_InitializeIntrusive(&pool->m_ActiveList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    Control_SetControllerMode(0);
    Cache_DrainAndCompactResources(0);

    if (pool->m_pmePlayers != 0) {
        Cache_ReleaseResource(0, ((void *)(pool->m_pmePlayers)));
        pool->m_pmePlayers = NULL;
        pool->m_Players = NULL;
        pool->count = 0;
    }

    if (count == 0) {
        return;
    }
    /* Each player owns one settings record, so the pool cannot be larger than their number. */
    if (count < 0 || count > PLAYER_POOL_LIMIT) {
        G_Fatal("a player pool of %d players is outside 0 to %d", (int)count, PLAYER_POOL_LIMIT);
    }

    Player_AllocPlayerList(pool, count);
    players = (SharedPlayer *)pool->m_Players;
    for (s32 i = 0; i < pool->count; i++) {
        List_AppendIntrusive(&pool->m_FreeList, &players[i]);
    }

    for (s32 i = 0; i < pool->count; i++) {
        options = (CPlayerOptions *)&g_gameSettings.playerSettings[i];
        if (options->talsetPosse != 0) {
            options->active = 0;
        }
    }

    if (g_gameSettings.local != 0) {
        for (s32 i = 0; i < pool->count; i++) {
            options = (CPlayerOptions *)&g_gameSettings.playerSettings[i];
            initialize_player(&players[i], i, options);
            if (force_active != 0) {
                players[i].computerControlled = 0;
            }
            if (options->active != 0 || force_active != 0) {
                enter_match(pool, &players[i], options);
            }
        }
    } else {
        options = (CPlayerOptions *)&g_gameSettings.defaults;
        initialize_player(players, (s32)options->controller, options);
        enter_match(pool, players, options);
    }

    g_matchRoundCounters.m_FragTagMode = 1;
    g_matchRoundCounters.m_FragTagSeconds = 0.0f;
    g_matchRoundCounters.m_CTFMode = 3;
}

void Player_ResetMenuPool(struct MenuPlayerPoolRecord *record) {
    memset(record, 0, 68);
    List_InitializeIntrusive(&record->m_FreeList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    List_InitializeIntrusive(&record->m_ActiveList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    record->m_pmePlayers = 0;
    record->m_Players = 0;
    record->word8 = 0;
    record->m_bEnteredAdonSaveLocation = 0;
    record->m_bAdonSaveLocationMenuEnabled = 0;
    record->m_TeamTriangleTimer = 0;
    record->m_TriangleSpin = 0;
}

                         /* extern */

void Player_RefreshActivePlayerSceneState(CPlayerPool *pool) {
    void *message;
    void *floorPolygonResult;
    struct IntPair *model;
    SharedPlayer *actor;
    if ((IsModeThirteen() != 0) && (Control_IsSnapshotActive() != 0)) {
        Control_RestoreActorSnapshot();
        Control_DeactivateActorSnapshot();
    }
    actor = ((SharedPlayer *)(pool->m_ActiveList.head));
#line 265
    if (actor != 0) {
        do {
            Player_InitActorHudState(actor);
            floorPolygonResult = Scene_FindFloorPolygon(&g_world, &actor->actor.position0);
            actor->weapon.model = floorPolygonResult;
            actor->actor.model = floorPolygonResult;
            Player_UpdatePlayerCamera(actor, actor);
            message = ((void *)(actor->view));
#line 273
            if (message != 0) {
                Cinema_UpdateSequenceTrack(message);
            }
            model = ((struct IntPair *)(actor->actor.definition));
#line 277
            model->second = (s32)((u32)model->second & ~4U);
            actor = ((SharedPlayer *)actor)->next;
#line 281
        } while (actor != 0);
    }
}
void Player_ActivatePlayerAtSpawn(SharedPlayer *actor, s32 character) {
    ((Shared_PlayerSettingsRecord *)(actor->record))->enabled = 1;
#line 335
    Player_ResetPlayerForRound(actor, character);
    Actor_RequestActorState(&actor->weapon, &actor->weapon.behavior, 2);
    Player_PlacePlayerAtSpawnPoint(actor, g_gameSession.selector, 0, 1);
}

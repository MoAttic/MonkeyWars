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







void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active) {
    extern void ItemMenu_ResetEntries(CItemMenu *);
    s32 i;
    s32 j;
    s32 attribute_offset;
    s32 object_offset;
    s32 roster_index;
    u8 object_id;
    void *owner;
    char *object;
    char *entry;
    char *global;

    List_InitializeIntrusive(&pool->m_FreeList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    List_InitializeIntrusive(&pool->m_ActiveList, offsetof(SharedPlayer, previousPlayer), offsetof(SharedPlayer, next));
    Control_SetControllerMode(0);
    Cache_DrainAndCompactResources(0);
    global = (char *)&g_gameSettings;

    if (((uintptr_t)(pool->m_pmePlayers))!= 0) {
#line 96
        Cache_ReleaseResource(0, ((void *)(pool->m_pmePlayers)));
#line 97
        ((pool->m_pmePlayers) = (void *)(0));
#line 98
        ((pool->m_Players) = (void *)(0));
#line 99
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
    for (i = 0; i < pool->count; i++) {
        List_AppendIntrusive(&pool->m_FreeList, ((char *)(pool->m_Players))+ i * sizeof(SharedPlayer));
#line 109
    }

    for (i = 0; i < pool->count; i++) {
        entry = (char *)&((Shared_Game *)global)->playerSettings[i];
        if (((CPlayerOptions *)(entry))->talsetPosse != 0) {
            ((CPlayerOptions *)(entry))->active = 0;
        }
    }

    entry = (char *)&((Shared_Game *)global)->defaults;
    if (((Shared_Game *)(global))->local != 0) {
        if (pool->count <= 0) {
            goto initialized;
        }
        i = 0;
        attribute_offset = i;
        object_offset = i;
initialize_object:
            entry = (char *)&g_gameSettings.playerSettings[i];
            object = ((char *)(pool->m_Players))+ object_offset;
#line 131
            ((SharedPlayer *)(object))->computerControlled = ((CPlayerOptions *)(entry))->isBot;
            ((SharedPlayer *)(object))->controlKind = 0;
            if (((SharedPlayer *)(object))->computerControlled != 0 || i >= IN_PLAYERS) {
                ContPad_InitControllerInput(((SharedPlayer *)object)->tuning, &g_botControllerProfile);
                ((SharedPlayer *)(object))->playerIndex = (s32)((CPlayerOptions *)(entry))->controller;
            } else {
                ContPad_InitControllerInput(((SharedPlayer *)object)->tuning, &g_controllerProfiles[i]);
                ((SharedPlayer *)(object))->playerIndex = i;
            }
            owner = ((void *)(((SharedPlayer *)(object))->aiController));
#line 141
            ((((SharedPlayer *)(object))->record) = ((Shared_PlayerSettingsRecord *)entry));
#line 142
            object_id = ((CPlayerOptions *)(entry))->characterSkin;
            ((SharedPlayer *)(object))->firstHandle = 0;
            ((SharedPlayer *)(object))->startupSoundNode = 0;
            ((SharedPlayer *)(object))->currentItem = 0;
            ((SharedPlayer *)(object))->pendingItem = 0;
            ((((SharedPlayer *)(object))->actor.behavior.animation) = (object));
#line 150
            ((SharedPlayer *)(object))->actor.renderPass = (s8)object_id;
            Scaled_InitPlayerState(owner, object);
#line 152
            ((SharedPlayer *)(object))->roundResetWordB = 0;
            ((SharedPlayer *)(object))->projectileBase = first_ammo_row(i);
            ((SharedPlayer *)(object))->projectileIndex = 0;
            ((SharedPlayer *)(object))->fxFlags = 0;
            ((SharedPlayer *)(object))->scoreFrame = 0;
            ((SharedPlayer *)(object))->impactTwistPending = 0;
            for (j = 0; j < 8; j++) {
                ((SharedPlayer *)object)->killHistory[j] = 0;
                ((SharedPlayer *)object)->killHistoryTimers[j] = 0;
            }
            ((SharedPlayer *)(object))->killHistoryIndex = -1;
            ((SharedPlayer *)(object))->lastCountRuleVictim = 0;
            ((SharedPlayer *)(object))->lastSquadVictim = 0;
            ((SharedPlayer *)(object))->killHistoryTail = 0;
            ((((SharedPlayer *)(object))->character) = (g_playerActionStateHandlers));
#line 167
            Playerai_InitializeMovementAndAim(object);
            ((SharedPlayer *)(object))->score = 0;
            ((SharedPlayer *)(object))->forceMarkerCounter = 0;
            ItemMenu_ResetEntries(&((SharedPlayer *)object)->toggleMenu);
            if (((CPlayerOptions *)(entry))->active != 0) {
                Player_ResetPlayerForRound(object, ((CPlayerOptions *)(entry))->character);
                List_RemoveIntrusive(&pool->m_FreeList, object);
                List_PrependIntrusive(&pool->m_ActiveList, object);
            }
            attribute_offset += sizeof(ControllerProfile);
            object_offset += sizeof(SharedPlayer);
            if (++i < pool->count) {
                goto initialize_object;
            }
    } else {
        object = ((char *)(pool->m_Players));
#line 186
        roster_index = (s32)((CPlayerOptions *)(entry))->controller;
        ((SharedPlayer *)(object))->computerControlled = ((CPlayerOptions *)(entry))->isBot;
        ((SharedPlayer *)(object))->controlKind = 0;
        if (((SharedPlayer *)(object))->computerControlled != 0 || roster_index < 0 ||
            roster_index >= IN_PLAYERS) {
            ContPad_InitControllerInput(((SharedPlayer *)object)->tuning, &g_botControllerProfile);
            ((SharedPlayer *)(object))->playerIndex = roster_index;
        } else {
            ContPad_InitControllerInput(((SharedPlayer *)object)->tuning, &g_controllerProfiles[roster_index]);
            ((SharedPlayer *)(object))->playerIndex = roster_index;
        }
        owner = ((void *)(((SharedPlayer *)(object))->aiController));
#line 197
        ((((SharedPlayer *)(object))->record) = ((Shared_PlayerSettingsRecord *)entry));
#line 198
        object_id = ((CPlayerOptions *)(entry))->characterSkin;
        ((SharedPlayer *)(object))->firstHandle = 0;
        ((SharedPlayer *)(object))->startupSoundNode = 0;
        ((SharedPlayer *)(object))->currentItem = 0;
        ((SharedPlayer *)(object))->pendingItem = 0;
        ((((SharedPlayer *)(object))->actor.behavior.animation) = (object));
#line 206
        ((SharedPlayer *)(object))->actor.renderPass = (s8)object_id;
        Scaled_InitPlayerState(owner, object);
#line 208
        ((SharedPlayer *)(object))->roundResetWordB = 0;
        ((SharedPlayer *)(object))->projectileBase = first_ammo_row(roster_index);
        ((SharedPlayer *)(object))->projectileIndex = 0;
        ((SharedPlayer *)(object))->fxFlags = 0;
        ((SharedPlayer *)(object))->scoreFrame = 0;
        ((SharedPlayer *)(object))->impactTwistPending = 0;
        for (j = 0; j < 8; j++) {
            ((SharedPlayer *)object)->killHistory[j] = 0;
            ((SharedPlayer *)object)->killHistoryTimers[j] = 0;
        }
        ((SharedPlayer *)(object))->killHistoryIndex = -1;
        ((SharedPlayer *)(object))->lastCountRuleVictim = 0;
        ((SharedPlayer *)(object))->lastSquadVictim = 0;
        ((SharedPlayer *)(object))->killHistoryTail = 0;
        ((((SharedPlayer *)(object))->character) = (g_playerActionStateHandlers));
#line 223
        Playerai_InitializeMovementAndAim(object);
        ((SharedPlayer *)(object))->score = 0;
        ((SharedPlayer *)(object))->forceMarkerCounter = 0;
        ItemMenu_ResetEntries(&((SharedPlayer *)object)->toggleMenu);
        Player_ResetPlayerForRound(object, ((CPlayerOptions *)(entry))->character);
        List_RemoveIntrusive(&pool->m_FreeList, object);
        List_PrependIntrusive(&pool->m_ActiveList, object);
    }

initialized:
    g_matchRoundCounters.m_FragTagMode = 1;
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
void Player_InitializePlayerFromRecord(char *player, s32 slot, Shared_PlayerSettingsRecord *record) {
    extern void ItemMenu_ResetEntries(CItemMenu *);
    s32 i;
    s32 computer;
    u8 team;

    computer = record->locked;
    ((SharedPlayer *)player)->controlKind = 0;
    ((SharedPlayer *)player)->computerControlled = computer;
    if (computer != 0 || slot < 0 || slot >= IN_PLAYERS) {
        ContPad_InitControllerInput(((SharedPlayer *)player)->tuning, &g_botControllerProfile);
        ((SharedPlayer *)player)->playerIndex = record->slot;
    } else {
        ContPad_InitControllerInput(((SharedPlayer *)player)->tuning, &g_controllerProfiles[slot]);
        ((SharedPlayer *)player)->playerIndex = slot;
    }
    ((SharedPlayer *)player)->record = record;
#line 301
    team = record->variant;
    ((SharedPlayer *)player)->firstHandle = 0;
    ((SharedPlayer *)player)->startupSoundNode = 0;
    ((SharedPlayer *)player)->currentItem = 0;
    ((SharedPlayer *)player)->pendingItem = 0;
    ((((SharedPlayer *)player)->actor.behavior.animation) = (player));
#line 309
    ((SharedPlayer *)player)->actor.renderPass = (s8)team;
    Scaled_InitPlayerState(((SharedPlayer *)player)->aiController, player);
#line 311
    ((SharedPlayer *)player)->roundResetWordB = 0;
    ((SharedPlayer *)player)->projectileBase = first_ammo_row(slot);
    ((SharedPlayer *)player)->projectileIndex = 0;
    ((SharedPlayer *)player)->fxFlags = 0;
    ((SharedPlayer *)player)->scoreFrame = 0;
    ((SharedPlayer *)player)->impactTwistPending = 0;
    for (i = 0; i < 8; i++) {
        ((SharedPlayer *)player)->killHistory[i] = 0;
        ((SharedPlayer *)player)->killHistoryTimers[i] = 0;
    }
    ((SharedPlayer *)player)->killHistoryIndex = -1;
    ((SharedPlayer *)player)->lastCountRuleVictim = 0;
    ((SharedPlayer *)player)->lastSquadVictim = 0;
    ((SharedPlayer *)player)->killHistoryTail = 0;
    ((((SharedPlayer *)player)->character) = (g_playerActionStateHandlers));
#line 326
    Playerai_InitializeMovementAndAim(player);
    ((SharedPlayer *)player)->score = 0;
    ((SharedPlayer *)player)->forceMarkerCounter = 0;
    ItemMenu_ResetEntries(&((SharedPlayer *)player)->toggleMenu);
}

void Player_ActivatePlayerAtSpawn(SharedPlayer *actor, s32 character) {
    ((Shared_PlayerSettingsRecord *)(actor->record))->enabled = 1;
#line 335
    Player_ResetPlayerForRound(actor, character);
    Actor_RequestActorState(&actor->weapon, &actor->weapon.behavior, 2);
    Player_PlacePlayerAtSpawnPoint(actor, g_gameSession.selector, 0, 1);
}

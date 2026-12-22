#include <string.h>
#include <stddef.h>
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/VECTOR4F.H"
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
#include "RESMGR/X_PLUS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "CINEMA/CINEMA.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

extern unsigned char g_controllerProfiles[];
#define g_controllerProfiles STORAGE_VIEW(g_controllerProfiles, char[])



extern struct CGameStatus_t g_matchRoundCounters;
#define g_matchRoundCounters STORAGE_VIEW(g_matchRoundCounters, char [])

extern void Cache_DrainAndCompactResources(s32);


extern void Player_AllocPlayerList(CPlayerPool *, s32);
#include "COMMON/PLAYER_ACTION_STATE.H"
extern void Player_ResetPlayerForRound(void *actor, s32 character);



/* Resets a 0x44-byte record: clears it through XPlus_FillMemory, initialises the two lists at offsets
   0xC and 0x20 through List_InitializeIntrusive with 0x16DC and 0x16E0, and clears the words at 0 to 8 and
   0x34 to 0x40. */

/* Refreshes every instance owned by the holder and clears their pending flag. */



void Player_UpdatePlayerCamera(Shared_ActorView *, Shared_ActorView *);

                 /* extern */

                            /* extern */

                            /* extern */
                           /* extern */
                           /* extern */
                    /* extern */
s32 IsModeThirteen(void);

                            /* extern */
void Player_InitActorHudState(Shared_ActorView *);

/* Sets the byte at offset 0x78 of the object at 0x5D8 of an actor, calls Player_ResetPlayerForRound with the
   actor, its second argument and one, then Actor_RequestActorState_Damageai on offsets 0x2E8 and 0x458 with two and
   Player_PlacePlayerAtSpawnPoint with g_playerSpawnSelector, zero and one. */







void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active) {
    extern void ItemMenu_ResetEntries(CItemMenu *);
    s32 i;
    s32 j;
    s32 attribute_offset;
    s32 player_index;
    s32 object_offset;
    s32 roster_index;
    u8 object_id;
    void *owner;
    char *object;
    char *entry;
    char *global;
    char *state;

    List_InitializeIntrusive(&pool->m_FreeList, offsetof(Shared_ActorView, previousPlayer), offsetof(Shared_ActorView, next));
    List_InitializeIntrusive(&pool->m_ActiveList, offsetof(Shared_ActorView, previousPlayer), offsetof(Shared_ActorView, next));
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

    Player_AllocPlayerList(pool, count);
    for (i = 0; i < pool->count; i++) {
        List_AppendIntrusive(&pool->m_FreeList, ((char *)(pool->m_Players))+ i * sizeof(Shared_ActorView));
#line 109
    }

    for (i = 0; i < pool->count; i++) {
        entry = (char *)&((Shared_Game *)global)->playerSettings[i];
        if (((CPlayerOptions *)(entry))->talsetPosse != 0) {
            ((CPlayerOptions *)(entry))->active = 0;
        }
    }

    entry = (char *)&((Shared_Game *)global)->defaults;
    if (((GameModeEnableView *)(global))->local != 0) {
        if (pool->count <= 0) {
            goto initialized;
        }
        i = 0;
        player_index = i;
        attribute_offset = i;
        object_offset = i;
initialize_object:
            entry = (char *)&g_gameSettings.playerSettings[i];
            object = ((char *)(pool->m_Players))+ object_offset;
#line 131
            ((struct Shared_ActorView *)(object))->remote = ((CPlayerOptions *)(entry))->isBot;
            ((struct Shared_ActorView *)(object))->actorState = 0;
            if (((struct Shared_ActorView *)(object))->remote != 0) {
                ContPad_InitControllerInput(((Shared_ActorView *)object)->profile, g_botControllerProfile);
                ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
            } else {
                ContPad_InitControllerInput(((Shared_ActorView *)object)->profile, g_controllerProfiles + attribute_offset);
#line 138
                ((struct Shared_ActorView *)(object))->mode = i;
            }
            owner = ((void *)(((struct Shared_ActorView *)(object))->owner));
#line 141
            ((((struct Shared_ActorView *)(object))->controls) = ((Shared_ControlView *)entry));
#line 142
            object_id = ((CPlayerOptions *)(entry))->characterSkin;
            ((struct Shared_ActorView *)(object))->weaponSoundHandle = 0;
            ((struct Shared_ActorView *)(object))->weaponLoopSoundHandle = 0;
            ((struct Shared_ActorView *)(object))->spawn = 0;
            ((struct Shared_ActorView *)(object))->reservedWord5F0 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord864 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord868 = 0;
            ((((struct Shared_ActorView *)(object))->self) = (object));
#line 150
            ((struct Shared_ActorView *)(object))->id = object_id;
            Scaled_InitPlayerState(owner, object);
#line 152
            ((struct Shared_ActorView *)(object))->special = 0;
            ((struct Shared_ActorView *)(object))->projectileBase = player_index;
            ((struct Shared_ActorView *)(object))->projectileIndex = 0;
            ((struct Shared_ActorView *)(object))->impulseFlags = 0;
            ((struct Shared_ActorView *)(object))->reservedWord11CC = 0;
            ((struct Shared_ActorView *)(object))->reservedWord1218 = 0;
            for (j = 0; j < 8; j++) {
                ((Shared_ActorView *)object)->reset12CC[j] = 0;
                ((Shared_ActorView *)object)->reset12F4[j] = 0;
            }
            ((struct Shared_ActorView *)(object))->reservedWord1338 = -1;
            ((struct Shared_ActorView *)(object))->reservedWord12C4 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord12C8 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord1334 = 0;
            ((((struct Shared_ActorView *)(object))->animationStateTable) = (g_playerActionStateHandlers));
#line 167
            ((struct Shared_ActorView *)(object))->reservedWord11E8 = 0;
            Playerai_InitializeMovementAndAim(object);
            ((struct Shared_ActorView *)(object))->pickupEffectToggle = 0;
            ((struct Shared_ActorView *)(object))->reservedHalf16D8 = 0;
            ItemMenu_ResetEntries(&((Shared_ActorView *)object)->record);
            if (((CPlayerOptions *)(entry))->active != 0) {
                Player_ResetPlayerForRound(object, ((CPlayerOptions *)(entry))->character);
                List_RemoveIntrusive(&pool->m_FreeList, object);
                List_PrependIntrusive(&pool->m_ActiveList, object);
            }
            player_index += 2;
            attribute_offset += sizeof(ControllerProfile);
            object_offset += sizeof(Shared_ActorView);
            if (++i < pool->count) {
                goto initialize_object;
            }
    } else {
        object = ((char *)(pool->m_Players));
#line 186
        roster_index = ((CPlayerOptions *)(entry))->controller;
        ((struct Shared_ActorView *)(object))->remote = ((CPlayerOptions *)(entry))->isBot;
        ((struct Shared_ActorView *)(object))->actorState = 0;
        if (((struct Shared_ActorView *)(object))->remote != 0) {
            ContPad_InitControllerInput(((Shared_ActorView *)object)->profile, g_botControllerProfile);
            ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
        } else {
            ContPad_InitControllerInput(((Shared_ActorView *)object)->profile, g_controllerProfiles + roster_index * sizeof(ControllerProfile));
#line 194
            ((struct Shared_ActorView *)(object))->mode = roster_index;
        }
        owner = ((void *)(((struct Shared_ActorView *)(object))->owner));
#line 197
        ((((struct Shared_ActorView *)(object))->controls) = ((Shared_ControlView *)entry));
#line 198
        object_id = ((CPlayerOptions *)(entry))->characterSkin;
        ((struct Shared_ActorView *)(object))->weaponSoundHandle = 0;
        ((struct Shared_ActorView *)(object))->weaponLoopSoundHandle = 0;
        ((struct Shared_ActorView *)(object))->spawn = 0;
        ((struct Shared_ActorView *)(object))->reservedWord5F0 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord864 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord868 = 0;
        ((((struct Shared_ActorView *)(object))->self) = (object));
#line 206
        ((struct Shared_ActorView *)(object))->id = object_id;
        Scaled_InitPlayerState(owner, object);
#line 208
        ((struct Shared_ActorView *)(object))->special = 0;
        ((struct Shared_ActorView *)(object))->projectileBase = roster_index * 2;
        ((struct Shared_ActorView *)(object))->projectileIndex = 0;
        ((struct Shared_ActorView *)(object))->impulseFlags = 0;
        ((struct Shared_ActorView *)(object))->reservedWord11CC = 0;
        ((struct Shared_ActorView *)(object))->reservedWord1218 = 0;
        for (j = 0; j < 8; j++) {
            ((Shared_ActorView *)object)->reset12CC[j] = 0;
            ((Shared_ActorView *)object)->reset12F4[j] = 0;
        }
        ((struct Shared_ActorView *)(object))->reservedWord1338 = -1;
        ((struct Shared_ActorView *)(object))->reservedWord12C4 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord12C8 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord1334 = 0;
        ((((struct Shared_ActorView *)(object))->animationStateTable) = (g_playerActionStateHandlers));
#line 223
        ((struct Shared_ActorView *)(object))->reservedWord11E8 = 0;
        Playerai_InitializeMovementAndAim(object);
        ((struct Shared_ActorView *)(object))->pickupEffectToggle = 0;
        ((struct Shared_ActorView *)(object))->reservedHalf16D8 = 0;
        ItemMenu_ResetEntries(&((Shared_ActorView *)object)->record);
        Player_ResetPlayerForRound(object, ((CPlayerOptions *)(entry))->character);
        List_RemoveIntrusive(&pool->m_FreeList, object);
        List_PrependIntrusive(&pool->m_ActiveList, object);
    }

initialized:
    state = g_matchRoundCounters;
    ((PlayerPoolModeStateView *)(state))->fragTagMode = 1;
    ((PlayerPoolModeStateView *)(state))->ctfMode = 3;
}

void Player_ResetMenuPool(struct MenuPlayerPoolRecord *record) {
    memset(record, 0, 68);
    List_InitializeIntrusive(&record->m_FreeList, offsetof(Shared_ActorView, previousPlayer), offsetof(Shared_ActorView, next));
    List_InitializeIntrusive(&record->m_ActiveList, offsetof(Shared_ActorView, previousPlayer), offsetof(Shared_ActorView, next));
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
    struct IntPair *modelValue;
    Shared_ActorView *actor;
    if ((IsModeThirteen() != 0) && (Control_IsSnapshotActive() != 0)) {
        Control_RestoreActorSnapshot();
        Control_DeactivateActorSnapshot();
    }
    actor = ((Shared_ActorView *)(pool->m_ActiveList.head));
#line 265
    if (actor != 0) {
        do {
            Player_InitActorHudState(actor);
            floorPolygonResult = Scene_FindFloorPolygon(&g_world, &actor->position);
            actor->weapon.model = floorPolygonResult;
            actor->modelId = floorPolygonResult;
            Player_UpdatePlayerCamera(actor, actor);
            message = ((void *)(actor->message));
#line 273
            if (message != 0) {
                Cinema_UpdateSequenceTrack(message);
            }
            model = ((struct IntPair *)(actor->model));
#line 277
            model->second = model->second & ~4;
            modelValue = ((struct IntPair *)(actor->model));
#line 279
            modelValue->second = modelValue->second & ~4;
            actor = ((Shared_ActorView *)actor)->next;
#line 281
        } while (actor != 0);
    }
}
void Player_InitializePlayerFromRecord(char *player, s32 slot, PlayerSettingsRecordView *record) {
    extern void ItemMenu_ResetEntries(CItemMenu *);
    s32 i;
    s32 computer;
    u8 team;

    computer = record->computer;
    ((Shared_ActorView *)player)->actorState = 0;
    ((Shared_ActorView *)player)->remote = computer;
    if (computer != 0) {
        ContPad_InitControllerInput(((Shared_ActorView *)player)->profile, g_botControllerProfile);
        ((Shared_ActorView *)player)->mode = record->slot;
    } else {
        ContPad_InitControllerInput(((Shared_ActorView *)player)->profile, g_controllerProfiles + slot * sizeof(ControllerProfile));
#line 298
        ((Shared_ActorView *)player)->mode = slot;
    }
    ((((Shared_ActorView *)player)->controls) = ((void *)record));
#line 301
    team = record->team;
    ((Shared_ActorView *)player)->weaponSoundHandle = 0;
    ((Shared_ActorView *)player)->weaponLoopSoundHandle = 0;
    ((Shared_ActorView *)player)->spawn = 0;
    ((Shared_ActorView *)player)->reservedWord5F0 = 0;
    ((Shared_ActorView *)player)->reservedWord864 = 0;
    ((Shared_ActorView *)player)->reservedWord868 = 0;
    ((((Shared_ActorView *)player)->self) = (player));
#line 309
    player[3] = team;
    Scaled_InitPlayerState(((Shared_ActorView *)player)->owner, player);
#line 311
    ((Shared_ActorView *)player)->special = 0;
    ((Shared_ActorView *)player)->projectileBase = slot * 2;
    ((Shared_ActorView *)player)->projectileIndex = 0;
    ((Shared_ActorView *)player)->impulseFlags = 0;
    ((Shared_ActorView *)player)->reservedWord11CC = 0;
    ((Shared_ActorView *)player)->reservedWord1218 = 0;
    for (i = 0; i < 8; i++) {
        ((Shared_ActorView *)player)->reset12CC[i] = 0;
        ((Shared_ActorView *)player)->reset12F4[i] = 0;
    }
    ((Shared_ActorView *)player)->reservedWord1338 = -1;
    ((Shared_ActorView *)player)->reservedWord12C4 = 0;
    ((Shared_ActorView *)player)->reservedWord12C8 = 0;
    ((Shared_ActorView *)player)->reservedWord1334 = 0;
    ((((Shared_ActorView *)player)->animationStateTable) = (g_playerActionStateHandlers));
#line 326
    ((Shared_ActorView *)player)->reservedWord11E8 = 0;
    Playerai_InitializeMovementAndAim(player);
    ((Shared_ActorView *)player)->pickupEffectToggle = 0;
    ((Shared_ActorView *)player)->reservedHalf16D8 = 0;
    ItemMenu_ResetEntries(&((Shared_ActorView *)player)->record);
}

void Player_ActivatePlayerAtSpawn(struct PlayerSpawnActivationActor *actor, s32 character) {
    ((struct Part *)(actor->part))->active = 1;
#line 335
    Player_ResetPlayerForRound(actor, character);
    Actor_RequestActorState(&actor->firstEffect, &actor->secondEffect, 2);
    Player_PlacePlayerAtSpawnPoint(actor, g_gameSession.selector, 0, 1);
}

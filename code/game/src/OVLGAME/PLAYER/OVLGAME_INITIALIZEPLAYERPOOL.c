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
extern unsigned char g_playerActionStateHandlers[];
#define g_playerActionStateHandlers STORAGE_VIEW(g_playerActionStateHandlers, s32 [])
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
s32 SetN64_IsModeThirteen(void);

                            /* extern */
void Player_InitActorHudState(Shared_ActorView *);

/* Sets the byte at offset 0x78 of the object at 0x5D8 of an actor, calls Player_ResetPlayerForRound with the
   actor, its second argument and one, then Actor_RequestActorState_Damageai on offsets 0x2E8 and 0x458 with two and
   Player_PlacePlayerAtSpawnPoint with g_playerSpawnSelector, zero and one. */







void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active) {
    extern void ItemMenu_ResetEntries(CItemMenu *);
    s32 i;
    s32 j;
    s32 entry_offset;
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

    List_InitializeIntrusive(&pool->m_FreeList, 5852, 5856);
    List_InitializeIntrusive(&pool->m_ActiveList, 5852, 5856);
    Control_SetControllerMode(0);
    Cache_DrainAndCompactResources(0);
    global = (char *)&g_gameSettings;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(pool->m_pmePlayers)!= 0) {
#else
#line 95
    if (pool->m_pmePlayers != 0) {
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(pool->m_pmePlayers, void *));
#else
#line 96
        Cache_ReleaseResource(0, pool->m_pmePlayers);
#endif
#line 97
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(pool->m_pmePlayers, 0);
#else
#line 97
        pool->m_pmePlayers = 0;
#endif
#line 98
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(pool->m_Players, 0);
#else
#line 98
        pool->m_Players = 0;
#endif
#line 99
        pool->count = 0;
    }

    if (count == 0) {
        return;
    }

    Player_AllocPlayerList(pool, count);
    for (i = 0; i < pool->count; i++) {
#if __SIZEOF_POINTER__ > 4
        List_AppendIntrusive(&pool->m_FreeList, GUEST_GET(pool->m_Players, char *)+ i * sizeof(SharedPlayer));
#else
#line 108
        List_AppendIntrusive(&pool->m_FreeList, pool->m_Players + i * sizeof(SharedPlayer));
#endif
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
        entry_offset = 208;
        object_offset = i;
initialize_object:
            entry = global + entry_offset;
#if __SIZEOF_POINTER__ > 4
            object = GUEST_GET(pool->m_Players, char *)+ object_offset;
#else
#line 130
            object = pool->m_Players + object_offset;
#endif
#line 131
            ((struct Shared_ActorView *)(object))->remote = ((CPlayerOptions *)(entry))->isBot;
            ((struct Shared_ActorView *)(object))->actorState = 0;
            if (((struct Shared_ActorView *)(object))->remote != 0) {
#if __SIZEOF_POINTER__ > 4
                ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(s32, g_botControllerProfile));
                ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
            } else {
                ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(s32, g_controllerProfiles + attribute_offset));
#else
#line 134
                ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(int, g_botControllerProfile));
                ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
            } else {
                ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(int, g_controllerProfiles + attribute_offset));
#endif
#line 138
                ((struct Shared_ActorView *)(object))->mode = i;
            }
#if __SIZEOF_POINTER__ > 4
            owner = GUEST_GET(((struct Shared_ActorView *)(object))->owner, void *);
#else
#line 140
            owner = ((struct Shared_ActorView *)(object))->owner;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((struct Shared_ActorView *)(object))->controls, (Shared_ControlView *)entry);
#else
#line 141
            ((struct Shared_ActorView *)(object))->controls = (Shared_ControlView *)entry;
#endif
#line 142
            object_id = ((CPlayerOptions *)(entry))->characterSkin;
            ((struct Shared_ActorView *)(object))->weaponSoundHandle = 0;
            ((struct Shared_ActorView *)(object))->weaponLoopSoundHandle = 0;
            ((struct Shared_ActorView *)(object))->spawn = 0;
            ((struct Shared_ActorView *)(object))->reservedWord5F0 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord864 = 0;
            ((struct Shared_ActorView *)(object))->reservedWord868 = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((struct Shared_ActorView *)(object))->self, object);
#else
#line 149
            ((struct Shared_ActorView *)(object))->self = object;
#endif
#line 150
            ((struct Shared_ActorView *)(object))->id = object_id;
            Scaled_InitPlayerState(owner, GUEST_WORD(int, object));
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
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((struct Shared_ActorView *)(object))->animationStateTable, g_playerActionStateHandlers);
#else
#line 166
            ((struct Shared_ActorView *)(object))->animationStateTable = g_playerActionStateHandlers;
#endif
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
            attribute_offset += 548;
            entry_offset += 150;
            object_offset += 5864;
            if (++i < pool->count) {
                goto initialize_object;
            }
    } else {
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(pool->m_Players, char *);
#else
#line 185
        object = pool->m_Players;
#endif
#line 186
        roster_index = ((CPlayerOptions *)(entry))->controller;
        ((struct Shared_ActorView *)(object))->remote = ((CPlayerOptions *)(entry))->isBot;
        ((struct Shared_ActorView *)(object))->actorState = 0;
        if (((struct Shared_ActorView *)(object))->remote != 0) {
#if __SIZEOF_POINTER__ > 4
            ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(s32, g_botControllerProfile));
            ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
        } else {
            ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(s32, g_controllerProfiles + roster_index * sizeof(ControllerProfile)));
#else
#line 190
            ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(int, g_botControllerProfile));
            ((struct Shared_ActorView *)(object))->mode = ((CPlayerOptions *)(entry))->controller;
        } else {
            ContPad_InitControllerInput((char *)&((SharedPlayer *)object)->views5E8.view688_33.body, GUEST_WORD(int, g_controllerProfiles + roster_index * sizeof(ControllerProfile)));
#endif
#line 194
            ((struct Shared_ActorView *)(object))->mode = roster_index;
        }
#if __SIZEOF_POINTER__ > 4
        owner = GUEST_GET(((struct Shared_ActorView *)(object))->owner, void *);
#else
#line 196
        owner = ((struct Shared_ActorView *)(object))->owner;
#endif
#line 197
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((struct Shared_ActorView *)(object))->controls, (Shared_ControlView *)entry);
#else
#line 197
        ((struct Shared_ActorView *)(object))->controls = (Shared_ControlView *)entry;
#endif
#line 198
        object_id = ((CPlayerOptions *)(entry))->characterSkin;
        ((struct Shared_ActorView *)(object))->weaponSoundHandle = 0;
        ((struct Shared_ActorView *)(object))->weaponLoopSoundHandle = 0;
        ((struct Shared_ActorView *)(object))->spawn = 0;
        ((struct Shared_ActorView *)(object))->reservedWord5F0 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord864 = 0;
        ((struct Shared_ActorView *)(object))->reservedWord868 = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((struct Shared_ActorView *)(object))->self, object);
#else
#line 205
        ((struct Shared_ActorView *)(object))->self = object;
#endif
#line 206
        ((struct Shared_ActorView *)(object))->id = object_id;
        Scaled_InitPlayerState(owner, GUEST_WORD(int, object));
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
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((struct Shared_ActorView *)(object))->animationStateTable, g_playerActionStateHandlers);
#else
#line 222
        ((struct Shared_ActorView *)(object))->animationStateTable = g_playerActionStateHandlers;
#endif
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
    XPlus_FillMemory(record, 0, 68);
    List_InitializeIntrusive(&record->m_FreeList, 5852, 5856);
    List_InitializeIntrusive(&record->m_ActiveList, 5852, 5856);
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
    s32 floorPolygonResult;
    struct IntPair *model;
    struct IntPair *modelValue;
    Shared_ActorView *actor;
    if ((SetN64_IsModeThirteen() != 0) && (Control_IsSnapshotActive() != 0)) {
        Control_RestoreActorSnapshot();
        Control_DeactivateActorSnapshot();
    }
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(pool->m_ActiveList.head, Shared_ActorView *);
#else
#line 264
    actor = pool->m_ActiveList.head;
#endif
#line 265
    if (actor != 0) {
        do {
            Player_InitActorHudState(actor);
            floorPolygonResult = Scene_FindFloorPolygon(&g_world, &actor->position);
            actor->weapon.model = floorPolygonResult;
            actor->modelId = floorPolygonResult;
            Player_UpdatePlayerCamera(actor, actor);
#if __SIZEOF_POINTER__ > 4
            message = GUEST_GET(actor->message, void *);
#else
#line 272
            message = actor->message;
#endif
#line 273
            if (message != 0) {
                Cinema_UpdateSequenceTrack(message);
            }
#if __SIZEOF_POINTER__ > 4
            model = GUEST_GET(actor->model, struct IntPair *);
#else
#line 276
            model = actor->model;
#endif
#line 277
            model->second = model->second & ~4;
#if __SIZEOF_POINTER__ > 4
            modelValue = GUEST_GET(actor->model, struct IntPair *);
#else
#line 278
            modelValue = actor->model;
#endif
#line 279
            modelValue->second = modelValue->second & ~4;
#if __SIZEOF_POINTER__ > 4
            actor = GUEST_GET(actor->next, Shared_ActorView *);
#else
#line 280
            actor = actor->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
        ContPad_InitControllerInput((char *)&((SharedPlayer *)player)->views5E8.view688_33.body, GUEST_WORD(s32, g_botControllerProfile));
        ((Shared_ActorView *)player)->mode = record->slot;
    } else {
        ContPad_InitControllerInput((char *)&((SharedPlayer *)player)->views5E8.view688_33.body, GUEST_WORD(s32, g_controllerProfiles + slot * sizeof(ControllerProfile)));
#else
#line 294
        ContPad_InitControllerInput((char *)&((SharedPlayer *)player)->views5E8.view688_33.body, GUEST_WORD(int, g_botControllerProfile));
        ((Shared_ActorView *)player)->mode = record->slot;
    } else {
        ContPad_InitControllerInput((char *)&((SharedPlayer *)player)->views5E8.view688_33.body, GUEST_WORD(int, g_controllerProfiles + slot * sizeof(ControllerProfile)));
#endif
#line 298
        ((Shared_ActorView *)player)->mode = slot;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((Shared_ActorView *)player)->controls, (void *)record);
#else
#line 300
    ((Shared_ActorView *)player)->controls = (void *)record;
#endif
#line 301
    team = record->team;
    ((Shared_ActorView *)player)->weaponSoundHandle = 0;
    ((Shared_ActorView *)player)->weaponLoopSoundHandle = 0;
    ((Shared_ActorView *)player)->spawn = 0;
    ((Shared_ActorView *)player)->reservedWord5F0 = 0;
    ((Shared_ActorView *)player)->reservedWord864 = 0;
    ((Shared_ActorView *)player)->reservedWord868 = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((Shared_ActorView *)player)->self, player);
#else
#line 308
    ((Shared_ActorView *)player)->self = player;
#endif
#line 309
    player[3] = team;
#if __SIZEOF_POINTER__ > 4
    Scaled_InitPlayerState(GUEST_PTR(((s32)GUEST_GET_WORD(((Shared_ActorView *)player)->owner)), int *), GUEST_WORD(int, player));
#else
#line 310
    Scaled_InitPlayerState(GUEST_PTR(((Shared_ActorView *)player)->owner, void *), GUEST_WORD(int, player));
#endif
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
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((Shared_ActorView *)player)->animationStateTable, g_playerActionStateHandlers);
#else
#line 325
    ((Shared_ActorView *)player)->animationStateTable = g_playerActionStateHandlers;
#endif
#line 326
    ((Shared_ActorView *)player)->reservedWord11E8 = 0;
    Playerai_InitializeMovementAndAim(player);
    ((Shared_ActorView *)player)->pickupEffectToggle = 0;
    ((Shared_ActorView *)player)->reservedHalf16D8 = 0;
    ItemMenu_ResetEntries(&((Shared_ActorView *)player)->record);
}

void Player_ActivatePlayerAtSpawn(struct PlayerSpawnActivationActor *actor, s32 character) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(actor->part, struct Part *)->active = 1;
#else
#line 334
    actor->part->active = 1;
#endif
#line 335
    Player_ResetPlayerForRound(actor, character);
    Actor_RequestActorState(&actor->firstEffect, &actor->secondEffect, 2);
    Player_PlacePlayerAtSpawnPoint(actor, g_gameSession.selector, 0, 1);
}

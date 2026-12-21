#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
extern void Control_SetProfileMode(void *, int);
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/WORLD.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "CINEMA/CINEMA.H"

extern f32 g_respawnPlayerInitialPartScale;
/* ROM offsets of the actor part tables: each version names its own copies. */
#if defined(VERSION_US_REV1)
extern u8 g_Gobjinst_BuildActorTransformAddressUsRev1[];
#define ACTORPART_T28C g_Gobjinst_BuildActorTransformAddressUsRev1
extern u8 g_Playerai_ApplyRangedPitchToMatrixAddressUsRev1[];
#define ACTORPART_T290 g_Playerai_ApplyRangedPitchToMatrixAddressUsRev1
extern u8 g_playerDamageReactionCallbackAddressUsRev1[];
#define ACTORPART_T280 g_playerDamageReactionCallbackAddressUsRev1
extern u8 g_Playerai_ApplyLinkedProjectileStatusAddressUsRev1[];
#define ACTORPART_T288 g_Playerai_ApplyLinkedProjectileStatusAddressUsRev1
extern u8 g_Player_DrawPlayerBodyAndWeaponAddressUsRev1[];
#define ACTORPART_ACTION g_Player_DrawPlayerBodyAndWeaponAddressUsRev1
extern u8 g_Player_BuildWeaponHandTransformAddressUsRev1[];
#define ACTORPART_PART1_T28C g_Player_BuildWeaponHandTransformAddressUsRev1
#elif defined(VERSION_US)
extern u8 g_Gobjinst_BuildActorTransformAddressUs[];
#define ACTORPART_T28C g_Gobjinst_BuildActorTransformAddressUs
extern u8 g_Playerai_ApplyRangedPitchToMatrixAddressUs[];
#define ACTORPART_T290 g_Playerai_ApplyRangedPitchToMatrixAddressUs
extern u8 g_playerDamageReactionCallbackAddressUs[];
#define ACTORPART_T280 g_playerDamageReactionCallbackAddressUs
extern u8 g_Playerai_ApplyLinkedProjectileStatusAddressUs[];
#define ACTORPART_T288 g_Playerai_ApplyLinkedProjectileStatusAddressUs
extern u8 g_Player_DrawPlayerBodyAndWeaponAddressUs[];
#define ACTORPART_ACTION g_Player_DrawPlayerBodyAndWeaponAddressUs
extern u8 g_Player_BuildWeaponHandTransformAddressUs[];
#define ACTORPART_PART1_T28C g_Player_BuildWeaponHandTransformAddressUs
#elif defined(VERSION_DE)
extern u8 g_Gobjinst_BuildActorTransformAddressDe[];
#define ACTORPART_T28C g_Gobjinst_BuildActorTransformAddressDe
extern u8 g_Playerai_ApplyRangedPitchToMatrixAddressDe[];
#define ACTORPART_T290 g_Playerai_ApplyRangedPitchToMatrixAddressDe
extern u8 g_playerDamageReactionCallbackAddressDe[];
#define ACTORPART_T280 g_playerDamageReactionCallbackAddressDe
extern u8 g_Playerai_ApplyLinkedProjectileStatusAddressDe[];
#define ACTORPART_T288 g_Playerai_ApplyLinkedProjectileStatusAddressDe
extern u8 g_Player_DrawPlayerBodyAndWeaponAddressDe[];
#define ACTORPART_ACTION g_Player_DrawPlayerBodyAndWeaponAddressDe
extern u8 g_Player_BuildWeaponHandTransformAddressDe[];
#define ACTORPART_PART1_T28C g_Player_BuildWeaponHandTransformAddressDe
#elif defined(VERSION_EU)
extern u8 g_Gobjinst_BuildActorTransformAddressEu[];
#define ACTORPART_T28C g_Gobjinst_BuildActorTransformAddressEu
extern u8 g_Playerai_ApplyRangedPitchToMatrixAddressEu[];
#define ACTORPART_T290 g_Playerai_ApplyRangedPitchToMatrixAddressEu
extern u8 g_playerDamageReactionCallbackAddressEu[];
#define ACTORPART_T280 g_playerDamageReactionCallbackAddressEu
extern u8 g_Playerai_ApplyLinkedProjectileStatusAddressEu[];
#define ACTORPART_T288 g_Playerai_ApplyLinkedProjectileStatusAddressEu
extern u8 g_Player_DrawPlayerBodyAndWeaponAddressEu[];
#define ACTORPART_ACTION g_Player_DrawPlayerBodyAndWeaponAddressEu
extern u8 g_Player_BuildWeaponHandTransformAddressEu[];
#define ACTORPART_PART1_T28C g_Player_BuildWeaponHandTransformAddressEu
#elif defined(VERSION_EU_X)
extern u8 g_Gobjinst_BuildActorTransformAddressEuX[];
#define ACTORPART_T28C g_Gobjinst_BuildActorTransformAddressEuX
extern u8 g_Playerai_ApplyRangedPitchToMatrixAddressEuX[];
#define ACTORPART_T290 g_Playerai_ApplyRangedPitchToMatrixAddressEuX
extern u8 g_playerDamageReactionCallbackAddressEuX[];
#define ACTORPART_T280 g_playerDamageReactionCallbackAddressEuX
extern u8 g_Playerai_ApplyLinkedProjectileStatusAddressEuX[];
#define ACTORPART_T288 g_Playerai_ApplyLinkedProjectileStatusAddressEuX
extern u8 g_Player_DrawPlayerBodyAndWeaponAddressEuX[];
#define ACTORPART_ACTION g_Player_DrawPlayerBodyAndWeaponAddressEuX
extern u8 g_Player_BuildWeaponHandTransformAddressEuX[];
#define ACTORPART_PART1_T28C g_Player_BuildWeaponHandTransformAddressEuX
#endif
extern void Gobjinst_InitializePlacedActor(void *, void *, int, s32);
extern void Actor_RequestActorState(void *, void *, s32);
extern void Weaponai_ApplyWeaponSwitch(void *, void *);
extern void Player_UpdatePlayerCamera(void *, void *);
#include "MENU/INITVIEW.H"
#include "ACHIEVE/ACHIEVE.H"
/* Initialises an actor and its embedded part at 0x2E8: sets the shared table pointers and flag bits (one flag
 * depends on g_frontendScreenStatus.settings.local), runs the part setup calls, then copies the view's position into the actor. */
#if __SIZEOF_POINTER__ > 4
typedef struct ActorInitPart {
    u8 pad0[0x18]; N64cGuestPtr view;
    u8 pad1C[0x34]; f32 x, y, z;
    u8 pad5C[0xA4]; u32 flags;
    u8 pad104[0xA0]; s8 marker;
    u8 pad1A5[0x33]; N64cGuestPtr owner;
    u8 pad1DC[0xA0]; N64cGuestPtr action;
    N64cGuestPtr table280; u8 pad284[4]; N64cGuestPtr table288;
    N64cGuestPtr table28C; N64cGuestPtr table290; u8 pad294[0x54];
} ActorInitPart;
#else
#line 90
typedef struct ActorInitPart {
    u8 pad0[0x18]; InitView *view;
    u8 pad1C[0x34]; f32 x, y, z;
    u8 pad5C[0xA4]; u32 flags;
    u8 pad104[0xA0]; s8 marker;
    u8 pad1A5[0x33]; void *owner;
    u8 pad1DC[0xA0]; void *action;
    void *table280; u8 pad284[4]; void *table288;
    void *table28C; void *table290; u8 pad294[0x54];
} ActorInitPart;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct ActorInitRecord {
    ActorInitPart part[2];
    u8 pad5D0[0xC]; N64cGuestPtr auxiliary;
    u8 pad5E0[0x4E]; s16 selection;
} ActorInitRecord;
#else
#line 100
typedef struct ActorInitRecord {
    ActorInitPart part[2];
    u8 pad5D0[0xC]; void *auxiliary;
    u8 pad5E0[0x4E]; s16 selection;
} ActorInitRecord;
#endif
void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *rec, s32 mode, s32 index) {
    char *actor = (char *)player;
    ActorInitRecord *record = (ActorInitRecord *)player;
    u32 flags;
    u32 t1, t2, t3;
    InitView *view;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->part[0].owner, actor);
#else
#line 111
    record->part[0].owner = actor;
#endif
    Gobjinst_InitializePlacedActor(actor, rec, mode, 0);
#line 113
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->part[0].owner, actor);
#else
#line 113
    record->part[0].owner = actor;
#endif
    t1 = record->part[0].flags | 0x100000;
    t2 = t1 | 0x10000;
    t3 = t2 | 0x1000000;
    flags = t3 | 0x2000000;
    record->part[0].flags = flags;
    if (g_frontendScreenStatus.settings.local == 0) {
        record->part[0].flags = flags | 0x10000000;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(record->part[0].table28C, ACTORPART_T28C);
    GUEST_SET_CB(record->part[0].table290, ACTORPART_T290);
    GUEST_SET_CB(record->part[0].table280, ACTORPART_T280);
    GUEST_SET_CB(record->part[0].table288, ACTORPART_T288);
    if (g_frontendScreenStatus.settings.local != 0) {
        GUEST_SET_CB(record->part[0].action, ACTORPART_ACTION);
    }
#else
#line 122
    record->part[0].table28C = ACTORPART_T28C;
    record->part[0].table290 = ACTORPART_T290;
    record->part[0].table280 = ACTORPART_T280;
    record->part[0].table288 = ACTORPART_T288;
    if (g_frontendScreenStatus.settings.local != 0) {
        record->part[0].action = ACTORPART_ACTION;
    }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->part[1].owner, actor);
#else
#line 129
    record->part[1].owner = actor;
#endif
    Gobjinst_InitializePlacedActor(((char *)&((SharedPlayer *)actor)->views1C.view2E8_27.weapon), rec, mode, 0);
#line 131
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(record->part[1].table28C, ACTORPART_PART1_T28C);
#else
#line 131
    record->part[1].table28C = ACTORPART_PART1_T28C;
#endif
    record->part[1].marker = -1;
    record->part[1].flags |= 0x200000;
    record->part[1].x = g_respawnPlayerInitialPartScale;
    record->part[1].y = g_respawnPlayerInitialPartScale;
    record->part[1].z = g_respawnPlayerInitialPartScale;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->part[1].owner, actor);
#else
#line 137
    record->part[1].owner = actor;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(record->part[1].table280, ACTORPART_T280);
    GUEST_SET_CB(record->part[1].table288, ACTORPART_T288);
#else
#line 138
    record->part[1].table280 = ACTORPART_T280;
    record->part[1].table288 = ACTORPART_T288;
#endif
    record->selection = -1;
    record->part[1].flags &= 0xFFFEFFFF;
    Actor_RequestActorState(((char *)&((SharedPlayer *)actor)->views1C.view2E8_27.weapon), ((char *)&((SharedPlayer *)actor)->views1C.view458_29.ammo), 0);
    Weaponai_ApplyWeaponSwitch(((char *)&((SharedPlayer *)actor)->views1C.view2E8_27.weapon), ((char *)&((SharedPlayer *)actor)->views1C.view458_29.ammo));
    Player_UpdatePlayerCamera(actor, actor);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->auxiliary, void *) != 0) {
#else
#line 145
    if (record->auxiliary != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        Cinema_UpdateSequenceTrack(GUEST_GET(record->auxiliary, void *));
#else
#line 146
        Cinema_UpdateSequenceTrack(record->auxiliary);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    record->part[0].x = (GUEST_GET(record->part[0].view, InitView *))->x;
#else
#line 148
    record->part[0].x = (record->part[0].view)->x;
#endif
#if __SIZEOF_POINTER__ > 4
    record->part[0].y = (GUEST_GET(record->part[0].view, InitView *))->y;
#else
#line 149
    record->part[0].y = (record->part[0].view)->y;
#endif
#if __SIZEOF_POINTER__ > 4
    record->part[0].z = (GUEST_GET(record->part[0].view, InitView *))->z;
#else
#line 150
    record->part[0].z = (record->part[0].view)->z;
#endif
#if __SIZEOF_POINTER__ > 4
    view = GUEST_GET(record->part[0].view, InitView *);
#else
#line 151
    view = record->part[0].view;
#endif
    view->flags &= ~4;
}

#define FIELD(type, base, off) (*(type *)((char *)(base) + (off)))
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_currentStagePreset;
#else
#line 169
extern void *g_currentStagePreset;
#endif
extern char g_roundStartModeSpecificDialogTable[], g_playerMenuDialogTable[], g_roundStartDefaultDialogTable[];
struct RespawnPlayer;
extern s32 Control_IsSnapshotActive(void);
extern void *Pools_RecycleModel(void *);
extern void TeamSelect_ResetWeaponWheel(void *);
extern void TeamSelect_ResetTeamWheel(void *);
extern int Player_GetLevelProgress(void *, s32);
extern void Player_ResetPlayerWeapons(struct RespawnPlayer *);
extern void Player_ResetRespawnedPlayer(struct RespawnPlayer *);
extern void Menu_OpenDialog(void *, void *, int, s32, s32);
/* Resets a player/actor record for a new run: marks it active, stores the character, picks up the HUD
 * object, clears the per-slot counters and weapon tables, selects the start mode from the multiplayer setting
 * and zeroes the per-player entries of the two global tables. */
typedef struct PlayerRoundStats {
    s16 totals[6];
    s16 counts[4][8];
} PlayerRoundStats;

#if __SIZEOF_POINTER__ > 4
typedef struct PlayerRoundReset {
    u8 reserved0[0x5D8];
    N64cGuestPtr stats;
    u8 reserved5DC[0x68];
    u8 counters[2][6];
} PlayerRoundReset;
#else
#line 188
typedef struct PlayerRoundReset {
    u8 reserved0[0x5D8];
    PlayerRoundStats *stats;
    u8 reserved5DC[0x68];
    u8 counters[2][6];
} PlayerRoundReset;
#endif

extern u8 g_gameControllerMode; /* MIXED Player_ResetPlayerForRound */
void Player_ResetPlayerForRound(void *actor, s32 character) {
    s32 i;
    unsigned long counterAddress;
    unsigned long counterAddress2;
    s32 openFlag = 0;
    char *globals;
    Control_IsSnapshotActive();
    FIELD(s32, actor, 1488) = 1;
    FIELD(s32, actor, 1504) = character;
    if (FIELD(s32, actor, 5200) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_STORE_AT(actor, 1500, Pools_RecycleModel(&g_frontendScreenStatus));
#else
#line 206
        FIELD(void *, actor, 1500) = Pools_RecycleModel(&g_frontendScreenStatus);
#endif
#line 207
        if (g_attractTimeoutEnabled != 0) { /* g_frontendScreenStatus + 6340 */
            FIELD(s32, actor, 5200) = 1;
        }
    } else {
        FIELD(s32, actor, 1500) = 0;
    }
    TeamSelect_ResetWeaponWheel((char *)&((SharedPlayer *)actor)->views5E8.view938_128.strokes);
    TeamSelect_ResetTeamWheel((char *)&((SharedPlayer *)actor)->views5E8.viewCCC_164.teamWheel);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    for (i = 1; i < 22; i++) {
        FIELD(u8, actor, 1538 + i * 2) = 0;
        FIELD(s8, actor, 1539 + i * 2) = -1;
    }
    FIELD(u8, actor, 1538) = 1;
    FIELD(u8, actor, 1539) = 0;
    FIELD(u8, actor, 1545) = 2;
    FIELD(u8, actor, 1546) = 1;
    FIELD(u8, actor, 1547) = 1;
    FIELD(u8, actor, 1544) = 1;
    FIELD(u8, actor, 1558) = 1;
    FIELD(u8, actor, 1542) = 1;
    FIELD(u8, actor, 1559) = 4;
    FIELD(u8, actor, 1543) = 5;
    FIELD(u8, actor, 1566) = 1;
    FIELD(u8, actor, 1567) = 6;
#endif
    FIELD(s16, actor, 1512) = 0;
    i = 5;
    counterAddress = (unsigned long)actor + i;
    do {
        *(u8 *)(counterAddress + ((ptrdiff_t)offsetof(Shared_ActorView, eventCounters[0]))) = 0;
        counterAddress--;
    } while (--i >= 0);
    i = 5;
    counterAddress2 = (unsigned long)actor + i;
    do {
        *(u8 *)(counterAddress2 + ((ptrdiff_t)offsetof(Shared_ActorView, eventCounters[1]))) = 0;
        counterAddress2--;
    } while (--i >= 0);
    if (g_frontendScreenStatus.settings.local != 0) {
        if (g_gameControllerMode == 1 && FIELD(s32, actor, 5200) == 0) {
#if __SIZEOF_POINTER__ > 4
            u32 value = Player_GetLevelProgress(g_localPlayerProfiles + FIELD(s32, actor, 1492) * sizeof(Profile), FIELD(s8, GUEST_LOAD_AT(actor, 1496, void *), 128));
#else
#line 248
            u32 value = Player_GetLevelProgress(g_localPlayerProfiles + FIELD(s32, actor, 1492) * sizeof(Profile), FIELD(s8, FIELD(void *, actor, 1496), 128));
#endif
#line 249
            FIELD(s32, actor, 4924) = ((value & 0xFF) >> 1) + 1;
        }
#if __SIZEOF_POINTER__ > 4
        if (g_gameControllerMode == 4 && FIELD(s32, actor, 5200) == 0 && GUEST_GET(g_currentStagePreset, void *) != 0) {
#else
#line 251
        if (g_gameControllerMode == 4 && FIELD(s32, actor, 5200) == 0 && g_currentStagePreset != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            FIELD(s32, actor, 4924) = FIELD(u8, GUEST_GET(g_currentStagePreset, void *), 40);
#else
#line 252
            FIELD(s32, actor, 4924) = FIELD(u8, g_currentStagePreset, 40);
#endif
        }
        FIELD(s16, actor, 1514) = 1;
    } else {
        FIELD(s16, actor, 1514) = 3;
    }
    FIELD(s32, actor, 5064) = 0;
    Player_ResetPlayerWeapons((struct RespawnPlayer *)actor);
    FIELD(s32, actor, 1648) = 0;
    FIELD(s32, actor, 1652) = 0;
    FIELD(s32, actor, 2156) = -1;
    FIELD(s32, actor, 2160) = -1;
    for (i = 0; i < 8; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((PlayerRoundReset *)actor)->stats, PlayerRoundStats *)->counts[2][i] = 0;
#else
#line 265
        ((PlayerRoundReset *)actor)->stats->counts[2][i] = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((PlayerRoundReset *)actor)->stats, PlayerRoundStats *)->counts[3][i] = 0;
#else
#line 266
        ((PlayerRoundReset *)actor)->stats->counts[3][i] = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((PlayerRoundReset *)actor)->stats, PlayerRoundStats *)->counts[0][i] = 0;
#else
#line 267
        ((PlayerRoundReset *)actor)->stats->counts[0][i] = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(((PlayerRoundReset *)actor)->stats, PlayerRoundStats *)->counts[1][i] = 0;
#else
#line 268
        ((PlayerRoundReset *)actor)->stats->counts[1][i] = 0;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 0) = 0;
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 2) = 0;
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 4) = 0;
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 6) = 0;
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 10) = 0;
    FIELD(s16, GUEST_LOAD_AT(actor, 1496, void *), 8) = 0;
    FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 141) = 0;
    FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 142) = 0;
    FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 143) = 0;
    FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 144) = 0;
#else
#line 270
    FIELD(s16, FIELD(void *, actor, 1496), 0) = 0;
    FIELD(s16, FIELD(void *, actor, 1496), 2) = 0;
    FIELD(s16, FIELD(void *, actor, 1496), 4) = 0;
    FIELD(s16, FIELD(void *, actor, 1496), 6) = 0;
    FIELD(s16, FIELD(void *, actor, 1496), 10) = 0;
    FIELD(s16, FIELD(void *, actor, 1496), 8) = 0;
    FIELD(u8, FIELD(void *, actor, 1496), 141) = 0;
    FIELD(u8, FIELD(void *, actor, 1496), 142) = 0;
    FIELD(u8, FIELD(void *, actor, 1496), 143) = 0;
    FIELD(u8, FIELD(void *, actor, 1496), 144) = 0;
#endif
#line 280
    FIELD(s32, actor, 1592) = 0;
    FIELD(s32, actor, 1596) = 1;
    FIELD(s32, actor, 1600) = 0;
    FIELD(s32, actor, 2152) = 1;
    Player_ResetRespawnedPlayer((struct RespawnPlayer *)actor);
    globals = (char *)&g_gameSettings;
    if (FIELD(u8, globals, 29) != 0) {
        FIELD(s32, actor, 5096) = 0;
    }
    if (openFlag != 0) {
        char *table;
        if (FIELD(u8, globals, 29) != 0) {
#if __SIZEOF_POINTER__ > 4
            FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 128) = 0;
#else
#line 292
            FIELD(u8, FIELD(void *, actor, 1496), 128) = 0;
#endif
#line 293
            FIELD(s32, actor, 1504) = 0;
            FIELD(s32, actor, 2140) = 1;
            table = g_roundStartModeSpecificDialogTable;
            if (FIELD(s32, globals, 1532) == 0) {
                table = g_playerMenuDialogTable;
            }
        } else {
            table = g_roundStartDefaultDialogTable;
        }
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog((char *)&((GameplayCamera *)GUEST_LOAD_AT(actor, 1500, void *))->messageList, table, GUEST_WORD(int, actor), FIELD(s32, actor, 1688), FIELD(s32, actor, 1492));
#else
#line 302
        Menu_OpenDialog((char *)&((GameplayCamera *)FIELD(void *, actor, 1500))->messageList, table, GUEST_WORD(int, actor), FIELD(s32, actor, 1688), FIELD(s32, actor, 1492));
#endif
#line 303
    }
    g_playerHitCounts[FIELD(s32, actor, 1492)] = 0;
    g_playerCountedShots[FIELD(s32, actor, 1492)] = 0;

}

#ifndef FIELD
#define FIELD(type, base, off) (*(type *)((char *)(base) + (off)))
#endif
extern char g_hudStatusWidgetMoverScriptOne[], g_hudStatusWidgetMoverScriptTwo[], g_hudStatusWidgetMoverScriptThree[], g_hudStatusWidgetMoverScriptFour[], g_hudLivesInitialMoverScript[];
extern char k_PlaceplayerlightEncodedWords[], g_hudScoreInitialMoverScript[], g_hudCountInitialMoverScript[], g_hudSquadInitialMoverScript[];
#undef g_activeActorKind
extern unsigned char g_activeActorKind[];
#define g_activeActorKind STORAGE_VIEW(g_activeActorKind, u32)
extern void Playerai_LoadActorModel(void *actor);
extern void Playerai_UpdateCharacterModel(void *);
extern void OnScreen_InitMover(void *, short, short);
extern void Link_DispatchObjectLinks(void *, s32, void *);
/* Prepares an actor's per-run HUD state: runs the mode-specific setup when the session byte is set, resets
 * the record at 0x878 to its defaults, lays out the nine on-screen widgets at 0xE2C..0x10C0 (position, then
 * their string tables), the two score fields and the 0x10FC panel, and copies the parent's four-word block. */
typedef struct { s32 a, b, c, d; } HudQuad;
void Player_InitActorHudState(SharedPlayer *actor) {
    char *session = (char *)&g_gameSettings;
    char *hud;
    char *widget;
    s32 enabled;
    if (FIELD(u8, session, 29) != 0) {
        Playerai_LoadActorModel(actor);
        Playerai_UpdateCharacterModel(actor);
#if __SIZEOF_POINTER__ > 4
        if (FIELD(u8, GUEST_LOAD_AT(actor, 1496, void *), 145) == 0 && FIELD(u8, session, 13) == 1) {
#else
#line 322
        if (FIELD(u8, FIELD(void *, actor, 1496), 145) == 0 && FIELD(u8, session, 13) == 1) {
#endif
#line 323
            Achieve_ApplyProfileWeaponUnlocks(actor);
        }
    }
    hud = (char *)&actor->views5E8.view878_158.effect;
    FIELD(s32, hud, 180) = 0;
    FIELD(s32, hud, 8) = 0;
    FIELD(s32, hud, 184) = 0;
    FIELD(s32, hud, 4) = -1;
    FIELD(s32, actor, 2168) = -1;
    FIELD(s32, hud, 168) = 0;
    FIELD(s32, hud, 156) = 0;
    FIELD(s32, hud, 164) = 0;
    FIELD(f32, hud, 172) = 437.5f;
    FIELD(f32, hud, 176) = (-675.0f);
    FIELD(f32, hud, 144) = 0.25f;
    FIELD(f32, hud, 148) = 0.1875f;
    FIELD(f32, hud, 152) = 0.25f;
    FIELD(f32, hud, 160) = 1.5707965f;
    FIELD(s32, actor, 4528) = 0;
#if __SIZEOF_POINTER__ > 4
    Control_SetProfileMode(GUEST_PTR(FIELD(s32, actor, 1688), void *), 1);
#else
#line 339
    Control_SetProfileMode((void *)FIELD(s32, actor, 1688), 1);
#endif
#line 340
    FIELD(s32, actor, 1656) = 0;
    FIELD(s32, actor, 1660) = 0;
    FIELD(s32, actor, 1664) = 0;
    FIELD(s32, actor, 1668) = 0;
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[0];
    OnScreen_InitMover(widget, 120, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptOne);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[1];
    OnScreen_InitMover(widget, 190, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptTwo);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[2];
    OnScreen_InitMover(widget, 260, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptThree);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[3];
    OnScreen_InitMover(widget, 28, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptFour);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[4];
    OnScreen_InitMover(widget, -64, 16);
    OnScreen_StartMoverScript(widget, g_hudLivesInitialMoverScript);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[5];
    OnScreen_InitMover(widget, 40, 16);
    OnScreen_StartMoverScript(widget, k_PlaceplayerlightEncodedWords);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[9];
    OnScreen_InitMover(widget, -82, 16);
    OnScreen_StartMoverScript(widget, g_hudScoreInitialMoverScript);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[10];
    FIELD(f32, actor, 4220) = 255.0f;
    OnScreen_InitMover(widget, -82, 68);
    OnScreen_StartMoverScript(widget, g_hudCountInitialMoverScript);
    widget = (char *)&((Shared_ActorView *)actor)->hudMovers[11];
    OnScreen_InitMover(widget, -82, 68);
    OnScreen_StartMoverScript(widget, g_hudSquadInitialMoverScript);
    OnScreen_InitMover((char *)&((Shared_ActorView *)actor)->hudMovers[7], 24, (s16)((u16)g_hudReferenceViewportHeight + 96));
    OnScreen_InitMover((char *)&((Shared_ActorView *)actor)->hudMovers[8], 24, (s16)((u16)g_hudReferenceViewportHeight + 96));
    OnScreen_InitMover((char *)&((Shared_ActorView *)actor)->hudMovers[12], 100, 100);
    FIELD(s32, actor, 4548) = 0;
    FIELD(s32, actor, 1980) = 0;
    FIELD(s32, actor, 4404) = FIELD(s32, actor, 1508);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_LOAD_AT(actor, 1500, void *) != 0) {
        *(HudQuad *)(&((Shared_ActorView *)actor)->cameraOrientation) = *(HudQuad *)(&((GameplayCamera *)GUEST_LOAD_AT(actor, 1500, void *))->orientation);
    }
#else
#line 384
    if (FIELD(void *, actor, 1500) != 0) {
        *(HudQuad *)(&((Shared_ActorView *)actor)->cameraOrientation) = *(HudQuad *)(&((GameplayCamera *)FIELD(void *, actor, 1500))->orientation);
    }
#endif
#line 387
    Playerai_InitializeMovementAndAim(actor);
    enabled = 0;
    if (Cinema_IsSequenceActive() == 0) {
        enabled = enabled < (u32)(g_activeActorKind ^ 0x3E7);
    }
    if (g_world.visibilityEnabled != 0) {
        enabled = 1;
    }
    if (enabled != 0) {
        FIELD(s32, actor, 1516) = g_activeActorKind;
    }
    FIELD(s32, actor, 4648) = 0;
    FIELD(s32, actor, 4644) = 0;
    Cinema_ClearPlaybackFlag();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_LOAD_AT(actor, 20, void *) != 0) {
        Link_DispatchObjectLinks(GUEST_LOAD_AT(actor, 20, void *), 1, actor);
    }
#else
#line 401
    if (FIELD(void *, actor, 20) != 0) {
        Link_DispatchObjectLinks(FIELD(void *, actor, 20), 1, actor);
    }
#endif
#line 404
    Cinema_SetPlaybackFlag();
}

/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "TYPES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
/** Reset a player for a new life: restore health, clear status timers and effects, and drop any carried object. */





typedef struct RespawnPair {
    signed char kind;
    signed char state;
} RespawnPair;

#if __SIZEOF_POINTER__ > 4
typedef struct RespawnPlayer {
    char pad0[0x38];
    int moving;
    char pad3C[0x174 - 0x3C];
    int maxHealth;
    char pad178[0x5D4 - 0x178];
    int character;
    char pad5D8[0x5E4 - 0x5D8];
    int health;
    char pad5E8[0x5EA - 0x5E8];
    short state;
    char pad5EC[0x602 - 0x5EC];
    RespawnPair effects[22];
    char pad62E[0x670 - 0x62E];
    float bob;
    char pad674[0x698 - 0x674];
    N64cGuestPtr anim;
    char pad69C[0x11B4 - 0x69C];
    int reservedWordA;
    int movementBlocked;
    char pad11BC[0x11D8 - 0x11BC];
    int recoil;
    char pad11DC[0x11E4 - 0x11DC];
    int reservedWordB;
    N64cGuestPtr carried;
    int reservedWordC;
    char pad11F0[0x11FC - 0x11F0];
    int reservedWordD;
    char pad1200[0x1210 - 0x1200];
    int reservedWordE;
    char pad1214[0x12C0 - 0x1214];
    float fade;
    char pad12C4[0x13C8 - 0x12C4];
    int sequenceRunEndActive;
    char pad13CC[0x13D4 - 0x13CC];
    int reservedWordF;
    int heldActor;
    int reservedWordG;
    int reservedWordH;
    int reservedWordI;
    char pad13E8[0x1450 - 0x13E8];
    int isBot;
    N64cGuestPtr brain;
} RespawnPlayer;
#else
#line 416
typedef struct RespawnPlayer {
    char pad0[0x38];
    int moving;
    char pad3C[0x174 - 0x3C];
    int maxHealth;
    char pad178[0x5D4 - 0x178];
    int character;
    char pad5D8[0x5E4 - 0x5D8];
    int health;
    char pad5E8[0x5EA - 0x5E8];
    short state;
    char pad5EC[0x602 - 0x5EC];
    RespawnPair effects[22];
    char pad62E[0x670 - 0x62E];
    float bob;
    char pad674[0x698 - 0x674];
    void *anim;
    char pad69C[0x11B4 - 0x69C];
    int reservedWordA;
    int movementBlocked;
    char pad11BC[0x11D8 - 0x11BC];
    int recoil;
    char pad11DC[0x11E4 - 0x11DC];
    int reservedWordB;
    LevelActor *carried;
    int reservedWordC;
    char pad11F0[0x11FC - 0x11F0];
    int reservedWordD;
    char pad1200[0x1210 - 0x1200];
    int reservedWordE;
    char pad1214[0x12C0 - 0x1214];
    float fade;
    char pad12C4[0x13C8 - 0x12C4];
    int sequenceRunEndActive;
    char pad13CC[0x13D4 - 0x13CC];
    int reservedWordF;
    int heldActor;
    int reservedWordG;
    int reservedWordH;
    int reservedWordI;
    char pad13E8[0x1450 - 0x13E8];
    int isBot;
    void *brain;
} RespawnPlayer;
#endif



static inline int isOnline(void) {
    return g_frontendScreenStatus.settings.local;
}
extern unsigned int g_gameLoopFrameCount;


extern void Playerai_ClearDamageTimers(struct RespawnPlayer *);
extern void Control_SetProfileMode(void *, int);
extern void Playerai_InitializePlayerHealth(struct RespawnPlayer *);
extern int SetN64_IsModeThirteen(void);

extern void Player_ResetPlayerWeapons(struct RespawnPlayer *);
extern void Nav_ResetPlayerState(void *);
extern void Barrel_StopActorLoopingSound(LevelActor *, s32 *);
extern void Animpool_ReleaseSceneEffect(LevelActor *);
static inline void releaseState(LevelActor *carried, s32 *state) {
    if (state != 0) {
        Barrel_StopActorLoopingSound(carried, state);
        *state |= 0x20;
    }
}

void Player_ResetRespawnedPlayer(struct RespawnPlayer *player) {
    int i;
    LevelActor *carried;

    Playerai_ClearDamageTimers(player);
    player->moving = 0;
    player->fade = g_respawnPlayerInitialFade;
#if __SIZEOF_POINTER__ > 4
    Control_SetProfileMode(GUEST_GET(player->anim, void *), 1);
#else
#line 492
    Control_SetProfileMode(player->anim, 1);
#endif
    if (g_frontendScreenStatus.settings.local != 0) {
        Playerai_InitializePlayerHealth(player);
    } else {
        if (player->isBot == 0) {
            player->health = g_characterHealthBonuses[player->character].value + 25600;
        } else {
            player->health = 25600;
        }
        player->maxHealth = player->health;
    }
    player->bob = g_respawnPlayerInitialBob;
    Playerai_InitializeMovementAndAim(player);
    player->recoil = 0;
    player->reservedWordD = 0;
    player->reservedWordH = 0;
    player->reservedWordE = 0;
    player->reservedWordC = 0;
    player->reservedWordB = 0;
    player->heldActor = 0;
    player->reservedWordG = 0;
    player->reservedWordI = 0;
    player->reservedWordF = 0;
    if (SetN64_IsModeThirteen() != 0 && g_frontendScreenStatus.settings.local == 0 && g_gameLoopFrameCount > 10 && player->state < 11) {
        SoundElement_PlayDialogGroup(g_playerStateDialogGroups[player->state]);
    }
    if (isOnline()) {
        Player_ResetPlayerWeapons(player);
    }
    player->reservedWordA = 0;
    player->movementBlocked = 0;
    player->sequenceRunEndActive = 0;
    if (player->isBot != 0) {
#if __SIZEOF_POINTER__ > 4
        Nav_ResetPlayerState(GUEST_GET(player->brain, void *));
#else
#line 525
        Nav_ResetPlayerState(player->brain);
#endif
    }
    for (i = 1; i < 22; i++) {
        if (player->effects[i].state == 3 || player->effects[i].state == 7) {
            player->effects[i].kind = 0;
            player->effects[i].state = -1;
        }
    }
#if __SIZEOF_POINTER__ > 4
    carried = GUEST_GET(player->carried, LevelActor *);
#else
#line 533
    carried = player->carried;
#endif
    if (carried != 0) {
        releaseState(carried, &carried->behaviorFlags);
        carried->flags &= ~0x2000;
        carried->flags &= ~0x100;
#if __SIZEOF_POINTER__ > 4
        Animpool_ReleaseSceneEffect(GUEST_GET(player->carried, LevelActor *));
#else
#line 538
        Animpool_ReleaseSceneEffect(player->carried);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(player->carried, 0);
#else
#line 539
        player->carried = 0;
#endif
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_OVLGAME_PLAYER_PLAYER_RESETPLAYERFORROUND_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_OVLGAME_PLAYER_PLAYER_RESETPLAYERFORROUND_C.H"
#endif
#endif
/* end of guest layout checks */

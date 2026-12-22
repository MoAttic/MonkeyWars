#include "PORT/GAME_AUDIO.H"
#include <stdint.h>
#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
extern void Control_SetProfileMode(void *, int);
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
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
extern void Gobjinst_BuildActorTransform();

extern void Playerai_ApplyRangedPitchToMatrix();

extern void Playerai_ApplyDamagePacket();

extern void Playerai_ApplyLinkedProjectileStatus();

extern void Player_DrawPlayerBodyAndWeapon();

extern void Player_BuildWeaponHandTransform();
#define ACTORPART_T28C Gobjinst_BuildActorTransform
#define ACTORPART_T290 Playerai_ApplyRangedPitchToMatrix
#define ACTORPART_T280 Playerai_ApplyDamagePacket
#define ACTORPART_T288 Playerai_ApplyLinkedProjectileStatus
#define ACTORPART_ACTION Player_DrawPlayerBodyAndWeapon
#define ACTORPART_PART1_T28C Player_BuildWeaponHandTransform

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
 * depends on g_gameSettings.local), runs the part setup calls, then copies the view's position into the actor. */
void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *rec, s32 mode, s32 index) {
    char *actor = (char *)player;
    Shared_ActorView *record = (Shared_ActorView *)player;
    LevelActor *part[2] = { (LevelActor *)player, &record->weapon };
    u32 flags;
    u32 t1, t2, t3;
    InitView *view;
    ((part[0]->controller) = (actor));
    Gobjinst_InitializePlacedActor(actor, rec, mode, 0);
#line 113
    ((part[0]->controller) = (actor));
    t1 = part[0]->flags | 0x100000;
    t2 = t1 | 0x10000;
    t3 = t2 | 0x1000000;
    flags = t3 | 0x2000000;
    part[0]->flags = flags;
    if (g_gameSettings.local == 0) {
        part[0]->flags = flags | 0x10000000;
    }
    ((part[0]->behavior.callback11C) = (ACTORPART_T28C));
    ((part[0]->behavior.updateAngle) = (ACTORPART_T290));
    ((part[0]->behavior.hit) = (ACTORPART_T280));
    ((part[0]->behavior.updateStatus) = (ACTORPART_T288));
    if (g_gameSettings.local != 0) {
        ((part[0]->behavior.draw) = (ACTORPART_ACTION));
    }
    ((part[1]->controller) = (actor));
    Gobjinst_InitializePlacedActor(&record->weapon, rec, mode, 0);
#line 131
    ((part[1]->behavior.callback11C) = (ACTORPART_PART1_T28C));
    part[1]->animationState = -1;
    part[1]->flags |= 0x200000;
    part[1]->scale.x = g_respawnPlayerInitialPartScale;
    part[1]->scale.y = g_respawnPlayerInitialPartScale;
    part[1]->scale.z = g_respawnPlayerInitialPartScale;
    ((part[1]->controller) = (actor));
    ((part[1]->behavior.hit) = (ACTORPART_T280));
    ((part[1]->behavior.updateStatus) = (ACTORPART_T288));
    record->selectedAction = -1;
    part[1]->flags &= 0xFFFEFFFF;
    Actor_RequestActorState(&record->weapon, &record->weapon.behavior, 0);
    Weaponai_ApplyWeaponSwitch(&record->weapon, &record->weapon.behavior);
    Player_UpdatePlayerCamera(actor, actor);
    if (((void *)(record->message)) != 0) {
        Cinema_UpdateSequenceTrack(((void *)(record->message)));
    }
    part[0]->scale.x = (((InitView *)(part[0]->definition)))->x;
    part[0]->scale.y = (((InitView *)(part[0]->definition)))->y;
    part[0]->scale.z = (((InitView *)(part[0]->definition)))->z;
    view = ((InitView *)(part[0]->definition));
    view->flags &= ~4;
}

#define FIELD(type, base, off) (*(type *)((char *)(base) + (off)))
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])
extern void *g_currentStagePreset;
extern char g_roundStartModeSpecificDialogTable[], g_playerMenuDialogTable[], g_roundStartDefaultDialogTable[];
struct RespawnPlayer;
extern s32 Control_IsSnapshotActive(void);
extern void *Pools_RecycleModel(void *);
extern void TeamSelect_ResetWeaponWheel(void *);
extern void TeamSelect_ResetTeamWheel(void *);
extern int Player_GetLevelProgress(void *, s32);
extern void Player_ResetPlayerWeapons(struct RespawnPlayer *);
extern void Player_ResetRespawnedPlayer(struct RespawnPlayer *);
extern void Menu_OpenDialog(void *, void *, intptr_t, intptr_t, intptr_t);
/* Resets a player/actor record for a new run: marks it active, stores the character, picks up the HUD
 * object, clears the per-slot counters and weapon tables, selects the start mode from the multiplayer setting
 * and zeroes the per-player entries of the two global tables. */
typedef struct PlayerRoundStats {
    s16 totals[6];
    s16 counts[4][8];
} PlayerRoundStats;




#include "COMMON/PROFILE_FIELDS.H"
#define g_gameControllerMode (*((u8 *)(SettingsStorage() + 0xd)))
 /* MIXED Player_ResetPlayerForRound */
void Player_ResetPlayerForRound(void *actor, s32 character) {
    s32 i;
    unsigned long counterAddress;
    unsigned long counterAddress2;
    s32 openFlag = 0;
    char *globals;
    Control_IsSnapshotActive();
    ((Shared_ActorView *)actor)->actorState = 1;
    ((Shared_ActorView *)actor)->state = character;
    if (((Shared_ActorView *)actor)->remote == 0) {
        ((Shared_ActorView *)actor)->message = Pools_RecycleModel(g_gameSession.players);
#line 207
        if (g_attractTimeoutEnabled != 0) { /* g_frontendScreenStatus + 6340 */
            ((Shared_ActorView *)actor)->remote = 1;
        }
    } else {
        ((Shared_ActorView *)actor)->message = 0;
    }
    TeamSelect_ResetWeaponWheel(((Shared_ActorView *)actor)->strokes.records);
    TeamSelect_ResetTeamWheel(((Shared_ActorView *)actor)->strokes.records + 916);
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
    ((Shared_ActorView *)actor)->fraction = 0;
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
    if (g_gameSettings.local != 0) {
        if (g_gameControllerMode == 1 && ((Shared_ActorView *)actor)->remote == 0) {
            u32 value = Player_GetLevelProgress(g_localPlayerProfiles + ((Shared_ActorView *)actor)->mode * sizeof(Profile), FIELD(s8, ((Shared_ActorView *)actor)->controls, 128));
#line 249
            FIELD(s32, actor, 4924) = ((value & 0xFF) >> 1) + 1;
        }
        if (g_gameControllerMode == 4 && ((Shared_ActorView *)actor)->remote == 0 && ((void *)(g_currentStagePreset)) != 0) {
            FIELD(s32, actor, 4924) = FIELD(u8, ((void *)(g_currentStagePreset)), 40);
        }
        ((Shared_ActorView *)actor)->lives = 1;
    } else {
        ((Shared_ActorView *)actor)->lives = 3;
    }
    ((Shared_ActorView *)actor)->special = 0;
    Player_ResetPlayerWeapons((struct RespawnPlayer *)actor);
    FIELD(s32, actor, 1648) = 0;
    FIELD(s32, actor, 1652) = 0;
    ((Shared_ActorView *)actor)->effectId = -1;
    FIELD(s32, actor, 2160) = -1;
    for (i = 0; i < 8; i++) {
        ((PlayerRoundStats *)((Shared_ActorView *)actor)->controls)->counts[2][i] = 0;
        ((PlayerRoundStats *)((Shared_ActorView *)actor)->controls)->counts[3][i] = 0;
        ((PlayerRoundStats *)((Shared_ActorView *)actor)->controls)->counts[0][i] = 0;
        ((PlayerRoundStats *)((Shared_ActorView *)actor)->controls)->counts[1][i] = 0;
    }
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 0) = 0;
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 2) = 0;
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 4) = 0;
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 6) = 0;
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 10) = 0;
    FIELD(s16, ((Shared_ActorView *)actor)->controls, 8) = 0;
    FIELD(u8, ((Shared_ActorView *)actor)->controls, 141) = 0;
    FIELD(u8, ((Shared_ActorView *)actor)->controls, 142) = 0;
    FIELD(u8, ((Shared_ActorView *)actor)->controls, 143) = 0;
    FIELD(u8, ((Shared_ActorView *)actor)->controls, 144) = 0;
#line 280
    ((Shared_ActorView *)actor)->trackEventBits = 0;
    FIELD(s32, ((Shared_ActorView *)actor)->pad63C, 0) = 1;
    FIELD(s32, ((Shared_ActorView *)actor)->pad63C, 4) = 0;
    ((Shared_ActorView *)actor)->reservedWord868 = 1;
    Player_ResetRespawnedPlayer((struct RespawnPlayer *)actor);
    globals = (char *)&g_gameSettings;
    if (FIELD(u8, globals, 29) != 0) {
        FIELD(s32, actor, 5096) = 0;
    }
    if (openFlag != 0) {
        char *table;
        if (FIELD(u8, globals, 29) != 0) {
            FIELD(u8, ((Shared_ActorView *)actor)->controls, 128) = 0;
#line 293
            ((Shared_ActorView *)actor)->state = 0;
            FIELD(s32, actor, 2140) = 1;
            table = g_roundStartModeSpecificDialogTable;
            if (FIELD(s32, globals, 1532) == 0) {
                table = g_playerMenuDialogTable;
            }
        } else {
            table = g_roundStartDefaultDialogTable;
        }
        Menu_OpenDialog((char *)&((GameplayCamera *)((Shared_ActorView *)actor)->message)->messageList, table, ((intptr_t)(actor)), (intptr_t)((Shared_ActorView *)actor)->controller, ((Shared_ActorView *)actor)->mode);
#line 303
    }
    g_playerHitCounts[((Shared_ActorView *)actor)->mode] = 0;
    g_playerCountedShots[((Shared_ActorView *)actor)->mode] = 0;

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
        if (FIELD(u8, ((Shared_ActorView *)actor)->controls, 145) == 0 && FIELD(u8, session, 13) == 1) {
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
    Control_SetProfileMode(((Shared_ActorView *)actor)->controller, 1);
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
    (*(f32 *)((Shared_ActorView *)actor)->hudMovers[9].pad34) = 255.0f;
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
    ((Shared_ActorView *)actor)->hudMovers[12].handle = ((Shared_ActorView *)actor)->health;
    if (((Shared_ActorView *)actor)->message != 0) {
        *(HudQuad *)(&((Shared_ActorView *)actor)->cameraOrientation) = *(HudQuad *)(&((GameplayCamera *)((Shared_ActorView *)actor)->message)->orientation);
    }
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
        ((Shared_ActorView *)actor)->spawn = g_activeActorKind;
    }
    FIELD(s32, actor, 4648) = 0;
    FIELD(s32, actor, 4644) = 0;
    Cinema_ClearPlaybackFlag();
    if (((Shared_ActorView *)actor)->modelId != 0) {
        Link_DispatchObjectLinks(((Shared_ActorView *)actor)->modelId, 1, actor);
    }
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
    void *carried;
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



static inline int isOnline(void) {
    return g_gameSettings.local;
}
extern unsigned int g_gameLoopFrameCount;


extern void Playerai_ClearDamageTimers(struct RespawnPlayer *);
extern void Control_SetProfileMode(void *, int);
extern void Playerai_InitializePlayerHealth(struct RespawnPlayer *);
extern int IsModeThirteen(void);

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
    ((Shared_ActorView *)player)->reserve = g_respawnPlayerInitialFade;
    Control_SetProfileMode(((void *)(((Shared_ActorView *)player)->controller)), 1);
    if (g_gameSettings.local != 0) {
        Playerai_InitializePlayerHealth(player);
    } else {
        if (((Shared_ActorView *)player)->remote == 0) {
            ((Shared_ActorView *)player)->health = g_characterHealthBonuses[((Shared_ActorView *)player)->mode].value + 25600;
        } else {
            ((Shared_ActorView *)player)->health = 25600;
        }
        player->maxHealth = ((Shared_ActorView *)player)->health;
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
    if (IsModeThirteen() != 0 && g_gameSettings.local == 0 && g_gameLoopFrameCount > 10 && ((Shared_ActorView *)player)->lives < 11) {
        G_SoundFlat(g_playerStateDialogGroups[((Shared_ActorView *)player)->lives]);
    }
    if (isOnline()) {
        Player_ResetPlayerWeapons(player);
    }
    player->reservedWordA = 0;
    player->movementBlocked = 0;
    player->sequenceRunEndActive = 0;
    if (((Shared_ActorView *)player)->remote != 0) {
        Nav_ResetPlayerState(((void *)(((Shared_ActorView *)player)->owner)));
    }
    for (i = 1; i < 22; i++) {
        if (((Shared_ActorView *)player)->actions[i].category == 3 || ((Shared_ActorView *)player)->actions[i].category == 7) {
            ((Shared_ActorView *)player)->actions[i].kind = 0;
            ((Shared_ActorView *)player)->actions[i].category = -1;
        }
    }
    carried = ((LevelActor *)(player->carried));
    if (carried != 0) {
        releaseState(carried, &carried->behaviorFlags);
        carried->flags &= ~0x2000;
        carried->flags &= ~0x100;
        Animpool_ReleaseSceneEffect(((LevelActor *)(player->carried)));
        ((player->carried) = (0));
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

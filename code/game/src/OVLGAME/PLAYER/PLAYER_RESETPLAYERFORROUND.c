#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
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

#include <string.h>

enum {
    SCOREBOARD_SEATS = 8, /* g_playerHitCounts */
    LOCAL_PROFILES = 4,   /* g_localPlayerProfiles */
    DIALOG_GROUPS = 8     /* g_playerStateDialogGroups */
};

static inline int hasLocalProfile(const SharedPlayer *player) {
    return (u32)player->playerIndex < LOCAL_PROFILES;
}

extern f32 g_respawnPlayerInitialPartScale;
/* ROM offsets of the actor part tables: each version names its own copies. */
#if defined(VERSION_US_REV1)
extern void Gobjinst_BuildActorTransform(struct LevelActor *levelActor, struct Dest *behavior);

extern void Playerai_ApplyRangedPitchToMatrix(float (*boneMatrix)[4], struct Shared_PoseContext *poseEvent);

extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);

extern void Playerai_ApplyLinkedProjectileStatus(struct LevelActor *levelActor, struct Dest *behavior, void *contact);

extern void Player_DrawPlayerBodyAndWeapon(struct LevelActor *levelActor,
                                           struct Dest *behavior,
                                           struct ActorRenderSettings *settings);

extern void Player_BuildWeaponHandTransform(struct LevelActor *levelActor, struct Dest *behavior);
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
extern void Gobjinst_InitializePlacedActor(void *, void *, void *, s32);
extern void Actor_RequestActorState(void *, void *, s32);
extern void Weaponai_ApplyWeaponSwitch(void *, void *);
extern void Player_UpdatePlayerCamera(void *, void *);
#include "MENU/INITVIEW.H"
#include "ACHIEVE/ACHIEVE.H"
/* Initialises an actor and its embedded part at 0x2E8: sets the shared table pointers and flag bits (one flag
 * depends on g_gameSettings.local), runs the part setup calls, then copies the view's position into the actor. */
void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *rec, void *mode, s32 index) {
    char *actor = (char *)player;
    SharedPlayer *record = (SharedPlayer *)player;
    LevelActor *part[2] = { (LevelActor *)player, &record->weapon };
    u32 flags;
    InitView *view;
    ((part[0]->behavior.animation) = (actor));
    Gobjinst_InitializePlacedActor(actor, rec, mode, 0);
#line 113
    ((part[0]->behavior.animation) = (actor));
    flags = (u32)part[0]->flags | 0x100000U | 0x10000U | 0x1000000U | 0x2000000U;
    part[0]->flags = (s32)flags;
    if (g_gameSettings.local == 0) {
        part[0]->flags = (s32)(flags | 0x10000000U);
    }
    ((part[0]->behavior.callback11C) = (ACTORPART_T28C));
    ((part[0]->behavior.updateAngle) = (ACTORPART_T290));
    ((part[0]->behavior.hit) = (ACTORPART_T280));
    ((part[0]->behavior.updateStatus) = (ACTORPART_T288));
    if (g_gameSettings.local != 0) {
        ((part[0]->behavior.draw) = (ACTORPART_ACTION));
    }
    ((part[1]->behavior.animation) = (actor));
    Gobjinst_InitializePlacedActor(&record->weapon, rec, mode, 0);
#line 131
    ((part[1]->behavior.callback11C) = (ACTORPART_PART1_T28C));
    part[1]->behavior.old_state = -1;
    part[1]->flags = (s32)((u32)part[1]->flags | 0x200000U);
    part[1]->scale.x = g_respawnPlayerInitialPartScale;
    part[1]->scale.y = g_respawnPlayerInitialPartScale;
    part[1]->scale.z = g_respawnPlayerInitialPartScale;
    ((part[1]->behavior.animation) = (actor));
    ((part[1]->behavior.hit) = (ACTORPART_T280));
    ((part[1]->behavior.updateStatus) = (ACTORPART_T288));
    record->selectedWeapon = -1;
    part[1]->flags = (s32)((u32)part[1]->flags & ~0x10000U);
    Actor_RequestActorState(&record->weapon, &record->weapon.behavior, 0);
    Weaponai_ApplyWeaponSwitch(&record->weapon, &record->weapon.behavior);
    Player_UpdatePlayerCamera(actor, actor);
    if (((void *)(record->view)) != 0) {
        Cinema_UpdateSequenceTrack(((void *)(record->view)));
    }
    part[0]->scale.x = (((InitView *)(part[0]->definition)))->x;
    part[0]->scale.y = (((InitView *)(part[0]->definition)))->y;
    part[0]->scale.z = (((InitView *)(part[0]->definition)))->z;
    view = ((InitView *)(part[0]->definition));
    view->flags = (s32)((u32)view->flags & ~4U);
}

#define FIELD(type, base, off) (*(type *)((char *)(base) + (off)))
#include "COMMON/LONE/g_currentStagePreset.H"
extern s32 Control_IsSnapshotActive(void);
extern void *Pools_RecycleModel(void *);
extern void TeamSelect_ResetWeaponWheel(void *);
extern void TeamSelect_ResetTeamWheel(void *);
extern int Player_GetLevelProgress(void *, s32);
extern void Player_ResetPlayerWeapons(SharedPlayer *);
extern void Player_ResetRespawnedPlayer(SharedPlayer *);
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
    Control_IsSnapshotActive();
    ((SharedPlayer *)actor)->controlKind = 1;
    ((SharedPlayer *)actor)->slot = character;
    if (((SharedPlayer *)actor)->computerControlled == 0) {
        ((SharedPlayer *)actor)->view = Pools_RecycleModel(g_gameSession.players);
#line 207
        if (g_gameSettings.counters.transitionActive != 0) {
            ((SharedPlayer *)actor)->computerControlled = 1;
        }
    } else if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->watched != 0) {
        ((SharedPlayer *)actor)->view = Pools_RecycleModel(g_gameSession.players);
    } else {
        ((SharedPlayer *)actor)->view = 0;
    }
    TeamSelect_ResetWeaponWheel(&((SharedPlayer *)actor)->weaponWheel);
    TeamSelect_ResetTeamWheel(&((SharedPlayer *)actor)->teamWheel);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    for (i = 1; i < 22; i++) {
        ((SharedPlayer *)actor)->slots[i].kind = 0;
        ((SharedPlayer *)actor)->slots[i].category = -1;
    }
    ((SharedPlayer *)actor)->slots[0].kind = 1;
    ((SharedPlayer *)actor)->slots[0].category = 0;
    ((SharedPlayer *)actor)->slots[3].category = 2;
    ((SharedPlayer *)actor)->slots[4].kind = 1;
    ((SharedPlayer *)actor)->slots[4].category = 1;
    ((SharedPlayer *)actor)->slots[3].kind = 1;
    ((SharedPlayer *)actor)->slots[10].kind = 1;
    ((SharedPlayer *)actor)->slots[2].kind = 1;
    ((SharedPlayer *)actor)->slots[10].category = 4;
    ((SharedPlayer *)actor)->slots[2].category = 5;
    ((SharedPlayer *)actor)->slots[14].kind = 1;
    ((SharedPlayer *)actor)->slots[14].category = 6;
#endif
    ((SharedPlayer *)actor)->fraction = 0;
    /* The first six bytes of both event counter sets start the round at zero. */
    memset((u8 *)actor + offsetof(SharedPlayer, eventCounters[0]), 0, 6);
    memset((u8 *)actor + offsetof(SharedPlayer, eventCounters[1]), 0, 6);
    if (g_gameSettings.local != 0) {
        if (g_gameControllerMode == 1 && ((SharedPlayer *)actor)->computerControlled == 0 && hasLocalProfile((SharedPlayer *)actor)) {
            const u32 value = (u32)Player_GetLevelProgress(&g_localPlayerProfiles[((SharedPlayer *)actor)->playerIndex], ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->character);
#line 249
            ((SharedPlayer *)actor)->laps = (s32)((value & 0xFFU) >> 1U) + 1;
        }
        if (g_gameControllerMode == 4 && ((SharedPlayer *)actor)->computerControlled == 0 && g_currentStagePreset != 0) {
            ((SharedPlayer *)actor)->laps = g_currentStagePreset->lives;
        }
        ((SharedPlayer *)actor)->runType = 1;
    } else {
        ((SharedPlayer *)actor)->runType = 3;
    }
    ((SharedPlayer *)actor)->roundResetWordB = 0;
    Player_ResetPlayerWeapons((SharedPlayer *)actor);
    ((SharedPlayer *)actor)->shield = 0;
    ((SharedPlayer *)actor)->secondEffectTime = 0;
    ((SharedPlayer *)actor)->animationId = -1;
    ((SharedPlayer *)actor)->previousAnimationId = -1;
    for (i = 0; i < 8; i++) {
        ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->counts[2][i] = 0;
        ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->counts[3][i] = 0;
        ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->counts[0][i] = 0;
        ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->counts[1][i] = 0;
    }
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[0] = 0;
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[1] = 0;
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[2] = 0;
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[3] = 0;
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[5] = 0;
    ((PlayerRoundStats *)((SharedPlayer *)actor)->record)->totals[4] = 0;
    FIELD(u8, ((SharedPlayer *)actor)->record, 141) = 0;
    FIELD(u8, ((SharedPlayer *)actor)->record, 142) = 0;
    ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->fragTagEnabled = 0;
    ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->assigned = 0;
#line 280
    ((SharedPlayer *)actor)->trackEventBits = 0;
    Player_ResetRespawnedPlayer((SharedPlayer *)actor);
    if (g_gameSettings.local != 0) {
        ((SharedPlayer *)actor)->messageNext = 0;
    }
    /* A bot's index comes from its settings record and may name no scoreboard seat. */
    if ((u32)((SharedPlayer *)actor)->playerIndex < SCOREBOARD_SEATS) {
        g_playerHitCounts[((SharedPlayer *)actor)->playerIndex] = 0;
        g_playerCountedShots[((SharedPlayer *)actor)->playerIndex] = 0;
    }

}

#ifndef FIELD
#define FIELD(type, base, off) (*(type *)((char *)(base) + (off)))
#endif
extern char g_hudStatusWidgetMoverScriptOne[], g_hudStatusWidgetMoverScriptTwo[], g_hudStatusWidgetMoverScriptThree[], g_hudStatusWidgetMoverScriptFour[], g_hudLivesInitialMoverScript[];
extern char k_PlaceplayerlightEncodedWords[], g_hudScoreInitialMoverScript[], g_hudCountInitialMoverScript[], g_hudSquadInitialMoverScript[];
extern void Playerai_LoadActorModel(void *actor);
extern void Playerai_UpdateCharacterModel(void *);
extern void OnScreen_InitMover(void *, short, short);
extern void Link_DispatchObjectLinks(void *, s32, void *);
/* Prepares an actor's per-run HUD state: runs the mode-specific setup when the session byte is set, resets
 * the record at 0x878 to its defaults, lays out the nine on-screen widgets at 0xE2C..0x10C0 (position, then
 * their string tables), the two score fields and the 0x10FC panel, and copies the parent's four-word block. */
typedef struct { s32 a, b, c, d; } HudQuad;
void Player_InitActorHudState(SharedPlayer *actor) {
    char *widget;
    s32 enabled;
    if (g_gameSettings.local != 0) {
        Playerai_LoadActorModel(actor);
        Playerai_UpdateCharacterModel(actor);
        if (FIELD(u8, ((SharedPlayer *)actor)->record, 145) == 0 && g_gameSettings.controllerMode == 1) {
#line 323
            Achieve_ApplyProfileWeaponUnlocks(actor);
        }
    }
    actor->weaponWheel.m_Rot = 0.0f;
    actor->effect.matrices[0][1] = 0.0f;
    actor->weaponWheel.m_Dir = 0;
    /* The first matrix word holds the integer -1, not a float. */
    memset(&actor->effect.matrices[0][0], 0xFF, sizeof(actor->effect.matrices[0][0]));
    actor->effect.model = -1;
    actor->weaponWheel.m_Mode = 0;
    actor->effect.position.y = 0.0f;
    actor->effect.state = 0;
    actor->weaponWheel.m_Time = 437.5f;
    actor->weaponWheel.m_Alpha = (-675.0f);
    actor->effect.pitch = 0.25f;
    actor->effect.yaw = 0.1875f;
    actor->effect.position.x = 0.25f;
    actor->effect.position.z = 1.5707965f;
    Control_SetProfileMode(((SharedPlayer *)actor)->controller, 1);
#line 340
    actor->powerupCountdown = 0;
    actor->effectLights[0] = 0;
    actor->effectLights[1] = 0;
    actor->effectLights[2] = 0;
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[0];
    OnScreen_InitMover(widget, 120, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptOne);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[1];
    OnScreen_InitMover(widget, 190, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptTwo);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[2];
    OnScreen_InitMover(widget, 260, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptThree);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[3];
    OnScreen_InitMover(widget, 28, 96);
    OnScreen_StartMoverScript(widget, g_hudStatusWidgetMoverScriptFour);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[4];
    OnScreen_InitMover(widget, -64, 16);
    OnScreen_StartMoverScript(widget, g_hudLivesInitialMoverScript);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[5];
    OnScreen_InitMover(widget, 40, 16);
    OnScreen_StartMoverScript(widget, k_PlaceplayerlightEncodedWords);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[9];
    OnScreen_InitMover(widget, -82, 16);
    OnScreen_StartMoverScript(widget, g_hudScoreInitialMoverScript);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[10];
    ((SharedPlayer *)actor)->hudMovers[9].fade = 255.0f;
    OnScreen_InitMover(widget, -82, 68);
    OnScreen_StartMoverScript(widget, g_hudCountInitialMoverScript);
    widget = (char *)&((SharedPlayer *)actor)->hudMovers[11];
    OnScreen_InitMover(widget, -82, 68);
    OnScreen_StartMoverScript(widget, g_hudSquadInitialMoverScript);
    OnScreen_InitMover((char *)&((SharedPlayer *)actor)->hudMovers[7], 24, (s16)((u16)g_hudReferenceViewportHeight + 96));
    OnScreen_InitMover((char *)&((SharedPlayer *)actor)->hudMovers[8], 24, (s16)((u16)g_hudReferenceViewportHeight + 96));
    OnScreen_InitMover((char *)&((SharedPlayer *)actor)->hudMovers[12], 100, 100);
    actor->soundTime = 0;
    actor->targetTimer = 0;
    ((SharedPlayer *)actor)->hudMovers[12].handle = ((SharedPlayer *)actor)->health;
    if (((SharedPlayer *)actor)->view != 0) {
        *(HudQuad *)(&((SharedPlayer *)actor)->cameraOrientation) = *(HudQuad *)(&((GameplayCamera *)((SharedPlayer *)actor)->view)->orientation);
    }
#line 387
    Playerai_InitializeMovementAndAim(actor);
    enabled = 0;
    if (Cinema_IsSequenceActive() == 0) {
        enabled = g_world.selectionValues[0] != 999;
    }
    if (g_world.visibilityEnabled != 0) {
        enabled = 1;
    }
    if (enabled != 0) {
        ((SharedPlayer *)actor)->currentItem = g_world.selectionValues[0];
    }
    actor->projectiles[1] = 0;
    actor->projectiles[0] = 0;
    Cinema_ClearPlaybackFlag();
    if (((SharedPlayer *)actor)->actor.model != 0) {
        Link_DispatchObjectLinks(((SharedPlayer *)actor)->actor.model, 1, actor);
    }
#line 404
    Cinema_SetPlaybackFlag();
}

/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */
#include "TYPES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
/** Reset a player for a new life: restore health, clear status timers and effects, and drop any carried object. */





static inline int isOnline(void) {
    return g_gameSettings.local;
}
extern unsigned int g_gameLoopFrameCount;


extern void Playerai_ClearDamageTimers(SharedPlayer *);
extern void Control_SetProfileMode(void *, int);
extern void Playerai_InitializePlayerHealth(SharedPlayer *);
extern int IsModeThirteen(void);

extern void Player_ResetPlayerWeapons(SharedPlayer *);
extern void Nav_ResetPlayerState(void *);
extern void Barrel_StopActorLoopingSound(LevelActor *, s32 *);
extern void Animpool_ReleaseSceneEffect(LevelActor *);
static inline void releaseState(LevelActor *carried, s32 *state) {
    if (state != 0) {
        Barrel_StopActorLoopingSound(carried, state);
        *state = (s32)((u32)*state | 0x20U);
    }
}

void Player_ResetRespawnedPlayer(SharedPlayer *player) {
    int i;
    LevelActor *carried;

    Playerai_ClearDamageTimers(player);
    player->actor.motionState = 0;
    player->reserve = g_respawnPlayerInitialFade;
    Control_SetProfileMode(((void *)(player->controller)), 1);
    if (g_gameSettings.local != 0) {
        Playerai_InitializePlayerHealth(player);
    } else {
        if (player->computerControlled == 0 && hasLocalProfile(player)) {
            player->health = g_localPlayerProfiles[player->playerIndex].progress + 25600;
        } else {
            player->health = 25600;
        }
        player->actor.behavior.health = player->health;
    }
    player->shield = g_respawnPlayerInitialBob;
    Playerai_InitializeMovementAndAim(player);
    player->jumpCooldown = 0;
    player->zoom = 0;
    player->parent = 0;
    player->marker = 0;
    player->glowDuration = 0;
    player->pendingTime = 0;
    player->held = 0;
    player->toggleState = 0;
    if (IsModeThirteen() != 0 && g_gameSettings.local == 0 && g_gameLoopFrameCount > 10 && (u32)player->runType < DIALOG_GROUPS) {
        G_SoundFlat(g_playerStateDialogGroups[player->runType]);
    }
    if (isOnline()) {
        Player_ResetPlayerWeapons(player);
    }
    player->locked = 0;
    player->frozen = 0;
    player->roundResetWordB = 0;
    if (player->computerControlled != 0) {
        Nav_ResetPlayerState(((void *)(player->aiController)));
    }
    for (i = 1; i < 22; i++) {
        if (player->slots[i].category == 3 || player->slots[i].category == 7) {
            player->slots[i].kind = 0;
            player->slots[i].category = -1;
        }
    }
    carried = ((LevelActor *)(player->attachedEffect));
    if (carried != 0) {
        releaseState(carried, &carried->behavior.flags);
        carried->flags = (s32)((u32)carried->flags & ~(0x2000U | 0x100U));
        Animpool_ReleaseSceneEffect(((LevelActor *)(player->attachedEffect)));
        player->attachedEffect = 0;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

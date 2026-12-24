#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "include_asm.h"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJRECV5.H"
#include "TYPES.H"

/* Runs a player's hold on a carried object: while the player has a view at 0x5DC, one frame in five
   on average it tints the view through Gsky_StartFade_PlayeraiInitializeplayerhealth with a random alpha below 7.5 and plays effect
   g_frontendScreenStatus at the view's position; the hold time at 0x1D4 counts down by the frame time g_frameElapsedTime,
   and once it runs out or the hold flag at 0x5E4 is clear the player drops flag 0x800000, is released
   through Player_SetPlayerState, and lets go of the object at 0x13D8 through Barrel_FillDamagePacket_PlayeraiInitializeplayerhealth (flags 0x30200 when
   the object is a carried actor with option 0x200, 0x4600 otherwise) before forgetting it and applying
   the result through Playerai_ApplyDamagePacket. */









#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "DATA/WEAPON_CALLBACKS/PLAYERAI_INITIALIZEPLAYERHEALTH.H"

/* The callee takes the position as a CVector3, in XMM registers. The Triple holds the same three words. */
extern void Gsky_StartEmitter(char *, f32, f32, f32, f32, s32, CVector3);
#define Gsky_StartEmitter(obj, ax, ay, az, scale, value, pos) \
    Gsky_StartEmitter(obj, ax, ay, az, scale, value, *(CVector3 *)&(pos))
#line 36
extern void Barrel_FillDamagePacket(Slot *, SharedPlayer *, s32, f32, s32, void *);
extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);

void Playerai_UpdateHazardDamage(SharedPlayer *player, struct LevelActor *unusedBodyActor) {
    Slot hit;
    GameplayCamera *view;
    SharedPlayer *owner;
    f32 alpha;
    s32 level;

    if (((uintptr_t)(player->view))!= 0 && 80.0f < Graphu64_RandomFloat(100.0f)) {
#line 47
        view = ((GameplayCamera *)(player->view));
#line 48
        alpha = Graphu64_RandomFloat(7.5f);
        level = (u32) alpha;
        Gsky_StartFade(view, 0xFF, 0xFF, 0, 0, (u8) level, 3, 7);
        Gsky_StartEmitter((char *)g_gameSession.players, 0.0f, 204.79999f, 0.0f, 512.0f, 0, view->position);
    }
    player->actor.behavior.cueTimer -= g_frameElapsedTime;
    if (player->actor.behavior.cueTimer <= 0.0f || player->health == 0) {
        owner = 0;
        if (((SharedPlayer *)(player->held))->actor.kind == 1 && (((SharedPlayer *)(player->held))->actor.flags & 0x300000)) {
#line 57
            owner = ((SharedPlayer *)(player->held));
#line 58
        }
        player->actor.flags &= ~0x800000;
        Player_SetPlayerState(player, player, 2);
        if (owner->fxFlags & 0x200) {
            Barrel_FillDamagePacket(&hit, ((SharedPlayer *)(player->held)), 0x30200, 25.599998f, 128, 0);
#line 63
        } else {
            Barrel_FillDamagePacket(&hit, ((SharedPlayer *)(player->held)), 17920, 25.599998f, 128, 0);
#line 65
        }
        ((player->held) = (void *)(0));
#line 67
        Playerai_ApplyDamagePacket(player, &player->actor.behavior, &hit);
    }
}









extern void Player_UpdateViewAngles(void *, void *, void *);
extern CQuatern Playerai_ComputeAimRotation(void *, void **, Shared_Quad *);
extern f32 Graphu64_GetPointDistance(f32 *, f32 *);
extern s32 CCollision_SweepPoint(void *, CVector3, CVector3, void *);
extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *);











void Playerai_UpdateTargetFacing(struct SharedPlayer *player, struct LevelActor *body) {
    CQuatern aimRotation;
    Shared_Quad aimWords;
    CVector3 toTarget;
    void *aimTarget;
    f32 targetAngle;
    f32 *position;
    f32 comparisonAngle;

    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters);
    if (((SharedPlayer *)player)->marker != 0) {
        aimRotation = Playerai_ComputeAimRotation(player, &aimTarget, &aimWords);
        if (aimTarget != 0) {
            position = &((SharedPlayer *)player)->actor.position0.x;
            if (!(g_playerTargetFacingDistanceLimits[1] < Graphu64_GetPointDistance(position, &((SharedPlayer *)aimTarget)->actor.position0.x))) {
                if (CCollision_SweepPoint(player, ((SharedPlayer *)player)->actor.position0,
                                     ((SharedPlayer *)aimTarget)->actor.position0,
                                     &g_particleCollisionProbeResult) == 0 ||
                    ((CollisionResult *)(g_collisionCurrentActor))->actor == aimTarget) {
                    Graphu64_SubtractVectors(&toTarget, &((SharedPlayer *)aimTarget)->actor.position0, (CVector3 *)position);
                    targetAngle = Graphu64_GetHorizontalAngle(&toTarget);
                    Graphu64_WrapPeriodicValue(&targetAngle);
                    Graphu64_WrapPeriodicValue(&((LevelActor *)body)->yaw);
                    comparisonAngle = ((LevelActor *)body)->yaw;
                    if (g_playerTargetFacingPositiveWrapThreshold < comparisonAngle) {
                        if (targetAngle < g_playerTargetFacingNegativeWrapThreshold) {
                            targetAngle += g_playerTargetFacingYawPeriod;
                        } else {
                            goto positive;
                        }
                    } else {
positive:
                        comparisonAngle = targetAngle;
                        if (g_playerTargetFacingTurnThreshold < comparisonAngle &&
                            ((LevelActor *)body)->yaw < g_playerTargetFacingBodyYawThreshold) {
                            ((LevelActor *)body)->yaw =
                                ((LevelActor *)body)->yaw + g_playerTargetFacingBodyYawPeriod;
                        }
                    }
                    Graphu64_EaseValueToward(&((LevelActor *)body)->yaw, targetAngle, g_playerTargetFacingEaseRate);
                }
            }
        }
    }
}

#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"

typedef struct { u8 pad0[0x18]; s32 health; u8 pad1C[0xE0]; f32 x, y, z; } ActorTemplate;
_Static_assert(sizeof(ActorTemplate) == 264, "pack record");
struct Shared_World;
extern void *Scene_FindActorDefinition(struct Shared_World *, s32, s32);

/* m_bFragTagOn and enabled of g_gameSettings.counters are game option words, read through an option view. */
typedef struct { s32 enabled; } GameOption;
static inline s32 optionEnabled(GameOption *option) {
    return option->enabled;
}
static inline ActorTemplate *findModel(s32 kind, s32 id) {
    return Scene_FindActorDefinition(&g_world, kind, id);
}
static inline s32 startHealth(SharedPlayer *player) {
    s32 health;
    s8 kind;
    if (optionEnabled((GameOption *)&g_gameSettings.counters.enabled) && ((Shared_PlayerSettingsRecord *)(player->record))->controlMode != 0) {
        kind = ((Shared_PlayerSettingsRecord *)(player->record))->character;
        if (kind == 11) health = 0x19000;
        else if (kind == 12) health = 0x19000;
        else if (kind == 14) health = 76800;
        else if (kind == 13) health = 76800;
        else health = ((ActorTemplate *)(player->actor.definition))->health << 8;
    } else {
        health = ((ActorTemplate *)(player->actor.definition))->health << 8;
    }
    if (g_gameSettings.controllerMode == 1 && player->computerControlled == 0) health += g_localPlayerProfiles[player->playerIndex].progress;
    return health;
}
void Playerai_InitializePlayerHealth(SharedPlayer *player) {
    ActorTemplate *model;
    s32 id;
    id = player->slot;
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled == 1) id = 19;
    model = findModel(11, id);
    if (model == 0) {
        model = findModel(11, -1);
        if (model == 0) model = findModel(-1, -1);
    }
    ((player->actor.definition) = (model));
    player->actor.scale.x = model->x; player->actor.scale.y = model->y; player->actor.scale.z = model->z;
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled != 0) {
        player->health = 2560;
        player->actor.behavior.health = 2560;
        return;
    }
    player->health = startHealth(player);
    player->actor.behavior.health = startHealth(player);
    player->actor.renderPass = 0xFF;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

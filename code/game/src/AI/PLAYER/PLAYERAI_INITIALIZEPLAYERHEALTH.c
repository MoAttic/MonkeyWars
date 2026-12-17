#include "PORT/STORAGE_VIEW.H"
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
#if __SIZEOF_POINTER__ > 4
extern void Barrel_FillDamagePacket(Slot *, Held *, s32, f32, s32, void *);
#else
#if __SIZEOF_POINTER__ > 4
extern void Barrel_FillDamagePacket(Slot *, void *, s32, f32, s32, s32);
#else
extern void Barrel_FillDamagePacket(Slot *, int, s32, float, s32, s32);
#endif
#endif
extern void Playerai_ApplyDamagePacket(SharedPlayer *, char *, Slot *);

void Playerai_UpdateHazardDamage(SharedPlayer *player) {
    Slot hit;
    FadeEmitterView *view;
    Held *owner;
    f32 alpha;
    s32 level;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(player->views5DC.view5DC_2.view)!= 0 && 80.0f < Graphu64_RandomFloat(100.0f)) {
#else
#line 46
    if (player->views5DC.view5DC_2.view != 0 && 80.0f < Graphu64_RandomFloat(100.0f)) {
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
        view = GUEST_GET(player->views5DC.view5DC_2.view, FadeEmitterView *);
#else
#line 47
        view = player->views5DC.view5DC_2.view;
#endif
#line 48
        alpha = Graphu64_RandomFloat(7.5f);
        level = (u32) alpha;
        Gsky_StartFade(view, 0xFF, 0xFF, 0, 0, (u8) level, 3, 7);
        Gsky_StartEmitter(&g_frontendScreenStatus, 0.0f, 204.79999f, 0.0f, 512.0f, 0, view->position);
    }
    player->views1C.view1D4_21.holdTime -= g_frameElapsedTime;
    if (player->views1C.view1D4_21.holdTime <= 0.0f || player->views5E4.view5E4_4.holding == 0) {
        owner = 0;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(player->views13D8.view13D8_1.held, struct Held *)->type == 1 && (GUEST_GET(player->views13D8.view13D8_1.held, struct Held *)->flags & 0x300000)) {
#else
#line 56
        if (player->views13D8.view13D8_1.held->type == 1 && (player->views13D8.view13D8_1.held->flags & 0x300000)) {
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
            owner = GUEST_GET(player->views13D8.view13D8_1.held, Held *);
#else
#line 57
            owner = player->views13D8.view13D8_1.held;
#endif
#line 58
        }
        player->views1C.view100_9.flags &= ~0x800000;
        Player_SetPlayerState(player, player, 2);
        if (owner->options & 0x200) {
#if __SIZEOF_POINTER__ > 4
            Barrel_FillDamagePacket(&hit, GUEST_GET(player->views13D8.view13D8_1.held, Held *), 0x30200, 25.599998f, 128, 0);
#else
#line 62
#if __SIZEOF_POINTER__ > 4
            Barrel_FillDamagePacket(&hit, player->views13D8.view13D8_1.held, 0x30200, 25.599998f, 128, 0);
#else
            Barrel_FillDamagePacket(&hit, GUEST_WORD(int, player->views13D8.view13D8_1.held), 0x30200, 25.599998f, 128, 0);
#endif
#endif
#line 63
        } else {
#if __SIZEOF_POINTER__ > 4
            Barrel_FillDamagePacket(&hit, GUEST_GET(player->views13D8.view13D8_1.held, Held *), 17920, 25.599998f, 128, 0);
#else
#line 64
#if __SIZEOF_POINTER__ > 4
            Barrel_FillDamagePacket(&hit, player->views13D8.view13D8_1.held, 17920, 25.599998f, 128, 0);
#else
            Barrel_FillDamagePacket(&hit, GUEST_WORD(int, player->views13D8.view13D8_1.held), 17920, 25.599998f, 128, 0);
#endif
#endif
#line 65
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(player->views13D8.view13D8_1.held, 0);
#else
#line 66
        player->views13D8.view13D8_1.held = 0;
#endif
#line 67
        Playerai_ApplyDamagePacket(player, player->views1C.view170_16.body, &hit);
    }
}







#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 119
extern GUEST_PTR_FIELD(void *) g_collisionCurrentActor;
#define g_collisionCurrentActor STORAGE_VIEW(g_collisionCurrentActor, void **)
#endif


extern void Player_UpdateViewAngles(void *, void *, void *);
extern CQuatern Playerai_ComputeAimRotation(void *, void **, Shared_Quad *);
extern f32 Graphu64_GetPointDistance(f32 *, f32 *);
extern s32 CCollision_SweepPoint(void *, CVector3, CVector3, void *);
extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *);











void Playerai_UpdateTargetFacing(void *player, void *body) {
    CQuatern aimRotation;
    Shared_Quad aimWords;
    CVector3 toTarget;
    void *aimTarget;
    f32 targetAngle;
    f32 *position;
    f32 comparisonAngle;

    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters);
    if (((Shared_ActorView *)player)->targeting != 0) {
        aimRotation = Playerai_ComputeAimRotation(player, &aimTarget, &aimWords);
        if (aimTarget != 0) {
            position = &((Shared_ActorView *)player)->position.vector.x;
            if (!(g_playerTargetFacingDistanceLimits[1] < Graphu64_GetPointDistance(position, &((Shared_ActorView *)aimTarget)->position.vector.x))) {
                if (CCollision_SweepPoint(player, ((Shared_ActorView *)player)->position.vector,
                                     ((Shared_ActorView *)aimTarget)->position.vector,
                                     &g_particleCollisionProbeResult) == 0 ||
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(*(N64cGuestPtr *)GUEST_GET(g_collisionCurrentActor, void *), void *) == aimTarget) {
#else
#line 120
                    *g_collisionCurrentActor == aimTarget) {
#endif
                    Graphu64_SubtractVectors(&toTarget, &((Shared_ActorView *)aimTarget)->position.vector, (CVector3 *)position);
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

typedef struct { u8 pad0[0x18]; s32 health; u8 pad1C[0xE0]; f32 x, y, z; } ActorTemplate;
typedef struct { u8 pad0[0x80]; s8 kind; u8 pad81[0xE]; u8 special; u8 pad90[4]; u8 boosted; } PlayerInfo;
#if __SIZEOF_POINTER__ > 4
typedef struct {
    u8 pad0[3]; s8 alpha; u8 pad4[0x14]; N64cGuestPtr model;
    u8 pad1C[0x34]; f32 x, y, z; u8 pad5C[0x118]; s32 health;
    u8 pad178[0x45C]; s32 slot; N64cGuestPtr info; s32 pad5DC;
    s32 modelId; s32 maxHealth; u8 pad5E8[0xE68]; s32 bot;
} BonusPlayer;
#else
#line 152
typedef struct {
    u8 pad0[3]; s8 alpha; u8 pad4[0x14]; ActorTemplate *model;
    u8 pad1C[0x34]; f32 x, y, z; u8 pad5C[0x118]; s32 health;
    u8 pad178[0x45C]; s32 slot; PlayerInfo *info; s32 pad5DC;
    s32 modelId; s32 maxHealth; u8 pad5E8[0xE68]; s32 bot;
} BonusPlayer;
#endif
typedef struct { s32 value; u8 pad4[0x18C]; } PlayerBonus;
struct Shared_World;
extern void *Scene_FindActorDefinition(struct Shared_World *, s32, s32);

/* g_resultExitPending and g_selectedProfileHealthOptionEnabled are game option words, read through an option view. */
typedef struct { s32 enabled; } GameOption;
static inline s32 optionEnabled(GameOption *option) {
    return option->enabled;
}
static inline ActorTemplate *findModel(s32 kind, s32 id) {
    return Scene_FindActorDefinition(&g_world, kind, id);
}
static inline s32 startHealth(BonusPlayer *player) {
    s32 health;
    s8 kind;
#if __SIZEOF_POINTER__ > 4
    if (optionEnabled((GameOption *)&g_gameSettings.counters.enabled) && GUEST_GET(player->info, PlayerInfo *)->boosted != 0) {
#else
#line 173
    if (optionEnabled((GameOption *)&g_gameSettings.counters.enabled) && player->info->boosted != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        kind = GUEST_GET(player->info, PlayerInfo *)->kind;
#else
#line 174
        kind = player->info->kind;
#endif
        if (kind == 11) health = 0x19000;
        else if (kind == 12) health = 0x19000;
        else if (kind == 14) health = 76800;
        else if (kind == 13) health = 76800;
#if __SIZEOF_POINTER__ > 4
        else health = GUEST_GET(player->model, ActorTemplate *)->health << 8;
#else
#line 179
        else health = player->model->health << 8;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        health = GUEST_GET(player->model, ActorTemplate *)->health << 8;
#else
#line 181
        health = player->model->health << 8;
#endif
    }
    if (g_gameSettings.controllerMode == 1 && player->bot == 0) health += ((PlayerBonus *)g_characterHealthBonuses)[player->slot].value;
    return health;
}
void Playerai_InitializePlayerHealth(BonusPlayer *player) {
    ActorTemplate *model;
    s32 id;
    id = player->modelId;
#if __SIZEOF_POINTER__ > 4
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && GUEST_GET(player->info, PlayerInfo *)->special == 1) id = 19;
#else
#line 190
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && player->info->special == 1) id = 19;
#endif
    model = findModel(11, id);
    if (model == 0) {
        model = findModel(11, -1);
        if (model == 0) model = findModel(-1, -1);
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(player->model, model);
#else
#line 196
    player->model = model;
#endif
    player->x = model->x; player->y = model->y; player->z = model->z;
#if __SIZEOF_POINTER__ > 4
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && GUEST_GET(player->info, PlayerInfo *)->special != 0) {
#else
#line 198
    if (optionEnabled((GameOption *)&g_gameSettings.counters.m_bFragTagOn) && player->info->special != 0) {
#endif
        player->maxHealth = 2560;
        player->health = 2560;
        return;
    }
    player->maxHealth = startHealth(player);
    player->health = startHealth(player);
    player->alpha = 0xFF;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYERAI_INITIALIZEPLAYERHEALTH_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYERAI_INITIALIZEPLAYERHEALTH_C.H"
#endif
#endif
/* end of guest layout checks */

#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "TYPES.H"
#include "FX/CONTPAD_INITCONTROLLERINPUT.H"
#include "PORT/PLAYER_EYE.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/PLAYER/PLAYERAI_PROBECOLLISIONADJUSTEDPOSITION.H"
extern f32 g_playerMotionResetAndProbeScales[2];





extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);



extern f32 Gobjinst_GetActorHeight(void *);


extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);

void Playerai_ApplyLinkedProjectileStatus(struct LevelActor *actor,
                                          struct Dest *unusedBehavior,
                                          void *projectileEvent) {
    (void)unusedBehavior;
    Playerai_ApplyProjectileStatus(actor->behavior.animation, projectileEvent);
#line 34
}

void Playerai_ResetControllerMotion(void *player) {
    SharedPlayer *object = player;
    void *attributes;
    void *state = object->tuning;
    f32 zero;

    if (object->computerControlled != 0 || object->playerIndex < 0 || object->playerIndex >= IN_PLAYERS) {
        attributes = g_botControllerProfile;
    } else {
        s32 index = object->playerIndex;
        attributes = &g_controllerProfiles[index];
    }
    ContPad_InitControllerInput(state, attributes);
#line 54

    object->movementSpeed = 0;
    object->sideSpeed = 0;
    object->verticalSpeed = 0;
    object->lastVerticalSpeed = 0;
    object->onGround = 1;
    object->forwardBoostSpeed = 0;
    object->boostStrength = 0;
    object->boostCooldown = 0;
    object->jumpDelay = 0;
    object->bobStrength = 0;
    object->bobSpeed = 0;
    object->locked = 0;
    object->frozen = 0;
    object->viewPitch = 0;
    object->state70C = 0;
    object->state710 = 0;
    object->state714 = 0;
    object->pitch = 0;
    object->kickPitch = 0;
    object->strideRoll = 0;
    object->sway[0] = 0;
    object->sway[1] = 0;
    object->sway[2] = 0;
    object->weaponOffset.x = 0;
    object->weaponOffset.y = Playerai_GetObjectOwnerHeight(object);
    object->weaponOffset.z = 0;
    zero = object->weaponOffset.z;
    (&object->velocity)->x = (&object->velocity)->y = (&object->velocity)->z = zero;
    object->velocityScale = g_playerMotionResetAndProbeScales[0];
    object->cameraHeightOffset = zero;
    Player_EyeReset(object);
    object->movementRate = g_playerMotionResetAndProbeScales[0];
    object->movementPosition = object->actor.position0;
    object->previousTargetPosition = object->actor.position0;
}

s32 Playerai_HasWeaponClassType(SharedPlayer *player, s32 weaponId, s32 classType) {
    const WeaponRecordClasses *classes = &Weapon_Info(player, weaponId)->classes;
    const void *entries[3];
    bool ownClasses;

    if (!Player_IsHumanSeat(player)) {
        ownClasses = use_hd_actor_weapon_models(1, g_gameSession.players->active.count) != 0;
    } else {
        ownClasses = g_gameSession.players->active.count == 1;
    }
    for (s32 i = 0; i < 3; i++) {
        entries[i] = classes->computerClasses[i];
    }
    if (ownClasses) {
        entries[0] = classes->weaponClass;
        entries[1] = classes->alternateClass;
        entries[2] = classes->thirdClass;
    }
    for (s32 i = 0; i < 3 && entries[i] != 0; i++) {
        if (((const s16 *)entries[i])[2] == classType) {
            return 1;
        }
    }
    return 0;
#line 129
}

s32 Playerai_ProbeCollisionAdjustedPosition(LevelActor *actor, CVector3 *position) {
    LevelActor saved;
    s32 moved;

    saved = *actor;
    actor->position0.y += Gobjinst_GetActorHeight(actor) * g_playerMotionResetAndProbeScales[1];
    actor->position0.y += actor->eyeHeight;
    Unicol_MoveActorWithCollision(actor, *position, (u32 *)((ActorMotion *)(void *)&g_defaultProbeMotionSettings), g_frameElapsedTime);

    moved = (position->x != actor->position0.x) ||
            (position->y != actor->position0.y) ||
            (position->z != actor->position0.z);
    *position = actor->position0;
    *actor = saved;

    return moved;
}

f32 Playerai_SumActivePlayerDistances(void *roundContext, f32 *position) {
    f32 result;
    SharedPlayer *actorView;

    actorView = (SharedPlayer *)(((CPlayerPool *)roundContext)->m_ActiveList.head);
#line 155
    result = 0.0f;
    if (actorView != 0) {
        do {
            if (((uintptr_t)(actorView->view))!= 0) {
#line 159
                result += Graphu64_GetPointDistance(position, &actorView->actor.position0.x);
            }
            actorView = ((SharedPlayer *)(actorView->next));
#line 162
        } while (actorView != 0);
    }
    return result;
}

/* Returns whether a record in state 3 carries type 0x5E2A or 0x5E5A, or a type in the range 0x7DF to 0x7E3. */

s32 Playerai_IsStateThreeUpperAnimationGroup(struct SharedPlayer *player) {
    s32 type;

    if (player->actionState == 3) {
        type = player->animationId;
        if (type == 24106 || type == 24154) {
            return 1;
        }
    }
    return player->actionState == 3 && player->animationId >= 2015 && player->animationId < 2020;
}

/* Returns whether a record in state 3 carries type 0x5E29 or 0x5E59, or a type in the range 0x7DA to 0x7DE. Adapted from Playerai_IsStateThreeUpperAnimationGroup with the type constants changed. */

s32 Playerai_IsStateThreeLowerAnimationGroup(struct SharedPlayer *player) {
    s32 type;

    if (player->actionState == 3) {
        type = player->animationId;
        if (type == 24105 || type == 24153) {
            return 1;
        }
    }
    return player->actionState == 3 && player->animationId >= 2010 && player->animationId < 2015;
}

int Playerai_IsStateFifteen(struct SharedPlayer *player) {
    return player->actionState == 15;
}

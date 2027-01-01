#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "WEAPONS/PLAYERRECAT1450V1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/SELF.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "RENDER/PLAYERAI_TOGGLEFORCEMARKER.H"
#include "WEAPONS/CHARGE_AND_LINKED_ACTOR_HANDLES.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "WEAPONS/MEASUREDRECAT1D8V2.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "WEAPONS/STARTUP_CUES_AND_SIDE_YAW.H"
#include "COMMON/OBJB.H"
#include "WEAPONS/MEASUREDRECAT1D8V3.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/STATERECAT10.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/MTX.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "WEAPONS/PITCH_TRANSLATION_AND_SPIN_ACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "PORT/IMAGE_PLAY.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/TARGET.H"
#include "AI/WEAPON/WEAPON.H"

extern void Player_ReleaseObjectHandles(void *);
extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);

/* 80231F5C_5.CPP */
void Weapon_SpawnTargetPlayerFireEffect(void *aiTarget, void *unused1, s32 effect) {
    (void)unused1;
    LevelActor *target = aiTarget;
    Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(target->behavior.animation)), effect);
#line 48
}

/** Return the value pointed to by the indexed pointer table entry. */
const char *Weapon_GetIndexedTableValue(int tableIndex) {
    return *((const char **)(g_weaponIndexedValueTable[tableIndex]));
}

s32 Weapon_IsPrimarySwitchGroup(s32 weaponType) {
    if (weaponType < 7) {
        if (weaponType >= 3) {
            return 1;
        }
    }
    return 0;
}

/** Return whether the encoded type belongs to this caller's accepted set. */
s32 Weapon_IsSecondarySwitchGroup(s32 weaponType) {
    switch (weaponType) {
    case 2:
    case 7:
    case 8:
    case 9:
    case 13:
    case 14:
    case 15:
        return 1;
    default:
        return 0;
    }
}

s32 Weapon_IsSpecialSwitchGroup(s32 weaponType) {
    if (weaponType < 13) {
        if (weaponType >= 10) {
            return 1;
        }
    }
    return 0;
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_WORLDFUNC.H"
extern void *g_weaponLockedNoticeTextEu[];
extern void *g_weaponLockedNoticeTextEuX[];
extern s32 Player_GetProfileAchievementFlag(Profile *, s32);
extern s32 Player_GetPlayerIndex(void *, SharedPlayer *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, char *, intptr_t, f32);

s32 Weapon_CheckProfileFirePermission(SharedPlayer *pThis) {
    s32 result;
    Shared_Game *settings;
    if (pThis->jumpCooldown > 0.0f) {
        return 0;
    }
    if (pThis->computerControlled != 0) {
        return 1;
    }
    settings = &g_gameSettings;
    if (settings->controllerMode != 1) {
        return 1;
    }
    result = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[pThis->playerIndex], pThis->selectedWeapon);
    if (result == 0) {
        G_SoundFlat(3405);
        if (pThis->view != 0) {
            s32 player = Player_GetPlayerIndex(&g_gameSession.menu[0], pThis);
            Gsky_PostTargetedScreenMessage(g_gameSession.players, pThis->view,

#if defined(VERSION_EU_X)
                            ((char *)(g_weaponLockedNoticeTextEuX[settings->language])),
#else
                            ((char *)(g_weaponLockedNoticeTextEu[settings->language])),
#endif
                            player, g_weaponPermissionNoticeDuration);
        }
    }
    return result;
}
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)

void Weapon_ApplySwitchAndRequestIdle(void *actor, void *fireState) {
    Weaponai_ApplyWeaponSwitch(actor, fireState);
    Actor_RequestActorState(actor, fireState, 0);
}
#endif

/* 80231F5C_6.CPP */
#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
/** Check whether a human player in mode 1 may select a weapon; when refused play the refusal sound and post a notice. */

extern int Player_GetProfileAchievementFlag(char *, int);
extern int Player_GetPlayerIndex(void *, SharedPlayer *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, float);

int Weapon_CheckSinglePlayerFirePermission(SharedPlayer *player) {
    Shared_Game *rules;
    int result;

    if (player->jumpCooldown > 0.0f) {
        return 0;
    }
    if (player->computerControlled != 0) {
        return 1;
    }
    rules = &g_gameSettings;
    if (rules->controllerMode != 1) {
        return 1;
    }
    result = Player_GetProfileAchievementFlag((char *)&g_localPlayerProfiles[player->playerIndex], player->selectedWeapon);
    if (result == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(player->view))!= 0) {
#line 184
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)), ((void *)(g_weaponLockedNoticeText)),
#line 185
                          Player_GetPlayerIndex(&g_gameSession.menu[0], player), g_weaponPermissionNoticeDuration);
        }
    }
    return result;
}
#endif

/* 80231F5C_7.CPP */
extern void Playerai_StartSecondaryAttachedSound(SharedPlayer *actor, s32 soundId);

void Weapon_InitializeChargeForWeaponFive(struct LevelActor *levelActor, struct Dest *fireState) {
    SharedPlayer *actorView = (SharedPlayer *)levelActor;
    SharedPlayer *weaponOwner;
    s16 idx;

    weaponOwner = ((SharedPlayer *)(((LevelActor *)actorView)->behavior.animation));
#line 200
    idx = weaponOwner->selectedWeapon;
    fireState->chargeReserve = Weapon_Info(weaponOwner, idx)->chargeRate * g_weaponFiveChargeRateScale;
    if ((weaponOwner->selectedWeapon == 5) && (weaponOwner->startupSoundNode == 0)) {
        Playerai_StartSecondaryAttachedSound(weaponOwner, 1130);
    }
}

/* 80231F5C_8.CPP */
extern short Playerai_GetWeaponAmmo(void *actor, int weaponId);

_Static_assert(WEAPON_IMAGE_CYCLE == R_VARIATION_CYCLE, "a weapon that names no image runs through them all");

/** The way the blades of a gun turned in the frame that is built. They play nothing while no update turns them. */
static R_ImagePlay blade_play(const SharedPlayer *player) {
    s32 first;
    if (player->spinFrame < 0 || player->spinBuild != g_gameFrameCounter) {
        return (R_ImagePlay){0};
    }
    /* A round more, so the way over the wrap starts below it. */
    R_ImagePlay play = Image_PlayCounted(player->spinFrame + WEAPON_BLADE_IMAGES, player->spinStep,
                                         Game_TimerShare(player->spinSeconds), &first);
    for (s32 i = 0; i < 3; i++) {
        play.images[i] = (u32)((first + i) % WEAPON_BLADE_IMAGES);
    }
    return play;
}

void Weapon_DrawWeaponLookupModel(struct LevelActor *actorStorage,
                                  Dest *weaponState,
                                  struct ActorRenderSettings *settings) {
    Lookup *lookup = (Lookup *)settings;
    void *actor;
    void *resource;
    s32 one;
    s16 state;

    actor = ((void *)(((LevelActor *)actorStorage)->behavior.animation));
#line 219
    resource = ((void *)(((SharedPlayer *)actor)->view));
    if (resource == 0) {
        return;
    }
    if (g_gameSettings.local != 0 && PlayerOverlay_Covers(&((const GameplayCamera *)resource)->overlay)) {
        return;
    }
    state = ((SharedPlayer *)actor)->selectedWeapon;
    one = 1;
    if ((state == one) && (weaponState->fireEnabled == 0)) {
        return;
    }
    const WeaponOperations *const operations = Weapon_Operations(actor, state);
    if (operations != NULL) {
        operations->drawView(actor, &actorStorage->lighting[g_lightingBufferIndex]);
        return;
    }
    /* Quirk, a gameplay feel one kept: the weapons from 18 up (Cerebral Bore, PFM Mine, Iron Claw, Sentry Turret) show no
     * first person model while their ammunition slot is empty, and with gear 2 they read empty as they have no alternate
     * class (an old legacy quirk, kept). A seat must therefore hold ammunition in the slot the weapon's class names. */
    if ((state >= 18) && (Playerai_GetWeaponAmmo(actor, state) <= 0)) {
        return;
    }
    const R_ImagePlay play = blade_play(actor);
    Geometry_PlaySet(&play);
    Geometry_DrawModelResource(((void **)(lookup->value)),
#line 242
                  ((void *)(((LevelActor *)actorStorage)->animationMatrices)), 1,
#line 243
                  (char *)(char *)&((LevelActor *)actorStorage)->lighting[g_lightingBufferIndex], 0,
                  ((SharedPlayer *)actor)->spinFrame);
    Geometry_PlaySet(NULL);
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void Weapon_ApplySwitchAndRequestIdle(void *actor, void *fireState);
#else
#endif

void Weapon_InitializeFireStateCallbacks(struct LevelActor *actor, struct Dest *fireState) {
    f32 k = g_weaponFireInitialValue;

    fireState->table = &g_weaponFireStateCallbackTable;
#line 255
    ((((Dest *)fireState)->enter) = (&Weaponai_UpdateCallbacksAndTimers));
#line 256
    ((((Dest *)fireState)->draw) = (&Weapon_DrawWeaponLookupModel));
#line 257
    ((Dest *)fireState)->pitch = 0;
    ((Dest *)fireState)->charge = 0;
    ((Dest *)fireState)->chargeReserve = 0;
    ((Dest *)fireState)->fireCounter = 0;
    ((Dest *)fireState)->fireMode = 1;
    ((Dest *)fireState)->initialCharge = k;
    ((LevelActor *)actor)->team = 0;
    ((Dest *)fireState)->chargeLevel = 0;
    ((Dest *)fireState)->fireEnabled = 1;
    ((Dest *)fireState)->triggered = 0;
    ((Dest *)fireState)->alternate = 0;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
Weapon_ApplySwitchAndRequestIdle
#else
Weaponai_InitializeSwitchAndRequestIdle
#endif
(actor, fireState);
}

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType);

s32 Weapon_PickRandomArmedWeapon(void *player) {
    s32 weapon;
    s32 remainingArmedSteps;

    /* A pack weapon stands past the walk of the numbers, which then begins at the first one. */

    weapon = ((SharedPlayer *)player)->selectedWeapon;
    remainingArmedSteps = Graphu64_NextRandom() % 22;
    if (remainingArmedSteps >= 0) {
        do {
            weapon += 1;
            if (weapon >= 16) {
                weapon = 0;
            }
            if (Playerai_PlayerHasAmmoForWeapon(player, weapon) != 0) {
                remainingArmedSteps -= 1;
            }
        } while (remainingArmedSteps >= 0);
    }
    /* the walk counts the Warhammer, whose place a melee weapon of a pack may have */
    return weapon == WEAPON_MELEE_WARHAMMER ? Weapon_Melee(player) : weapon;
}

/* 80231F5C_9.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
void Weapon_ApplySwitchAndSetSingleRound(void *part, struct Dest *body) {
    Weaponai_ApplyWeaponSwitch(part, body);
    body->fireMode = 1;
    body->fireEnabled = 1;
}
#endif

/* 80231F5C_10.CPP */
extern s32 Weaponai_TryRequestFiringState(void *, void *);

void Weapon_ResetControllerAndSpin(LevelActor *actor, struct Dest *fireState) {
    void *controller;

    controller = ((void *)(actor->behavior.animation));
#line 315
    ((SharedPlayer *)controller)->icons = 1;
    ((((SharedPlayer *)controller)->controllerOwner) = (void *)(0));
#line 317
    ((SharedPlayer *)controller)->controllerTimer = 0;
    fireState->pitch = 0;
    fireState->charge = 0;
    if ((fireState->busy != 0) && (Weaponai_TryRequestFiringState(actor, fireState) == 0)) {
        Actor_RequestActorState(actor, fireState, 2);
    }
}

s32 Weapon_IsTriggerReleasedOrBlocked(LevelActor *actor, void *unusedFireState, SharedPlayer *actorView) {
    (void)unusedFireState;
    s32 wasFireRequested;
    AiController *control;

    {
        f32 field = actorView->jumpCooldown;
        if (g_weaponTriggerStunThreshold < field) {
            return 1;
        }
    }
    if (((u32)actor->flags & 0x300000u) && (actorView->computerControlled != 0)) {
        control = actorView->aiController;
#line 337
        wasFireRequested = control->fireRequested;
        control->fireRequested = 0;
        return wasFireRequested == 0;
    }
    if ((u32)actorView->inputFlags & 0x2000u) {
        if (actorView->locked != 0) {
            return 1;
        }
        return Player_HasAmmoForMode(actorView, actorView->selectedWeapon) == 0;
    }
    return 1;
}

void Weapon_ReleaseLinkedActorHandles(struct LevelActor *weaponActor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    Player_ReleaseObjectHandles(((void *)((((LevelActor *)(weaponActor))->behavior.animation))));
#line 352
}

void Weapon_InitializeChargeForWeaponEight(struct LevelActor *levelActor, struct Dest *fireState) {
    SharedPlayer *actorView = (SharedPlayer *)levelActor;
    void *weaponOwner;
    s16 idx;

    weaponOwner = ((void *)(((LevelActor *)actorView)->behavior.animation));
#line 359
    idx = ((SharedPlayer *)weaponOwner)->selectedWeapon;
    fireState->chargeReserve = Weapon_Info(weaponOwner, idx)->chargeRate * g_weaponEightChargeRateScale[0];
    if ((((SharedPlayer *)weaponOwner)->selectedWeapon == 8) && (((SharedPlayer *)weaponOwner)->startupSoundNode == 0)) {
        Playerai_StartSecondaryAttachedSound(weaponOwner, 2620);
    }
}

void Weapon_UpdateTriggerReleaseState(struct LevelActor *actor, struct Dest *attack) {
    SharedPlayer *state;

    state = ((SharedPlayer *)(((LevelActor *)actor)->behavior.animation));
#line 370
    if (((struct Dest *)attack)->busy != 0) {
        if (Weaponai_TryRequestFiringState(actor, attack) != 0) {
            ((struct Dest *)attack)->busy = 0;
            ((struct Dest *)attack)->old_state = -1;
        } else {
            switch (state->selectedWeapon) {
            case 8:
                G_SoundShot(2622, state->actor.position0, -1, state);
#line 379
                [[fallthrough]];
            case 0:
            case 14:
                Playerai_StopSecondaryAttachedSound(state);
                Actor_RequestActorState(actor, attack, 2);
                break;
            default:
                Actor_RequestActorState(actor, attack, 2);
                break;
            }
        }
        state->icons = 1;
        state->controllerTimer = 0;
    } else if ((state->selectedWeapon == 12) &&
               (((u32)state->inputFlags & 0x4000u) != 0)) {
        Player_ReleasePlayerParticleEmitters(state);
#line 394
    }
}

/* 80231F5C_11.CPP */

/* Applies the negated, scaled speed of the event's source (float at 0x294, scaled by g_weaponSideYawSpeedScale) to an
   object through YawMatrixLocal when the event side at 0x4 matches the mode: side 2 in mode 1, side 0
   otherwise. */

extern int Weaponai_FindNextUsableWeapon(void *player);


void Weapon_ReleaseHandlesAndExitState39(struct LevelActor *weaponActor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    void *weaponOwner = ((LevelActor *)weaponActor)->behavior.animation;
    Player_ReleaseObjectHandles(weaponOwner);
#line 411
    if (((SharedPlayer *)weaponOwner)->actionState == 39) {
        Player_SetPlayerState(weaponOwner, weaponOwner, 2);
#line 413
    }
}

void Weapon_PlayStartupCue9E2(struct LevelActor *weaponActor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    void *weaponOwner;
    weaponOwner = ((void *)((((LevelActor *)(weaponActor))->behavior.animation)));
#line 419
    if ((((SharedPlayer *)(weaponOwner))->startupSoundNode) == 0) {
        Playerai_StartSecondaryAttachedSound(weaponOwner, 2530);
    }
}

void Weapon_AdvanceSpinAndTriggerMode(struct LevelActor *actor, struct Dest *attack) {
    f32 spinStep;
    f32 feedbackSpinStep;
    SharedPlayer *value;
    ControllerProfile *controller;
    Dest *fire = (Dest *)attack;

    value = (SharedPlayer *)(((LevelActor *)actor)->behavior.animation);
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)value, g_frameElapsedTime);
#line 431
    fire->pitch += (fire->charge * frameStep) * 2.0f;
    spinStep = fire->charge;
    controller = (ControllerProfile *)(value->controller);
#line 434
    if (controller != 0) {
        if (!(spinStep < 0.0f
                  ? g_weaponSpinNegativeFeedbackLimit < (-spinStep * g_weaponEightChargeRateScale[1])
                  : g_weaponSpinFeedbackConstants[0] < (spinStep * g_weaponSpinPositiveFeedbackScale))) {
            feedbackSpinStep = fire->charge;
            if (feedbackSpinStep < 0.0f) {
                controller->effectPool.baseLevel = (f32) (-feedbackSpinStep * g_weaponSpinFeedbackConstants[1]);
            } else {
                controller->effectPool.baseLevel = (f32) (feedbackSpinStep * g_weaponSpinPositiveOutputScale);
            }
        } else {
            controller->effectPool.baseLevel = (f32) g_weaponSpinClampedFeedback;
        }
    }

    if ((s8)fire->busy != 0) {
        fire->fireMode = 2;
        if (Weaponai_TryRequestFiringState(actor, attack) != 0) {
            fire->fireMode = 1;
            Playerai_StopSecondaryAttachedSound(value);
        }
    }
}

void Weapon_ApplyScaledSideYaw(float (*obj)[4], Shared_PoseContext *event) {
    float v = ((LevelActor *)event->actor)->behavior.pitch * g_weaponSideYawSpeedScale;
#line 458

    if (use_hd_weapon_models(g_gameSession.players->active.count)) {
        if (event->index == 2) {
            YawMatrixLocal(obj, -v);
        }
    } else if (event->index == 0) {
        YawMatrixLocal(obj, -v);
    }
}

void Weapon_UpdateNormalFireAction(struct LevelActor *actor, struct Dest *attack) {
    char *o = (char *) actor;
    void *weaponOwner;
    s16 idx;
    s32 action;

    weaponOwner = ((void *)(((LevelActor *)(void *)o)->behavior.animation));
#line 475
    idx = ((SharedPlayer *)weaponOwner)->actionState;
    action = g_weaponActionRecords[idx].action;

    if (Player_HasAmmoForMode(weaponOwner, ((SharedPlayer *)weaponOwner)->selectedWeapon) == 0) {
        ((SharedPlayer *)weaponOwner)->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(weaponOwner);
    } else {
        attack->fireMode = 1;
        if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !((u32)((SharedPlayer *)(void *)o)->actor.flags & 0x400u)) {
            Actor_RequestActorState(actor, attack, action);
        }
    }
}

void Weapon_InitializeChargeAndStartupCues(struct LevelActor *levelActor, struct Dest *fireState) {
    SharedPlayer *actorView = (SharedPlayer *)levelActor;
    SharedPlayer *cueOwner;
    SharedPlayer *weaponOwner;
    s16 index;

    cueOwner = ((SharedPlayer *)(((LevelActor *)actorView)->behavior.animation));
#line 494
    fireState->cueTimer = 0;
    if (use_hd_actor_weapon_models(!Player_IsHumanSeat(cueOwner),g_gameSession.players->active.count)) {
        Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(((LevelActor *)actorView)->behavior.animation)), 1017);
#line 498
    } else {
        Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(((LevelActor *)actorView)->behavior.animation)), 1227);
#line 500
    }
    Playerai_StartPrimaryAttachedSound(cueOwner, 1930);
    Playerai_StartSecondaryAttachedSound(cueOwner, 1920);

    weaponOwner = ((SharedPlayer *)(((LevelActor *)actorView)->behavior.animation));
#line 505
    index = weaponOwner->selectedWeapon;
    fireState->chargeReserve =
        Weapon_Info(weaponOwner, index)->chargeRate *
        g_weaponStartupChargeRateScale;
    if ((weaponOwner->selectedWeapon == 8) &&
        (weaponOwner->startupSoundNode == 0)) {
        Playerai_StartSecondaryAttachedSound(weaponOwner, 2620);
    }
}

void Weapon_ApplySideDependentYaw(float (*object)[4], Shared_PoseContext *event) {
    f32 speed;
    s32 mode;

    speed = ((LevelActor *)event->actor)->behavior.pitch;
#line 520
    mode = g_gameSession.players->active.count;
    if (use_hd_weapon_models(mode)) {
        switch (event->index) {
        case 1:
            YawMatrixLocal(object, -speed);
            break;
        case 2:
            YawMatrixLocal(object, speed * 2.0f);
            break;
        default:
            break;
        }
    } else if (event->index == 0) {
        YawMatrixLocal(object, -speed * 2.0f);
    }
}

/* 80231F5C_12.CPP */

extern s32 Playerai_IsAlternateFireHeld(void *object);

extern void Playerai_BeginHeldAlternateFire(void *actor);

extern s32 Particle_CountOwnerListOneEffects(void *, void *);


extern f32 Graphu64_ApproachValue(f32, f32, f32, f32);
#line 546

void Weapon_EnterChargeStateWithCues(struct LevelActor *levelActor, struct Dest *fireState) {
    SharedPlayer *actor = (SharedPlayer *)levelActor;
    void *player;
    void *weaponOwner;
    s16 index;

    player = ((void *)(((LevelActor *)actor)->behavior.animation));
#line 553
    if (fireState->fireMode == 2) {
        Player_SetPlayerState(player, player, 2);
    } else {
        fireState->cueTimer = g_weaponChargeEntryCueAndRate[0];
        if (use_hd_actor_weapon_models(!Player_IsHumanSeat((SharedPlayer *)player),g_gameSession.players->active.count)) {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(((LevelActor *)actor)->behavior.animation)), 1019);
#line 560
        } else {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(((LevelActor *)actor)->behavior.animation)), 1229);
#line 562
        }
        Actor_RequestActorState(actor, fireState, 4);
        Playerai_StartPrimaryAttachedSound(player, 2423);
        Playerai_StartSecondaryAttachedSound(player, 2420);

        weaponOwner = ((void *)(((LevelActor *)actor)->behavior.animation));
#line 568
        index = ((SharedPlayer *)weaponOwner)->selectedWeapon;
        fireState->chargeReserve =
            Weapon_Info(weaponOwner, index)->chargeRate *
            g_weaponChargeEntryCueAndRate[1];
        if ((((SharedPlayer *)weaponOwner)->selectedWeapon == 8) &&
            (((SharedPlayer *)weaponOwner)->startupSoundNode == 0)) {
            Playerai_StartSecondaryAttachedSound(weaponOwner, 2620);
        }
    }
}

void Weapon_SetDelayAndRequestStateEight(LevelActor *actor, struct Dest *fireState) {
    fireState->chargeLevel = g_weaponStateEightDelay;
    Actor_RequestActorState(actor, fireState, 8);
}

void Weapon_UpdateHeldAlternateFire(struct LevelActor *weaponActor, struct Dest *attack) {
    void *actor;

    actor = ((void *)(((LevelActor *)weaponActor)->behavior.animation));
#line 595
    ((struct Dest *)attack)->fireMode = 2;
    if (Player_HasAmmoForMode(actor, ((SharedPlayer *)actor)->selectedWeapon) == 0) {
        ((SharedPlayer *)actor)->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(actor);
        return;
    }

    if (((LevelActor *)weaponActor)->currentTrack.time >= g_weaponAlternateFireAnimationThreshold) {
        if (Playerai_IsAlternateFireHeld(actor) == 0) {
            Playerai_BeginHeldAlternateFire(actor);
        }
    }

    if (!(((u32)((SharedPlayer *)actor)->inputFlags & 0x4000u) &&
          (((SharedPlayer *)actor)->health != 0))) {
        Actor_RequestActorState(weaponActor, attack, 2);
        Playerai_EndHeldAlternateFire(actor);
        ((struct Dest *)attack)->fireMode = 1;
    }

    if (Weaponai_TryRequestFiringState(weaponActor, attack) != 0) {
        Playerai_EndHeldAlternateFire(actor);
    }
}

void Weapon_UpdateSpecialFireAndAmmo(struct LevelActor *weaponActor, struct Dest *attack) {
    void *actor;
    s16 idx;
    s32 value;

    actor = ((void *)(((LevelActor *)weaponActor)->behavior.animation));
#line 625
    idx = ((SharedPlayer *)(actor))->actionState;
    value = g_weaponActionRecords[idx].action;

    if (((SharedPlayer *)(actor))->jumpCooldown <= 0.0f) {
#line 630
        if (!G_IsMonkey(((SharedPlayer *)actor)->record) &&
            ((u32)((SharedPlayer *)(actor))->inputFlags & 0x4000u)) {
            Player_ReleasePlayerParticleEmitters(actor);
#line 633
        }
    }

    if (Player_HasAmmoForMode(actor, ((SharedPlayer *)(actor))->selectedWeapon) == 0) {
        if (Particle_CountOwnerListOneEffects(&g_world.batchSlotPool, actor) == 0) {
            ((SharedPlayer *)(actor))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(actor);
        }
    } else if (Weaponai_TryRequestFiringState(weaponActor, attack) == 0 &&
               !((u32)((LevelActor *)weaponActor)->flags & 0x400u)) {
        Actor_RequestActorState(weaponActor, attack, value);
    }
}

void Weapon_RequestReleaseOnEnabledEvent(struct LevelActor *a, struct Dest *b) {
    if (b->busy != 0) {
        Actor_RequestActorState(a, b, 2);
    }
}

void Weapon_PlayStartupCue80C(struct LevelActor *weaponActor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    void *weaponOwner;
    weaponOwner = ((void *)((((LevelActor *)(weaponActor))->behavior.animation)));
#line 655
    if ((((SharedPlayer *)(weaponOwner))->startupSoundNode) == 0) {
        Playerai_StartSecondaryAttachedSound(weaponOwner, 2060);
    }
}

void Weapon_UpdateAlternateTriggerCompletion(LevelActor *actor, struct Dest *fireState) {
    void *controller;

    controller = ((void *)(actor->behavior.animation));
#line 664
    if (fireState->busy != 0) {
        fireState->fireMode = 2;
        if (Weaponai_TryRequestFiringState(actor, fireState) != 0) {
            fireState->fireMode = 1;
            Playerai_StopSecondaryAttachedSound(controller);
        }
    }
}

void Weapon_EaseSpinForActionFive(struct LevelActor *actor, struct Dest *fireState) {
    f32 spinStep;
    f32 feedbackSpinStep;
    SharedPlayer *value;
    ControllerProfile *controller;
    Dest *fire = (Dest *)fireState;

    value = (SharedPlayer *)(((LevelActor *)actor)->behavior.animation);
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)value, g_frameElapsedTime);
#line 680
    if (fire->state == 5) {
        Graphu64_EaseValueToward(&fire->charge, (f32) g_weaponActionFiveSpinTarget * g_weaponActionFiveSpinTargetScale, 0.4f, frameStep);
    } else {
        Graphu64_EaseValueToward(&fire->charge, 0.0f, 0.4f, frameStep);
    }
    spinStep = fire->charge;
    controller = (ControllerProfile *)(value->controller);
#line 687
    if (controller == 0) {
        return;
    }
    if (!(spinStep < 0.0f
              ? g_weaponActionFiveNegativeFeedbackLimit < (-spinStep * g_weaponActionFiveNegativeFeedbackScale)
              : g_weaponActionFiveFeedbackConstants[0] < (spinStep * g_weaponActionFivePositiveFeedbackScale))) {
        feedbackSpinStep = fire->charge;
        if (feedbackSpinStep < 0.0f) {
            controller->effectPool.baseLevel = (f32) (-feedbackSpinStep * g_weaponActionFiveFeedbackConstants[1]);
            return;
        }
        controller->effectPool.baseLevel = (f32) (feedbackSpinStep * g_weaponActionFivePositiveOutputScale);
        return;
    }
    controller->effectPool.baseLevel = (f32) g_weaponActionFiveClampedFeedback;
}

void Weapon_ApproachSpinPhaseAndRelease(struct LevelActor *actor, struct Dest *fireState) {
    const f32 frameStep = Player_WeaponFrameStep(actor->behavior.animation, g_frameElapsedTime);
    f32 nextSpinStep;
    f32 target;

    target = g_weaponReleaseSpinTarget;
    {
        /* the global holds f32 bits: the rate goes to the callee in an XMM register. */
        f32 rate;
        __builtin_memcpy(&rate, &g_weaponReleaseSpinApproachRate, sizeof(rate));
        nextSpinStep = Graphu64_ApproachValue(fireState->pitch, target, rate, frameStep);
    }
#line 707
    fireState->pitch = nextSpinStep;
    if (target <= nextSpinStep) {
        Actor_RequestActorState(actor, fireState, 2);
    }
}

void Weapon_TranslateEventSixByPitch(float (*matrix)[4], struct Shared_PoseContext *eventStorage) {
    Shared_PoseContext *event = eventStorage;
    if (event->index == 6) {
        LevelActor *actor = ((LevelActor *)(event->actor));
        TranslateMatrixLocal(matrix, 0.0f, actor->behavior.pitch, 0.0f);
    }
}

/* 800C8100.CPP */
#if !(defined(VERSION_US_REV1))
const float g_weaponPermissionNoticeDuration_StorageWords[1] = {
    1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_weaponPermissionNoticeDuration_StorageWords_us_rev1.c */
const float g_Weapon_CheckSinglePlayerFirePermissionConstantWords[1] = {
    1.0f,
};
#endif

/* 800C8104.CPP */
#if !(defined(VERSION_US_REV1))
const float g_weaponFiveChargeRateScale_StorageWords[1] = {
    15.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_weaponFiveChargeRateScale_StorageWords_us_rev1.c */
const float g_Weapon_InitializeChargeForWeaponFiveConstantWords[1] = {
    15.0f,
};
#endif

/* 800C8108.CPP */
#if !(defined(VERSION_US_REV1))
const float g_weaponFireInitialValue_StorageWords[1] = {
    1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_weaponFireInitialValue_StorageWords_us_rev1.c */
const float g_Weapon_InitializeFireStateCallbacksConstantWords[1] = {
    1.0f,
};
#endif

/* 800C810C.CPP */
/* ROM-grounded data: src/g_weaponTriggerStunThreshold_StorageWords_us_rev1.c */
const float g_weaponTriggerStunThreshold_StorageWords[1] = {
    0.1f,
};

/* 800C8110.CPP */
#if !(defined(VERSION_US_REV1))
const float g_weaponEightChargeRateScale_StorageWords[1] = {
    15.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_weaponEightChargeRateScale_StorageWords_us_rev1.c */
const float k_WeaponEncodedWords[1] = {
    15.0f,
};
#endif

/* 800C8114.CPP */
const float g_Weapon_InitializeChargeForWeaponEightConstantWords[7] = {
    1.7904929f, 1.0f, 1.7904929f, 1.0f,
    1.7904929f, 1.7904929f, 1.0f,
};

/* 800C8130.CPP */
/* ROM-grounded data: src/g_weaponSideYawSpeedScale_StorageWords_us_rev1.c */
const float g_weaponSideYawSpeedScale_StorageWords[1] = {
    1.5f,
};

/* 800C8134.CPP */
#if !(defined(VERSION_US_REV1))
const float g_weaponStartupChargeRateScale_StorageWords[1] = {
    15.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_weaponStartupChargeRateScale_StorageWords_us_rev1.c */
const float g_Weapon_InitializeChargeAndStartupCuesConstantWords[1] = {
    15.0f,
};
#endif

/* 800C8138.CPP */
/* ROM-grounded data: src/g_weaponChargeEntryCueAndRate_StorageWords_us_rev1.c */
const float g_weaponChargeEntryCueAndRate_StorageWords[2] = {
    2.5f, 15.0f,
};

/* 800C8140.CPP */
/* ROM-grounded data: src/g_weaponStateEightDelay_StorageWords_us_rev1.c */
const float g_weaponStateEightDelay_StorageWords[1] = {
    3e+02f,
};

/* 800C8144.CPP */
/* ROM-grounded data: src/g_weaponAlternateFireAnimationThreshold_StorageWords_us_rev1.c */
const float g_weaponAlternateFireAnimationThreshold_StorageWords[1] = {
    4.0f,
};

/* 800C8148.CPP */
const float g_weaponActionFiveSpinTargetScale_StorageWords[8] = {
    0.017453294f, 1.7904929f, 1.0f, 1.7904929f,
    1.0f, 1.7904929f, 1.7904929f, 1.0f,
};

/* 800C8168.CPP */
/* ROM-grounded data: src/g_weaponReleaseSpinTarget_StorageWords_us_rev1.c */
const float g_weaponReleaseSpinTarget_StorageWords[1] = {
    6e+02f,
};

#if defined(VERSION_US)
unsigned int k_WeaponEncodedWordsBlock1[1] = {
    0x000B0000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_WeaponEncodedWordsBlock3[1] = {
    0x02603821,
};
#endif

#if defined(VERSION_DE)
unsigned int k_WeaponEncodedWordsBlock2[1] = {
    0x40C00000,
};
#endif

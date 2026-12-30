#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "COMMON/INTEGERSTATE244.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/FIXED_STEP.H"
#include "PORT/IMAGE_PLAY.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/WEAPONAI/WEAPONAI_UPDATEANIMATEDFIRINGMODE.H"

/* Advances a player's charging action: when the trigger is released (controller latch for a controlled
 * player, otherwise flag 0x2000 with no hold and a disallowed action) or the cooldown is past g_weaponChargeCooldownLimit, it
 * switches to action 2, runs Playerai_StopPrimaryAttachedSound and Playerai_StopSecondaryAttachedSound and plays sound 0x978 at the player's target or
 * position; otherwise it grows the charge at 0x128 by the charge rate and, each time the cue timer at 0x64
 * runs out, restarts it and plays the charge cue (0x3FB in a multiplayer match without controller, 0x4CD
 * otherwise). */


extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);


















static inline s32 released(void *actor, SharedPlayer *player) {
    AiController *control;
    s32 latch;

    if (player->jumpCooldown > g_weaponChargeCooldownLimit) {
        return 1;
    }
    if (((u32)((LevelActor *)actor)->flags & 0x300000u) && player->computerControlled != 0) {
        control = ((AiController *)(player->aiController));
#line 59
        latch = control->fireRequested;
        control->fireRequested = 0;
        return latch == 0;
    }
    if (!((u32)player->inputFlags & 0x2000u)) {
        return 1;
    }
    if (player->locked != 0) {
        return 1;
    }
    return Player_HasAmmoForMode(player, player->selectedWeapon) == 0;
}

void Weaponai_UpdateSpinAndRepeatCue(LevelActor *actor, struct Dest *attack) {
    SharedPlayer *player;
    CVector3 *position;
    GameplayCamera *target;

    player = ((SharedPlayer *)(actor->behavior.animation));
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)player, g_frameElapsedTime);
#line 78
    target = ((GameplayCamera *)(player->view));
#line 79
    if (target != 0) {
        position = &target->position;
    } else {
        position = &player->actor.position0;
    }
    if (released(actor, player)) {
        Actor_RequestActorState(actor, attack, 2);
        Playerai_StopPrimaryAttachedSound(player);
        Playerai_StopSecondaryAttachedSound(player);
        G_SoundAt(2424, *position, -1);
#line 89
        return;
    }
    Graphu64_EaseValueToward(&attack->charge, (f32)g_weaponChargeSpinTarget * g_weaponChargeSpinScale, 0.4f, frameStep);
    attack->cueTimer -= frameStep;
    if (attack->cueTimer <= 0.0f) {
        attack->cueTimer = g_weaponChargeCueInterval;
        if (use_hd_actor_weapon_models(!Player_IsHumanSeat(player),g_gameSession.players->active.count)) {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(actor->behavior.animation)), 1019);
#line 97
        } else {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(actor->behavior.animation)), 1229);
#line 99
        }
    }
}



void Weaponai_SettleSpinToThirdTurn(LevelActor *actor, struct Dest *fireState) {
    f32 spin;
    f32 remainingSpin;
    f32 animationSpin;
    SharedPlayer *entity;
    void *weaponAnimation;

    entity = ((SharedPlayer *)(actor->behavior.animation));
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)entity, g_frameElapsedTime);
#line 113
    if (fireState->state != 4) {
        spin = fireState->charge;
        if (spin > 0.0f) {
            fireState->charge = Graphu64_DecayToZero(spin, g_weaponThirdTurnSpinDecay, frameStep);
        } else {
            f32 value = fireState->pitch;
            f32 period = g_weaponThirdTurnSpinPeriod;
            fireState->charge = 0.0f;
            if (period <= value) {
                do {
                    value -= period;
                    fireState->pitch = value;
                } while (period <= value);
            }
            period = fireState->pitch;
            if (period < g_weaponFirstThirdTurnLimit) {
                Graphu64_EaseValueToward(&fireState->pitch, 0.0f, 0.125f, frameStep);
            } else if (period < g_weaponSecondThirdTurnLimit) {
                Graphu64_EaseValueToward(&fireState->pitch, 2.0943952f, 0.125f, frameStep);
            } else if (period < g_weaponFinalThirdTurnLimit) {
                Graphu64_EaseValueToward(&fireState->pitch, 4.1887903f, 0.125f, frameStep);
            } else {
                Graphu64_EaseValueToward(&fireState->pitch, 6.2831855f, 0.125f, frameStep);
            }
        }
    }
    fireState->pitch += (fireState->charge * frameStep) * 2.0f;
    remainingSpin = fireState->charge;
    weaponAnimation = ((void *)(entity->controller));
#line 142
    if (weaponAnimation == 0) {
        return;
    }
    if (!(remainingSpin < 0.0f
              ? g_weaponNegativeSpinSpeedLimit < (-remainingSpin * g_weaponNegativeSpinSpeedScale)
              : g_weaponPositiveSpinSpeedLimit < (remainingSpin * g_weaponPositiveSpinSpeedScale))) {
        animationSpin = fireState->charge;
        if (animationSpin < 0.0f) {
            ((ControllerProfile *)weaponAnimation)->effectPool.baseLevel = (f32) (-animationSpin * g_weaponReverseAnimationSpinScale);
            return;
        }
        ((ControllerProfile *)weaponAnimation)->effectPool.baseLevel = (f32) (animationSpin * g_weaponForwardAnimationSpinScale);
        return;
    }
    ((ControllerProfile *)weaponAnimation)->effectPool.baseLevel = (f32) g_weaponStoppedAnimationSpeed;
}

/* Runs a player's rapid-fire action: when the current action is not allowed a type 2 request drops to type 1
 * and retries once before the idle state is refreshed; a player flagged 0x4000 that may fire with rounds at
 * 0x144 turns a type 1 request into type 2 (reporting the empty weapon and staying type 1 when firing is
 * not allowed) or any other request into type 1, and holds one round; the barrel spin at 0x11F4 then winds
 * down by 0.5 to 1 while type 1 or up by 0.05 to 2 while type 2 and turns the barrel frame at 0x11F8 (of
 * 8); finally the default action for the player's state starts unless Weaponai_TryRequestFiringState handled the request
 * or the actor is flagged 0x400. Adapted from Weaponai_TryEnterAlternateStateEight with the same static fire check. */

extern int Weaponai_FindNextUsableWeapon(void *);
extern s32 Player_GetProfileAchievementFlag(void *, int);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);
extern s32 Weaponai_TryRequestFiringState(void *, void *);
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU)
#elif defined(VERSION_EU_X)
#endif
static inline s32 can_fire(SharedPlayer *player) {
    s32 ammo;
    if (player->jumpCooldown > 0.0f) {
        return 0;
    }
    if (player->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[player->playerIndex], player->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(player->view))!= 0) {
#line 189
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 190
                          1.0f);
        }
    }
    return ammo;
}
void Weaponai_UpdateAnimatedFiringMode(LevelActor *actor, struct Dest *fireState) {
    SharedPlayer *player;
    s32 action;
    s32 single;
    player = ((SharedPlayer *)(actor->behavior.animation));
#line 200
    action = g_weaponActionRecords[player->actionState].action;
    if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        if (fireState->fireMode != 2) {
            goto idle;
        }
        fireState->fireMode = 1;
        if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
        idle:
            player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
            return;
        }
    }
    if (((u32)player->actionFlags & 0x4000u) &&can_fire(player) && fireState->fireEnabled > 0) {
        single = 1;
        if (fireState->fireMode == single) {
            fireState->fireMode = 2;
            if (Player_HasAmmoForMode(player, player->selectedWeapon) == 0) {
                G_SoundFlat(3405);
                if (((uintptr_t)(player->view))!= 0) {
#line 219
                    Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_gameSettings.language))),
#line 220
                                  Player_GetPlayerIndex(&g_gameSession.menu[0], player), 1.0f);
                }
                fireState->fireMode = single;
                goto spin;
            }
        } else {
            fireState->fireMode = single;
        }
        fireState->fireEnabled = single;
    }
spin:
    if (fireState->fireMode == 1) {
        if (player->spin > 1.0f) {
            player->spin -= 0.5f * Game_StepScale(g_frameElapsedTime);
        }
        if (player->spin < 1.0f) {
            player->spin = 1.0f;
        }
    } else if (fireState->fireMode == 2) {
        if (player->spin < 2.0f) {
            player->spin += 0.05f * Game_StepScale(g_frameElapsedTime);
        }
        if (player->spin > 2.0f) {
            player->spin = 2.0f;
        }
    }
    player->spinStep = (s32)player->spin;
    player->spinBuild = g_gameFrameCounter;
    if (Game_AuthoredFrameDue()) {
        player->spinFrame = (player->spinFrame + player->spinStep) % WEAPON_BLADE_IMAGES;
    }
    if (Weaponai_TryRequestFiringState(actor, fireState) == 0 && !((u32)actor->flags & 0x400u)) {
        Actor_RequestActorState(actor, fireState, action);
    }
}

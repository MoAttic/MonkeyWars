#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "WEAPONS/MEASUREDRECAT1D8V1.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/INTEGERSTATE244.H"
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "AI/WEAPONAI/WEAPONAI_UPDATESPINANDALTERNATEFIRE.H"

/* Runs a charge weapon's fire for its holder at 0x1D8: picks the holder's next weapon at 0x770 through
   Weaponai_FindNextUsableWeapon when the current one cannot be used; while the fire input 0x4000 is held on a weapon
   that can fire (not stunned, with ammunition, clicking and showing the empty message otherwise) in
   ready state 1 at 0x13C, a full charge of at least 50 at 0x5F6 fires action 5 and enters state 2,
   while a partial charge clicks and shows the not-ready message; otherwise it fires the state's action
   from g_weaponActionRecords unless Weaponai_TryRequestFiringState handles the weapon or the actor has flag 0x400, and when
   Weaponai_TryRequestFiringState handles it the barrel spin at 0x128 grows, drives the model's animation speed at 0x168
   (capped at 1), returns the weapon to state 1 and sets the spin step at 0x124. */






extern int Weaponai_FindNextUsableWeapon(void *);

extern s32 Player_GetProfileAchievementFlag(void *, int);


extern s32 Player_GetPlayerIndex(void *, void *);

extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);

extern s32 Weaponai_TryRequestFiringState(void *, void *);

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU)
#elif defined(VERSION_EU_X)
#endif

static inline s32 can_fire(char *player) {
    s32 ammo;
    if (((SharedPlayer *)(void *)(player))->jumpCooldown > 0.0f) {
        return 0;
    }
    if (((SharedPlayer *)(void *)(player))->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(void *)(player))->playerIndex], ((SharedPlayer *)(void *)(player))->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 71
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 72
                          1.0f);
        }
    }
    return ammo;
}

extern short Playerai_GetWeaponAmmo(void *actor, int weaponId);

/* Advances a player's second charging action: when the trigger is released (as in Weaponai_UpdateSpinAndRepeatCue) or the
 * cooldown is past g_weaponAlternateStunLimit, it switches to action 2, runs Playerai_StopPrimaryAttachedSound and Playerai_StopSecondaryAttachedSound, plays sound
 * 0x794 at the player's target or position and pushes the charge at 0x128 by the release amount; otherwise
 * it grows the charge by the charge rate and each time the cue timer at 0x64 runs out adds the cue period
 * back and plays the charge cue (0x3F9 in a multiplayer match without controller, 0x4CB otherwise).
 * Adapted from Weaponai_UpdateSpinAndRepeatCue. */




extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);




static inline s32 released(void *actor, char *player) {
    char *control;
    s32 latch;

    if (((SharedPlayer *)(void *)player)->jumpCooldown > g_weaponAlternateStunLimit) {
        return 1;
    }
    if (((u32)((LevelActor *)actor)->flags & 0x300000u) &&((SharedPlayer *)(void *)player)->computerControlled != 0) {
        control = ((char *)(((SharedPlayer *)(void *)player)->aiController));
#line 105
        latch = ((AiController *)(void *)control)->fireRequested;
        ((AiController *)(void *)control)->fireRequested = 0;
        return latch == 0;
    }
    if (!((u32)((SharedPlayer *)(void *)player)->inputFlags & 0x2000u)) {
        return 1;
    }
    if (((SharedPlayer *)(void *)player)->locked != 0) {
        return 1;
    }
    return Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)player)->selectedWeapon) == 0;
}

void Weaponai_UpdateSpinAndAlternateFire(LevelActor *actor, struct Dest *fire) {
    char *player;
    s32 action;
    char *model;
    player = ((char *)(actor->behavior.animation));
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)(void *)player, g_frameElapsedTime);
#line 123
    action = g_weaponActionRecords[((SharedPlayer *)(void *)(player))->actionState].action;
    if (Player_HasAmmoForMode(player, ((SharedPlayer *)(void *)(player))->selectedWeapon) == 0) {
        ((SharedPlayer *)(void *)(player))->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
    }
    if (((u32)((SharedPlayer *)(void *)(player))->actionFlags & 0x4000u) &&can_fire(player) && fire->fireMode == 1) {
        if (((SharedPlayer *)(void *)(player))->ammo[1] >= 50) {
            Actor_RequestActorState(actor, fire, 5);
            fire->fireMode = 2;
        } else {
            G_SoundFlat(3405);
            if (((uintptr_t)(((SharedPlayer *)(void *)(player))->view))!= 0) {
#line 134
                Gsky_PostTargetedScreenMessage((g_gameSession.players), ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, (u8)&g_gameSession.menu[0][6153]))),
#line 135
                              Player_GetPlayerIndex(&g_gameSession.menu[0], player), 1.0f);
            }
            fire->fireMode = 1;
        }
        return;
    }
    if (Weaponai_TryRequestFiringState(actor, fire) == 0) {
        if (!((u32)actor->flags & 0x400u)) {
            Actor_RequestActorState(actor, fire, action);
        }
    } else {
        fire->charge += fire->charge * frameStep * 2.0f;
        model = ((char *)(((SharedPlayer *)(void *)(player))->controller));
#line 148
        if (model != 0) {
            if (!(fire->charge < 0.0f ? 1.0f < -fire->charge * 1.7904929f
                                                         : 1.0f < fire->charge * 1.7904929f)) {
                if (fire->charge < 0.0f) {
                    ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = -fire->charge * 1.7904929f;
                } else {
                    ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = fire->charge * 1.7904929f;
                }
            } else {
                ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = 1.0f;
            }
        }
        fire->pitch = fire->charge * frameStep * 2.0f;
        fire->fireMode = 1;
    }
}

void Weaponai_SelectReleasedFireState(struct LevelActor *actor, struct Dest *stateController) {
    s16 weaponMode;
    s32 fireMode;
    SharedPlayer *value;
    Dest *fire = (Dest *)stateController;

    value = (SharedPlayer *)(((LevelActor *)actor)->behavior.animation);
#line 169
    if (!((u32)value->inputFlags & 0x2000u)) {
        weaponMode = value->selectedWeapon;
        if (weaponMode != 0) {
            if (weaponMode == 2) {
                fireMode = fire->fireMode;
                if (fireMode == 1) {
                    Actor_RequestActorState(actor, stateController, 5);
                } else if (fireMode == weaponMode) {
                    Actor_RequestActorState(actor, stateController, 9);
                } else {
                    goto check_height;
                }
            } else {
                goto check_state;
            }
        } else {
check_height:
            if (!(fire->stateTimer > g_weaponAlternateFireDelayLimit)) {
                Actor_RequestActorState(actor, stateController, 9);
            } else {
                Actor_RequestActorState(actor, stateController, 5);
            }
        }
        goto done;
check_state:
        if (Playerai_GetWeaponAmmo(value, weaponMode) == 1) {
            Actor_RequestActorState(actor, stateController, 7);
        } else {
            Actor_RequestActorState(actor, stateController, 5);
        }
done:
        ;
    }
}

void Weaponai_UpdateChargeAndRepeatCue(LevelActor *actor, Dest *attack) {
    char *player;
    CVector3 *position;
    char *target;

    player = ((char *)(actor->behavior.animation));
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)(void *)player, g_frameElapsedTime);
#line 210
    target = ((char *)(((SharedPlayer *)(void *)player)->view));
#line 211
    if (target != 0) {
        position = &((GameplayCamera *)(void *)target)->position;
    } else {
        position = &((SharedPlayer *)(void *)player)->actor.position0;
    }
    if (released(actor, player)) {
        Actor_RequestActorState(actor, attack, 2);
        Playerai_StopPrimaryAttachedSound(player);
        Playerai_StopSecondaryAttachedSound(player);
        G_SoundAt(1940, *position, -1);
        Graphu64_EaseValueToward(&attack->charge, (f32)g_weaponActionFiveSpinTarget * g_weaponFirstAlternateChargeScale, 0.4f, frameStep);
        return;
    }
    Graphu64_EaseValueToward(&attack->charge, (f32)g_weaponActionFiveSpinTarget * g_weaponSecondAlternateChargeScale, 0.4f, frameStep);
    attack->cueTimer -= frameStep;
    if (attack->cueTimer <= 0.0f) {
        attack->cueTimer += g_weaponAlternateChargeCueInterval;
        if (use_hd_actor_weapon_models(!Player_IsHumanSeat((SharedPlayer *)(void *)player),g_gameSession.players->active.count)) {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(actor->behavior.animation)), 1017);
#line 230
        } else {
            Playerai_DispatchWeaponFireEffect(((struct SharedPlayer *)(actor->behavior.animation)), 1227);
#line 232
        }
    }
}

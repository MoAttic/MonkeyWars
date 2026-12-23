#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern int Weaponai_FindNextUsableWeapon(void *);
#include "COMMON/RESOURCELOADSTATE.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/PLAYERPROFILES.H"

/* Handles a player's attack trigger: nothing while cooling down past g_weaponTriggerCooldownLimit; the trigger is the
 * controller latch at 0x23C (cleared when read) for a flagged controlled player, else flag 0x2000; when it
 * fires and Weaponai_CanStartFiring accepts the attack, a ranged attack (type 2) that may fire takes action 8 and
 * returns 2, otherwise action 4 starts with the combo byte cleared and returns 1. Adapted from
 * Weaponai_TryEnterAlternateStateEight with the fire check as the same static helper. */
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
/* AttackTrigger* are unresolved canonical player/actor/control/attack types. */







extern s32 Player_GetProfileAchievementFlag(void *, int);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);










typedef struct AttackTriggerControl AttackTriggerControl;
typedef struct AttackTriggerAction AttackTriggerAction;
struct AttackTriggerControl {
    char pad0[0x23C];
    s32 fireRequested;
};
struct AttackTriggerAction {
    char pad0[0xCB];
    u8 triggerConsumed;
    char padCB[0x13C - 0xCB - sizeof(u8)];
    s32 fireMode;
};


static inline s32 can_fire(char *player) {
    s32 ammo;

    if (((SharedPlayer *)(player))->jumpCooldown > 0.0f) {
        return 0;
    }
    if (((SharedPlayer *)(player))->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(player))->playerIndex], ((SharedPlayer *)(player))->selectedWeapon);
    if (ammo == 0) {
        G_SoundFlat(3405);
        if (((void *)(((SharedPlayer *)(player))->view)) != 0) {
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))),
                          Player_GetPlayerIndex(&g_gameSession.menu[0], player), g_alternateFireMessageDuration);
        }
    }
    return ammo;
}

s32 Weaponai_TryRequestFiringState(void *actor, void *attack) {
    char *player;
    s32 trigger;
    char *control;

    player = ((char *)(((LevelActor *)(actor))->behavior.animation));
    if (((SharedPlayer *)(player))->jumpCooldown > g_weaponTriggerCooldownLimit) {
        return 0;
    }
    if ((((LevelActor *)(actor))->flags & 0x300000) && ((SharedPlayer *)(player))->computerControlled != 0) {
        control = ((char *)(((SharedPlayer *)(player))->aiController));
        trigger = ((AttackTriggerControl *)(control))->fireRequested;
        ((AttackTriggerControl *)(control))->fireRequested = 0;
    } else {
        trigger = ((SharedPlayer *)(player))->inputFlags & 0x2000;
    }
    if (trigger != 0 && Weaponai_CanStartFiring(actor, attack) != 0) {
        if (((AttackTriggerAction *)(attack))->fireMode == 2 && can_fire(player)) {
            Actor_RequestActorState(actor, attack, 8);
            return 2;
        }
        Actor_RequestActorState(actor, attack, 4);
        ((AttackTriggerAction *)(attack))->triggerConsumed = 0;
        return 1;
    }
    return 0;
}

/* Updates alternate fire, falling back to another weapon when neither mode has
 * ammunition. Reports unavailable modes, preserves the selected action captured
 * on entry, then processes the attack trigger. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
typedef struct AlternateModeInfo { u8 pad0[0x14]; u32 flags; } AlternateModeInfo;
/* The adjacent exact can_fire supplies the same readiness check; this call site
 * owns its distinct message-duration literal and localized European strings. */
static inline s32 can_toggle_mode(SharedPlayer *player) {
    s32 allowed;
    if (player->jumpCooldown > 0.0f) return 0;
    if (player->computerControlled != 0) return 1;
    if (g_gameSettings.controllerMode != 1) return 1;
    allowed = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[player->playerIndex], player->selectedWeapon);
    if (allowed == 0) {
        G_SoundFlat(3405);
        if (((uintptr_t)(player->view))) {
#line 153
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))),
#line 154
                                             Player_GetPlayerIndex(&g_gameSession.menu[0], player), 1.0f);
        }
    }
    return allowed;
}
void Weaponai_UpdateAlternateFire(void *actor, void *attack) {
    SharedPlayer *player = (SharedPlayer *)((char *)(((LevelActor *)actor)->behavior.animation));
    s32 action = g_weaponActionRecords[player->actionState].action;
    AlternateModeInfo *info = (AlternateModeInfo *)((void *)(g_weaponInfoByType[player->selectedWeapon]));
    if (!Player_HasAmmoForMode(player, player->selectedWeapon)) {
        if (((AttackTriggerAction *)attack)->fireMode != 2) {
            player->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
        ((AttackTriggerAction *)attack)->fireMode = 1;
        if (info->flags & 0x20) player->zoomed = 0;
        if (!Player_HasAmmoForMode(player, player->selectedWeapon)) {
            player->requestedWeapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
    }
    if ((player->actionFlags & 0x4000) && player->selectedWeapon < 18 && can_toggle_mode(player)) {
        if (((AttackTriggerAction *)attack)->fireMode == 1) {
            ((AttackTriggerAction *)attack)->fireMode = 2;
            if (!Player_HasAmmoForMode(player, player->selectedWeapon)) {
                G_SoundFlat(3405);
                if (((uintptr_t)(player->view))) {
#line 181
                    Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(player->view)),
#line 182
                                                     ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_gameSettings.language))),
                                                     Player_GetPlayerIndex(&g_gameSession.menu[0], player), 1.0f);
                }
                ((AttackTriggerAction *)attack)->fireMode = 1;
            } else if (info->flags & 0x20) {
                player->zoomed = 1;
            }
        } else {
            ((AttackTriggerAction *)attack)->fireMode = 1;
            if (info->flags & 0x20) player->zoomed = 0;
        }
    }
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !(((LevelActor *)actor)->flags & 0x400)) {
        Actor_RequestActorState(actor, attack, action);
    }
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"


extern s16 Weaponai_FindNextUsableWeapon(void *player);












/* The PAL copy of Weapon_UpdateIdleWeaponSelection: the weapon switch and the idle request are two calls here. */
void Weaponai_UpdateAfterAmmoModeChange(LevelActor *levelActor, void *weaponSlot) {
    s32 state;
    void *actor;
    CGameStatus *audio;
    s32 mode;

    actor = levelActor->behavior.animation;
    state = g_weaponActionRecords[((SharedPlayer *)actor)->actionState].action;
    if ((s8)((Dest *)weaponSlot)->busy != 0) {
        if (Player_HasAmmoForMode(actor, ((SharedPlayer *)actor)->selectedWeapon) == 0) {
            if (((Dest *)weaponSlot)->fireMode == 2) {
                ((Dest *)weaponSlot)->fireMode = 1;
                if (Player_HasAmmoForMode(actor, ((SharedPlayer *)actor)->selectedWeapon) == 0) {
                    ((SharedPlayer *)actor)->requestedWeapon = Weaponai_FindNextUsableWeapon(actor);
                }
            }
        }
    }
    Playerai_EndHeldAlternateFire(actor);
    ((SharedPlayer *)actor)->zoom = 0;
    if (((SharedPlayer *)actor)->controller != 0) {
        ((ControllerProfile *)((SharedPlayer *)actor)->controller)->effectPool.baseLevel = 0.0f;
    }
    ((Dest *)weaponSlot)->fireCounter = 0;

    audio = &g_gameSettings.counters;
    if ((audio->m_bFragTagOn != 0) &&
        (((SharedPlayer *)actor)->record->transientFlag != 0)) {
        if (((SharedPlayer *)actor)->actionFlags & 0x2000) {
            mode = audio->m_nFragTagSkin;
            switch (mode) {
            case 0:
                G_SoundAt(6305, ((SharedPlayer *)actor)->actor.position0, -1);
                break;
            case 1:
                G_SoundAt(6505, ((SharedPlayer *)actor)->actor.position0, -1);
                break;
            case 2:
                G_SoundAt(6405, ((SharedPlayer *)actor)->actor.position0, -1);
                break;
            }
        }
    } else if ((state != 1) && (state != 7) &&
               ((s8)((Dest *)weaponSlot)->busy != 0)) {
        Weaponai_ApplyWeaponSwitch(levelActor, weaponSlot);
        Actor_RequestActorState(levelActor, weaponSlot, 0);
    }
}
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */

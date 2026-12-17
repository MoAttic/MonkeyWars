#include "PORT/STORAGE_VIEW.H"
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
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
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
/* AttackTrigger* are unresolved canonical player/actor/control/attack types. */







extern s32 Player_GetProfileAchievementFlag(void *, int);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, s32, f32);










typedef struct AttackTriggerPlayer AttackTriggerPlayer;
typedef struct AttackTriggerActor AttackTriggerActor;
typedef struct AttackTriggerControl AttackTriggerControl;
typedef struct AttackTriggerAction AttackTriggerAction;
#if __SIZEOF_POINTER__ > 4
struct AttackTriggerPlayer {
    char pad0[0x5D4];
    s32 playerIndex;
    char pad5D4[0x5DC - 0x5D4 - sizeof(s32)];
    N64cGuestPtr camera;
    char pad5DC[0x62E - 0x5DC - 4];
    s16 weaponMode;
    char pad62E[0x6AC - 0x62E - sizeof(s16)];
    s32 inputFlags;
    char pad6AC[0x11D8 - 0x6AC - sizeof(s32)];
    f32 cooldown;
    char pad11D8[0x1450 - 0x11D8 - sizeof(f32)];
    s32 computerControlled;
    char pad1450[0x1454 - 0x1450 - sizeof(s32)];
    N64cGuestPtr control;
};
#else
#line 49
struct AttackTriggerPlayer {
    char pad0[0x5D4];
    s32 playerIndex;
    char pad5D4[0x5DC - 0x5D4 - sizeof(s32)];
    void* camera;
    char pad5DC[0x62E - 0x5DC - sizeof(void*)];
    s16 weaponMode;
    char pad62E[0x6AC - 0x62E - sizeof(s16)];
    s32 inputFlags;
    char pad6AC[0x11D8 - 0x6AC - sizeof(s32)];
    f32 cooldown;
    char pad11D8[0x1450 - 0x11D8 - sizeof(f32)];
    s32 computerControlled;
    char pad1450[0x1454 - 0x1450 - sizeof(s32)];
    char* control;
};
#endif
#if __SIZEOF_POINTER__ > 4
struct AttackTriggerActor {
    char pad0[0x100];
    s32 flags;
    char pad100[0x1D8 - 0x100 - sizeof(s32)];
    N64cGuestPtr player;
};
#else
#line 65
struct AttackTriggerActor {
    char pad0[0x100];
    s32 flags;
    char pad100[0x1D8 - 0x100 - sizeof(s32)];
    char* player;
};
#endif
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

    if (((AttackTriggerPlayer *)(player))->cooldown > 0.0f) {
        return 0;
    }
    if (((AttackTriggerPlayer *)(player))->computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((AttackTriggerPlayer *)(player))->playerIndex], ((AttackTriggerPlayer *)(player))->weaponMode);
    if (ammo == 0) {
        SoundElement_PlayFlatSound(3405);
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(((AttackTriggerPlayer *)(player))->camera, void *) != 0) {
#else
#line 98
        if (((AttackTriggerPlayer *)(player))->camera != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, GUEST_GET(((AttackTriggerPlayer *)(player))->camera, void *), GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *),
#else
#line 99
            Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, ((AttackTriggerPlayer *)(player))->camera, GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *),
#endif
                          Player_GetPlayerIndex(&g_playerViewRenderContext, player), g_alternateFireMessageDuration);
        }
    }
    return ammo;
}

s32 Weaponai_TryRequestFiringState(void *actor, void *attack) {
    char *player;
    s32 trigger;
    char *control;

#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(((AttackTriggerActor *)(actor))->player, char *);
#else
#line 111
    player = ((AttackTriggerActor *)(actor))->player;
#endif
    if (((AttackTriggerPlayer *)(player))->cooldown > g_weaponTriggerCooldownLimit) {
        return 0;
    }
    if ((((AttackTriggerActor *)(actor))->flags & 0x300000) && ((AttackTriggerPlayer *)(player))->computerControlled != 0) {
#if __SIZEOF_POINTER__ > 4
        control = GUEST_GET(((AttackTriggerPlayer *)(player))->control, char *);
#else
#line 116
        control = ((AttackTriggerPlayer *)(player))->control;
#endif
        trigger = ((AttackTriggerControl *)(control))->fireRequested;
        ((AttackTriggerControl *)(control))->fireRequested = 0;
    } else {
        trigger = ((AttackTriggerPlayer *)(player))->inputFlags & 0x2000;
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

extern unsigned char g_weaponActionRecords[];
#define g_weaponActionRecords STORAGE_VIEW(g_weaponActionRecords, s16 [])
/* Updates alternate fire, falling back to another weapon when neither mode has
 * ammunition. Reports unavailable modes, preserves the selected action captured
 * on entry, then processes the attack trigger. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
typedef struct AlternateModeInfo { u8 pad0[0x14]; u32 flags; } AlternateModeInfo;
/* The adjacent exact can_fire supplies the same readiness check; this call site
 * owns its distinct message-duration literal and localized European strings. */
static inline s32 can_toggle_mode(Player *player) {
    s32 allowed;
    if (player->cooldown > 0.0f) return 0;
    if (player->computer != 0) return 1;
    if (g_gameSettings.controllerMode != 1) return 1;
    allowed = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[player->slot], player->selectedAction);
    if (allowed == 0) {
        SoundElement_PlayFlatSound(3405);
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(player->camera)) {
#else
#line 152
        if (player->camera) {
#endif
#line 153
#if __SIZEOF_POINTER__ > 4
            Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, GUEST_GET(player->camera, void *), GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *),
#else
#line 153
            Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, player->camera, GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *),
#endif
#line 154
                                             Player_GetPlayerIndex(&g_playerViewRenderContext, player), 1.0f);
        }
    }
    return allowed;
}
void Weaponai_UpdateAlternateFire(void *actor, void *attack) {
#if __SIZEOF_POINTER__ > 4
    Player *player = (Player *)GUEST_GET(((AttackTriggerActor *)actor)->player, char *);
#else
#line 160
    Player *player = (Player *)((AttackTriggerActor *)actor)->player;
#endif
    s32 action = g_weaponActionRecords[player->pose * 12];
#if __SIZEOF_POINTER__ > 4
    AlternateModeInfo *info = (AlternateModeInfo *)GUEST_GET(g_weaponInfoByType[player->selectedAction], void *);
#else
#line 162
    AlternateModeInfo *info = (AlternateModeInfo *)g_weaponInfoByType[player->selectedAction];
#endif
    if (!Player_HasAmmoForMode(player, player->selectedAction)) {
        if (((AttackTriggerAction *)attack)->fireMode != 2) {
            player->weapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
        ((AttackTriggerAction *)attack)->fireMode = 1;
        if (info->flags & 0x20) player->state7E8 = 0;
        if (!Player_HasAmmoForMode(player, player->selectedAction)) {
            player->weapon = Weaponai_FindNextUsableWeapon(player);
            return;
        }
    }
    if ((player->actionFlags & 0x4000) && player->selectedAction < 18 && can_toggle_mode(player)) {
        if (((AttackTriggerAction *)attack)->fireMode == 1) {
            ((AttackTriggerAction *)attack)->fireMode = 2;
            if (!Player_HasAmmoForMode(player, player->selectedAction)) {
                SoundElement_PlayFlatSound(3405);
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(player->camera)) {
#else
#line 180
                if (player->camera) {
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
                    Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, GUEST_GET(player->camera, void *),
#else
#line 181
                    Gsky_PostTargetedScreenMessage(&g_playerViewRenderContext.object, player->camera,
#endif
#line 182
                                                     GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText[0], g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_playerViewRenderContext.game.language), void *),
                                                     Player_GetPlayerIndex(&g_playerViewRenderContext, player), 1.0f);
                }
                ((AttackTriggerAction *)attack)->fireMode = 1;
            } else if (info->flags & 0x20) {
                player->state7E8 = 1;
            }
        } else {
            ((AttackTriggerAction *)attack)->fireMode = 1;
            if (info->flags & 0x20) player->state7E8 = 0;
        }
    }
    if (Weaponai_TryRequestFiringState(actor, attack) == 0 && !(((AttackTriggerActor *)actor)->flags & 0x400)) {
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


extern s16 g_weaponActionRecords[];
extern s16 Weaponai_FindNextUsableWeapon(void *player);
extern s32 SoundElement_PlaySoundAtPosition(s16 track, CVector3 position, s32 emitterKey, s32 ownerId);












/* The PAL copy of Weapon_UpdateIdleWeaponSelection: the weapon switch and the idle request are two calls here. */
void Weaponai_UpdateAfterAmmoModeChange(LevelActor *levelActor, void *weaponSlot) {
    s32 state;
    void *actor;
    CGameStatus *audio;
    s32 mode;

    actor = levelActor->controller;
    state = *(s16 *)((char *)g_weaponActionRecords +
                     (((Shared_ActorView *)actor)->action * sizeof(struct WeaponActionRecord)));
    if ((s8)((Dest *)weaponSlot)->count != 0) {
        if (Player_HasAmmoForMode(actor, ((Shared_ActorView *)actor)->selectedAction) == 0) {
            if (((Dest *)weaponSlot)->fireMode == 2) {
                ((Dest *)weaponSlot)->fireMode = 1;
                if (Player_HasAmmoForMode(actor, ((Shared_ActorView *)actor)->selectedAction) == 0) {
                    ((Shared_ActorView *)actor)->nextWeapon = Weaponai_FindNextUsableWeapon(actor);
                }
            }
        }
    }
    Playerai_EndHeldAlternateFire(actor);
    ((Shared_ActorView *)actor)->marker.word = 0;
    ((WeaponAnimationState *)((Shared_ActorView *)actor)->controller)->speed = 0;
    ((Dest *)weaponSlot)->fireCounter = 0;

    audio = &g_gameSettings.counters;
    if ((audio->m_bFragTagOn != 0) &&
        (((Shared_ActorView *)actor)->controls->transientFlag != 0)) {
        if (((Shared_ActorView *)actor)->unk_0x06B0 & 0x2000) {
            mode = audio->m_nFragTagSkin;
            switch (mode) {
            case 0:
                SoundElement_PlaySoundAtPosition(6305,
                              ((Shared_ActorView *)actor)->position.vector,
                              (s32)&((Player *)actor)->pos, -1);
                break;
            case 1:
                SoundElement_PlaySoundAtPosition(6505,
                              ((Shared_ActorView *)actor)->position.vector,
                              (s32)&((Player *)actor)->pos, -1);
                break;
            case 2:
                SoundElement_PlaySoundAtPosition(6405,
                              ((Shared_ActorView *)actor)->position.vector,
                              (s32)&((Player *)actor)->pos, -1);
                break;
            }
        }
    } else if ((state != 1) && (state != 7) &&
               ((s8)((Dest *)weaponSlot)->count != 0)) {
        Weaponai_ApplyWeaponSwitch(levelActor, weaponSlot);
        Actor_RequestActorState(levelActor, weaponSlot, 0);
    }
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_AI_WEAPONAI_WEAPON_UPDATEALTERNATEFIRE_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_AI_WEAPONAI_WEAPON_UPDATEALTERNATEFIRE_C.H"
#endif
#endif
/* end of guest layout checks */

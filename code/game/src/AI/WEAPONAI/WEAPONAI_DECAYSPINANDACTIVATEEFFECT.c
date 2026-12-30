#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU.H"
#include "COMMON/LONE/WEAPON_LOCKED_NOTICE_TEXT_EU_X.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"

/* Runs a spinning weapon's barrel for its holder at 0x1D8: unless the weapon is in state 4 the spin
   speed at 0x128 decays, the spin angle at 0x124 advances by twice the speed per frame, and the
   holder's model animation speed at 0x168 follows the spin speed, capped at 1; while the fire input
   0x4000 is held and the holder is not stunned, a single player game (g_gameControllerMode) without infinite
   ammunition at 0x1450 checks the ammunition through Player_GetProfileAchievementFlag and, when it is empty, clicks
   (sound 0xD4D) and shows the empty message on the holder's view; with ammunition and a loaded
   weapon at 0x5F6 it plays the wind-up sound 0x7BC unless already firing, sets the firing flags
   0x18400 and restarts the firing timer at 0x1230 at 25. Written with the fire check as the static
   helper shared with Weaponai_TryEnterAlternateStateEight. */
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
#endif
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "WEAPONS/WEAPONAI_DECAYSPINANDACTIVATEEFFECT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_TIME_SCALE.H"

extern s32 Player_GetProfileAchievementFlag(void *, int);
extern s32 Player_GetPlayerIndex(void *, void *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, intptr_t, f32);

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
#line 51
            Gsky_PostTargetedScreenMessage(g_gameSession.players, ((void *)(((SharedPlayer *)(void *)(player))->view)), ((void *)(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex))), Player_GetPlayerIndex(&g_gameSession.menu[0], player),
#line 52
                          1.0f);
        }
    }
    return ammo;
}
void Weaponai_DecaySpinAndActivateEffect(LevelActor *actor, struct Dest *weapon) {
    char *player;
    char *model;
    player = ((char *)(actor->behavior.animation));
    const f32 frameStep = Player_WeaponFrameStep((const SharedPlayer *)(void *)player, g_frameElapsedTime);
#line 61
    if (weapon->state != 4) {
        weapon->charge = Graphu64_DecayToZero(weapon->charge, 0.013613569f, frameStep);
    }
    weapon->pitch += weapon->charge * frameStep * 2.0f;
    model = ((char *)(((SharedPlayer *)(void *)(player))->controller));
#line 66
    if (model != 0) {
        if (!(weapon->charge < 0.0f ? 1.0f < -weapon->charge * 1.7904929f
                                                       : 1.0f < weapon->charge * 1.7904929f)) {
            if (weapon->charge < 0.0f) {
                ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = -weapon->charge * 1.7904929f;
            } else {
                ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = weapon->charge * 1.7904929f;
            }
        } else {
            ((ControllerProfile *)(void *)(model))->effectPool.baseLevel = 1.0f;
        }
    }
    if (((u32)((SharedPlayer *)(void *)(player))->inputFlags & 0x4000u) && can_fire(player) && ((SharedPlayer *)(void *)(player))->ammo[1] > 0) {
        if (!((u32)((SharedPlayer *)(void *)(player))->fxFlags & 0x18400u)) {
            G_SoundFlat(1980);
        }
        ((SharedPlayer *)(void *)(player))->fxFlags = ((u32)((SharedPlayer *)(void *)(player))->fxFlags | 0x18400u);
        ((SharedPlayer *)(void *)(player))->fxTime = 25.0f;
    }
}

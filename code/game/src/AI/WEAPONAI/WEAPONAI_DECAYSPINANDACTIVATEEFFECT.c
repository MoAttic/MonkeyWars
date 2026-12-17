#include "PORT/STORAGE_VIEW.H"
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
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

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
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, char[])
extern s32 g_weaponLockedNoticeText;
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "WEAPONS/WEAPONAI_DECAYSPINANDACTIVATEEFFECT.H"

extern s32 Player_GetProfileAchievementFlag(void *, int);
extern s32 Player_GetPlayerIndex(void *, void *);
extern void Gsky_PostTargetedScreenMessage(void *, void *, void *, s32, f32);

static inline s32 can_fire(char *player) {
    s32 ammo;
    if (((SharedPlayer *)(player))->views5E8.view11D8_147.jumpCooldown > 0.0f) {
        return 0;
    }
    if (((SharedPlayer *)(player))->views1450.view1450_0.computerControlled != 0) {
        return 1;
    }
    if (g_gameSettings.controllerMode != 1) {
        return 1;
    }
    ammo = Player_GetProfileAchievementFlag(&g_localPlayerProfiles[((SharedPlayer *)(player))->views1C.view5D4_45.playerIndex * 400], ((SharedPlayer *)(player))->views5E8.view62E_13.selectedWeapon);
    if (ammo == 0) {
        SoundElement_PlayFlatSound(3405);
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(((SharedPlayer *)(player))->views5DC.view5DC_0.messageCamera)!= 0) {
#else
#line 50
        if (((SharedPlayer *)(player))->views5DC.view5DC_0.messageCamera != 0) {
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, GUEST_GET(((SharedPlayer *)(player))->views5DC.view5DC_0.messageCamera, void *), GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *), Player_GetPlayerIndex(g_playerViewRenderContext, player),
#else
#line 51
            Gsky_PostTargetedScreenMessage(&g_frontendScreenStatus, ((SharedPlayer *)(player))->views5DC.view5DC_0.messageCamera, GUEST_PTR(RW_LOCALIZED_TEXT(g_weaponLockedNoticeText, g_weaponLockedNoticeTextEu, g_weaponLockedNoticeTextEuX, g_languageIndex), void *), Player_GetPlayerIndex(g_playerViewRenderContext, player),
#endif
#line 52
                          1.0f);
        }
    }
    return ammo;
}
void Weaponai_DecaySpinAndActivateEffect(Shared_Actor *actor, WeaponFireState *weapon) {
    char *player;
    char *model;
#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(actor->entity, char *);
#else
#line 60
    player = actor->entity;
#endif
#line 61
    if (weapon->variant != 4) {
        weapon->spin = Graphu64_DecayToZero(weapon->spin, 0.013613569f);
    }
    weapon->spinStep += weapon->spin * g_frameElapsedTime * 2.0f;
#if __SIZEOF_POINTER__ > 4
    model = GUEST_GET(((SharedPlayer *)(player))->views5E8.view698_37.emitter, char *);
#else
#line 65
    model = ((SharedPlayer *)(player))->views5E8.view698_37.emitter;
#endif
#line 66
    if (!(weapon->spin < 0.0f ? 1.0f < -weapon->spin * 1.7904929f
                                                   : 1.0f < weapon->spin * 1.7904929f)) {
        if (weapon->spin < 0.0f) {
            ((WeaponAnimationState *)(model))->speed = -weapon->spin * 1.7904929f;
        } else {
            ((WeaponAnimationState *)(model))->speed = weapon->spin * 1.7904929f;
        }
    } else {
        ((WeaponAnimationState *)(model))->speed = 1.0f;
    }
    if ((((SharedPlayer *)(player))->views5E8.view6AC_45.inputFlags & 0x4000) && can_fire(player) && ((SharedPlayer *)(player))->views5E8.chargeView.charge > 0) {
        if (!(((SharedPlayer *)(player))->views122C.view122C_2.options & 0x18400)) {
            SoundElement_PlayFlatSound(1980);
        }
        ((SharedPlayer *)(player))->views122C.view122C_2.options |= 0x18400;
        ((SharedPlayer *)(player))->fxTime = 25.0f;
    }
}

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
#include "WEAPONS/ALTERNATE_FIRE.H"


void Weaponai_DecaySpinAndActivateEffect(LevelActor *actor, struct Dest *weapon) {
    SharedPlayer *player;
    ControllerProfile *model;
    player = (SharedPlayer *)(actor->behavior.animation);
    const f32 frameStep = Player_WeaponFrameStep(player, g_frameElapsedTime);
#line 61
    if (weapon->state != 4) {
        weapon->charge = Graphu64_DecayToZero(weapon->charge, 0.013613569f, frameStep);
    }
    weapon->pitch += weapon->charge * frameStep * 2.0f;
    model = (ControllerProfile *)(player->controller);
#line 66
    if (model != 0) {
        if (!(weapon->charge < 0.0f ? 1.0f < -weapon->charge * 1.7904929f
                                                       : 1.0f < weapon->charge * 1.7904929f)) {
            if (weapon->charge < 0.0f) {
                model->effectPool.baseLevel = -weapon->charge * 1.7904929f;
            } else {
                model->effectPool.baseLevel = weapon->charge * 1.7904929f;
            }
        } else {
            model->effectPool.baseLevel = 1.0f;
        }
    }
    if (((u32)player->inputFlags & 0x4000u) && Weapon_MayFireAlternate(player, 1.0f) && player->ammo[1] > 0) {
        if (!((u32)player->fxFlags & 0x18400u)) {
            G_SoundFlat(1980);
        }
        player->fxFlags = ((u32)player->fxFlags | 0x18400u);
        player->fxTime = 25.0f;
    }
}

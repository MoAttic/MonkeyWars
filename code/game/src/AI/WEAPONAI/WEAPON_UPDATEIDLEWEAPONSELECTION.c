#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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

/* 800C3144.CPP */

/* 8022F3E8_6.CPP */

extern int Weaponai_FindNextUsableWeapon(void *player);

void Weapon_UpdateIdleWeaponSelection(LevelActor *levelActor, struct Dest *weaponFireState) {
    s32 state;
    void *actor;
    CGameStatus *audio;
    s32 mode;

    actor = ((void *)(levelActor->behavior.animation));
#line 31
    state = g_weaponActionRecords[((SharedPlayer *)actor)->actionState].action;
    if ((s8)((Dest *)weaponFireState)->busy != 0) {
        if (Player_HasAmmoForMode(actor, ((SharedPlayer *)actor)->selectedWeapon) == 0) {
            if (((Dest *)weaponFireState)->fireMode == 2) {
                ((Dest *)weaponFireState)->fireMode = 1;
                if (Player_HasAmmoForMode(actor, ((SharedPlayer *)actor)->selectedWeapon) == 0) {
                    ((SharedPlayer *)actor)->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(actor);
                }
            }
        }
    }
    Playerai_EndHeldAlternateFire(actor);
    ((SharedPlayer *)actor)->zoom = 0;
    if (((SharedPlayer *)actor)->controller != 0) {
        ((ControllerProfile *)((SharedPlayer *)actor)->controller)->effectPool.baseLevel = 0.0f;
    }
#line 45
    ((Dest *)weaponFireState)->fireCounter = 0;

    audio = &g_gameSettings.counters;
    if ((audio->m_bFragTagOn != 0) &&
        (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->fragTagEnabled != 0)) {
#line 50
        if ((u32)((SharedPlayer *)actor)->actionFlags & 0x2000u) {
            mode = audio->m_nFragTagSkin;
            switch (mode) {
            case 0:
                G_SoundAt(6305, ((SharedPlayer *)actor)->actor.position0, -1);
#line 57
                break;
            case 1:
                G_SoundAt(6505, ((SharedPlayer *)actor)->actor.position0, -1);
#line 62
                break;
            case 2:
                G_SoundAt(6405, ((SharedPlayer *)actor)->actor.position0, -1);
#line 67
                break;
            default:
                break;
            }
        }
    } else if ((state != 1) && (state != 7) &&
               ((s8)((Dest *)weaponFireState)->busy != 0)) {
        Weaponai_InitializeSwitchAndRequestIdle(levelActor, weaponFireState);
    }
}

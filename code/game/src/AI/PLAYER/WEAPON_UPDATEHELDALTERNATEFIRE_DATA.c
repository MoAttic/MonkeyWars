#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/PLAYER/WEAPON_UPDATEHELDALTERNATEFIRE_DATA.H"

/* 8022AE90_10.CPP */
void Playerai_BeginHeldAlternateFire(struct SharedPlayer *actor) {
    if (actor->marker == 0) {
        Player_SetPlayerState(actor, actor, 39);
        actor->marker = 1;
        actor->markerState = 0;
    }
}

/* 8022AE90_11.CPP */
void Playerai_EndHeldAlternateFire(void *actorState) {
    SharedPlayer *actor = actorState;
    if (actor->marker != 0) {
        if (actor->health != 0) {
            Player_SetPlayerState(actor, actor, 2);
        }
        actor->marker = 0;
        actor->markerState = 0;
    }
}

/** Read the global word at VRAM 0x80145048. */

int Playerai_GetPlayerCount(void) {
    return g_gameSession.menu[0].count;
}

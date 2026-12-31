#ifndef AI_PLAYER_PLAYERAI_SHARED_H
#define AI_PLAYER_PLAYERAI_SHARED_H

/* Player steps that the units under PLAYER and PLAYERAI both run. They are inline so that each unit links alone. */

#include <stdbool.h>

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "FX/CONTPAD_INITCONTROLLERINPUT.H"
#include "PORT/PLAYER_EYE.H"

/* Reads the controller profile of a player and stills all of its motion, with the motion at the given scale. */
static inline void Playerai_ResetMotionState(SharedPlayer *player, f32 scale) {
    void *attributes;

    if (player->computerControlled != 0 || player->playerIndex < 0 || player->playerIndex >= IN_PLAYERS) {
        attributes = g_botControllerProfile;
    } else {
        attributes = &g_controllerProfiles[(s32)player->playerIndex];
    }
    ContPad_InitControllerInput(player->tuning, attributes);
    player->movementSpeed = 0;
    player->sideSpeed = 0;
    player->verticalSpeed = 0;
    player->lastVerticalSpeed = 0;
    player->onGround = 1;
    player->forwardBoostSpeed = 0;
    player->boostStrength = 0;
    player->boostCooldown = 0;
    player->jumpDelay = 0;
    player->bobStrength = 0;
    player->bobSpeed = 0;
    player->locked = 0;
    player->frozen = 0;
    player->viewPitch = 0;
    player->state70C = 0;
    player->state710 = 0;
    player->state714 = 0;
    player->pitch = 0;
    player->kickPitch = 0;
    player->strideRoll = 0;
    player->sway[0] = 0;
    player->sway[1] = 0;
    player->sway[2] = 0;
    player->weaponOffset.x = 0;
    player->weaponOffset.y = Playerai_GetObjectOwnerHeight(player);
    player->weaponOffset.z = 0;
    player->velocity.x = player->velocity.y = player->velocity.z = 0;
    player->velocityScale = scale;
    player->cameraHeightOffset = 0;
    Player_EyeReset(player);
    player->movementRate = scale;
    player->movementPosition = player->actor.position0;
    player->previousTargetPosition = player->actor.position0;
}

/* Says whether one of the classes a weapon fires, up to the first missing one, is of this type. */
static inline bool Playerai_ClassesContain(const WeaponRecordClasses *classes, bool ownClasses, s32 classType) {
    const void *entries[3];
    for (s32 i = 0; i < 3; i++) {
        entries[i] = classes->computerClasses[i];
    }
    if (ownClasses) {
        entries[0] = classes->weaponClass;
        entries[1] = classes->alternateClass;
        entries[2] = classes->thirdClass;
    }
    for (s32 i = 0; i < 3 && entries[i] != 0; i++) {
        if (((const s16 *)entries[i])[2] == classType) {
            return true;
        }
    }
    return false;
}

#endif

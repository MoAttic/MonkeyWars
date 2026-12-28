#ifndef COMMON_PLAYER_ACTION_STATE_H
#define COMMON_PLAYER_ACTION_STATE_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/CCOLLISIONINFO2_T.H"

/* One player state: its enter and update handlers, the collision response the player moves with and its timing. */
struct ActionState {
    PlayerStateCallback *enter;
    PlayerStateUpdate *update;
    CCollisionInfo2_t *collisionInfo;
    int timing[3];
};
extern struct ActionState g_playerActionStateHandlers[];
extern struct ActionState g_playerSpecialAnimationTable[];
#endif

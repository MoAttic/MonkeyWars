#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "GFX/TEXT/PLAYER_CAMERA_CALLBACK.H"


s32 Playerai_TryEnterMotionFlagState(void *player, void *bodyActor) {
    s16 state = ((SharedPlayer *)player)->actionState;
    s32 blocked;

    if ((state == 21) || (state == 19) || (state == 20)) {
        blocked = 1;
    } else {
        blocked = 0;
    }
    if (blocked == 0) {
        if (((u32)((LevelActor *)bodyActor)->motionState & 0x20000u) == 0) {
            return 0;
        }
        if (((SharedPlayer *)player)->actionState == 13) {
            return 0;
        }
        if (((SharedPlayer *)player)->actionState == 14) {
            return 0;
        }
        Player_SetPlayerState(player, bodyActor, 13);
        return 1;
    }
    return 0;
}

s32 Playerai_TryEnterBodyFlagState(void *player, void *bodyActor) {
    s16 state = ((SharedPlayer *)player)->actionState;
    s32 blocked;
    s32 flags;

    if ((state == 21) || (state == 19) || (state == 20)) {
        blocked = 1;
    } else {
        blocked = 0;
    }
    if (blocked == 0) {
        if ((u32)(((MovementDescriptor *)(((LevelActor *)bodyActor)->definition)))->body.header.flags & 1u) {
#line 81
            if (((SharedPlayer *)player)->actionState == 38) {
                return 0;
            }
            if ((u32)((SharedPlayer *)player)->stateTimer & 0x8000u) {
                return 0;
            }
            flags = ((LevelActor *)bodyActor)->motionState;
            if ((u32)flags & 0x80u) {
                goto fire;
            }
        }
        return 0;
    }
    return 0;
fire:
    ((LevelActor *)bodyActor)->motionState = (s32)((u32)flags | 0x100u);
    Player_SetPlayerState(player, bodyActor, 15);
    return 1;
}

s32 Player_TryStartJump(void *player, LevelActor *actor) {
    f32 jumpDelay;

    if (((SharedPlayer *)player)->zoomed == 0) {
        jumpDelay = ((SharedPlayer *)player)->jumpDelay;
        if (!(g_playerJumpInputDelayLimit < jumpDelay)) {
            if (!((u32)actor->motionState & 0xC0000u)) {
                if ((u32)(((MovementDescriptor *)(actor->definition)))->body.header.flags & 2u) {
#line 109
                    if (((u32)((SharedPlayer *)player)->actionFlags & 0x10u) && (((SharedPlayer *)player)->jumpCooldown <= 0.0f)) {
                        Player_SetPlayerState(player, actor, 5);
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

/** Return zero. */
int Player_ReturnZeroStub(void *unused0, void *unused1, s32 *unused2) {
    return 0;
}

void Player_ZeroBodyVelocity(struct SharedPlayer *unusedPlayer, LevelActor *actor) {
    actor->position1.x = 0;
    actor->position1.y = 0;
    actor->position1.z = 0;
}

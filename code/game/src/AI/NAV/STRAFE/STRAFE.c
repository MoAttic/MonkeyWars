#include "COMMON/RUNTIME_DECLARATIONS.H"

/* Runs a computer rider's close attack state: refreshes its view, re-checks line of sight every fourth frame, backs off
   when its target is out of its layer or too close, re-rolls its strafe pattern and steers toward the target. */
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"

#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"




extern s32 g_lightingBufferIndex;

extern void Nav_RunBehaviorHandler(AiController *aiController);
extern s32 Scaled_HasLineOfSight(AiController *, SharedPlayer *);
extern void Scaled_SetBehaviourState(AiController *, s32);
extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *controller);
extern s32 Graphu64_NextRandom(void);
extern f32 Scaled_UpdateDifficultyAimJitter(AiController *aiController);
extern f32 Nav_SteerTowardPoint(AiController *, CVector3 *, f32, f32);
extern s32 Wheel_GetDirectionSector(f32);
extern void Wheel_MeasureWheelClearance(SharedPlayer *, s32);
extern void Portal_DispatchActorBehavior(AiController *controller);
extern s32 Route_GetRouteRelation(char *, s32, s32);


extern void Nav_SteerAlongRoute(AiController *controller), Nav_UpdatePlayerSteering(AiController *controller);
void Nav_UpdatePursuitStrafe(SharedPlayer *actor) {
    s32 mine, theirs, dir, route;
    SharedPlayer *player;
    SharedPlayer *target;
    AiController *brain;
    f32 speed;
    s32 pattern;

    brain = ((AiController *)(((SharedPlayer *)(actor->actor.behavior.animation))->aiController));
    Nav_RunBehaviorHandler(brain);
    player = ((SharedPlayer *)(brain->target));
#line 59
    if (player != 0) {
        if (!((u32)brain->frames & 3U)) {
            brain->visible = Scaled_HasLineOfSight(brain, player);
        }
        brain->frames += 1;
        target = ((SharedPlayer *)(((SharedPlayer *)(brain->target))->actor.behavior.animation));
#line 65
        mine = (s32)((u32)(((SharedPlayer *)(brain->player)))->actor.motionState & 0x3000U);
#line 66
        theirs = ((u32)target->actor.motionState & 0x3000U) != 0;
        if (mine && !theirs) {
            Scaled_SetBehaviourState(brain, 12);
            return;
        }
        route = ((AiController *)(target->aiController))->current;
        if (brain->visible != 0) {
            if (Graphu64_GetSquaredDistance(&target->actor.position0, &(((SharedPlayer *)(brain->player)))->actor.position0) < 360000.0f) {
#line 74
                brain->combat = 3;
                Scaled_SetBehaviourState(brain, 7);
                return;
            }
            speed = Scaled_ScaleCharacterSettingByDifficulty(brain) * 0.4f;
            if (--brain->timer <= 0) {
                brain->timer = Graphu64_NextRandom() % 4 + 12;
                brain->pattern = Graphu64_NextRandom() % 2;
                if (Graphu64_NextRandom() % 2 == 1) {
                    brain->pattern = 2;
                }
            }
            Nav_SteerTowardPoint(brain, &target->actor.position0, 2.0f, Scaled_UpdateDifficultyAimJitter(brain));
            pattern = brain->pattern;
            if (pattern == 0) {
                dir = Wheel_GetDirectionSector(((((SharedPlayer *)(brain->player)))->actor.yaw - 3.1415927f) - 1.5707964f);
#line 90
                player = (((SharedPlayer *)(brain->player)));
#line 91
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
                    (((SharedPlayer *)(brain->player)))->strafe = -speed;
#line 96
                } else {
                    goto halt;
                }
            } else if (pattern == 1) {
                dir = Wheel_GetDirectionSector(((((SharedPlayer *)(brain->player)))->actor.yaw - 3.1415927f) + 1.5707964f);
#line 101
                player = (((SharedPlayer *)(brain->player)));
#line 102
                if ((player->playerIndex % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (brain->clearance[dir] < 100.0f) {
halt:
                    (((SharedPlayer *)(brain->player)))->strafe = 0.0f;
#line 108
                    brain->pattern = 2;
                } else {
                    (((SharedPlayer *)(brain->player)))->strafe = speed;
#line 111
                }
            } else {
                (((SharedPlayer *)(brain->player)))->strafe = 0.0f;
#line 114
            }
            brain->queue[0] = -1;
            Portal_DispatchActorBehavior(brain);
        } else {
            brain->mode = route;
            Nav_SteerAlongRoute(brain);
            Nav_UpdatePlayerSteering(brain);
        }
        if (route != brain->fallback) {
            brain->fallback = route;
            if (Route_GetRouteRelation(&g_navigationGraph, brain->current, route) == 0) {
                Scaled_SetBehaviourState(brain, 1);
            }
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "PORT/STORAGE_VIEW.H"

/* Runs a computer rider's close attack state: refreshes its view, re-checks line of sight every fourth frame, backs off
   when its target is out of its layer or too close, re-rolls its strafe pattern and steers toward the target. */
#include "TYPES.H"
#include "COMMON/BRAIN.H"

#include "COMMON/VECTOR3.H"

struct Brain;

#if __SIZEOF_POINTER__ > 4
typedef struct Actor {
    char pad0[8];
    CVector3 pos;
    char pad14[0x24];
    s32 flags;
    char pad3C[0x30];
    f32 yaw;
    char pad70[0x168];
    N64cGuestPtr self;
    char pad1DC[0x3F8];
    s32 slot;
    char pad5D8[0xCC];
    f32 strafe;
    f32 forward; s32 w6AC,buttons; char pad6B4[0xDA0];
    N64cGuestPtr brain;
} Actor;
#else
#line 11
typedef struct Actor {
    char pad0[8];
    CVector3 pos;
    char pad14[0x24];
    s32 flags;
    char pad3C[0x30];
    f32 yaw;
    char pad70[0x168];
    struct Actor *self;
    char pad1DC[0x3F8];
    s32 slot;
    char pad5D8[0xCC];
    f32 strafe;
    f32 forward; s32 w6AC,buttons; char pad6B4[0xDA0];
    struct Brain *brain;
} Actor;
#endif



extern s32 g_lightingBufferIndex;
extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, char [])

extern void Nav_RunBehaviorHandler(Brain *aiController);
extern s32 Scaled_HasLineOfSight(Brain *, Actor *);
extern void Scaled_SetBehaviourState(Brain *, s32);
extern f32 Graphu64_GetSquaredDistance(CVector3 *, CVector3 *);
extern f32 Scaled_ScaleCharacterSettingByDifficulty(Brain *controller);
extern s32 Graphu64_NextRandom(void);
extern f32 Scaled_UpdateDifficultyAimJitter(Brain *aiController);
extern f32 Nav_SteerTowardPoint(Brain *, CVector3 *, f32, f32);
extern s32 Wheel_GetDirectionSector(f32);
extern void Wheel_MeasureWheelClearance(Actor *, s32);
extern void Portal_DispatchActorBehavior(Brain *controller);
extern s32 Route_GetRouteRelation(char *, s32, s32);


extern void Nav_SteerAlongRoute(Brain *controller), Nav_UpdatePlayerSteering(Brain *controller);
void Nav_UpdatePursuitStrafe(Actor *actor) {
    s32 mine, theirs, dir, route;
    Actor *player;
    Actor *target;
    Brain *brain;
    f32 speed;
    s32 pattern;

#if __SIZEOF_POINTER__ > 4
    brain = GUEST_GET(GUEST_GET(actor->self, struct Actor *)->brain, struct Brain *);
#else
#line 56
    brain = actor->self->brain;
#endif
    Nav_RunBehaviorHandler(brain);
#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(brain->target, Actor *);
#else
#line 58
    player = brain->target;
#endif
#line 59
    if (player != 0) {
        if (!(brain->frames & 3)) {
            brain->visible = Scaled_HasLineOfSight(brain, player);
        }
        brain->frames += 1;
#if __SIZEOF_POINTER__ > 4
        target = GUEST_GET(GUEST_GET(brain->target, Actor *)->self, struct Actor *);
#else
#line 64
        target = brain->target->self;
#endif
#line 65
#if __SIZEOF_POINTER__ > 4
        mine = (GUEST_GET(brain->player, Actor *))->flags & 0x3000;
#else
#line 65
        mine = ((Actor *)brain->player)->flags & 0x3000;
#endif
#line 66
        theirs = (target->flags & 0x3000) != 0;
        if (mine && !theirs) {
            Scaled_SetBehaviourState(brain, 12);
            return;
        }
#if __SIZEOF_POINTER__ > 4
        route = GUEST_GET(target->brain, struct Brain *)->start;
#else
#line 71
        route = target->brain->start;
#endif
        if (brain->visible != 0) {
#if __SIZEOF_POINTER__ > 4
            if (Graphu64_GetSquaredDistance(&target->pos, &(GUEST_GET(brain->player, Actor *))->pos) < 360000.0f) {
#else
#line 73
            if (Graphu64_GetSquaredDistance(&target->pos, &((Actor *)brain->player)->pos) < 360000.0f) {
#endif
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
            Nav_SteerTowardPoint(brain, &target->pos, 2.0f, Scaled_UpdateDifficultyAimJitter(brain));
            pattern = brain->pattern;
            if (pattern == 0) {
#if __SIZEOF_POINTER__ > 4
                dir = Wheel_GetDirectionSector(((GUEST_GET(brain->player, Actor *))->yaw - 3.1415927f) - 1.5707964f);
#else
#line 89
                dir = Wheel_GetDirectionSector((((Actor *)brain->player)->yaw - 3.1415927f) - 1.5707964f);
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
                player = (GUEST_GET(brain->player, Actor *));
#else
#line 90
                player = ((Actor *)brain->player);
#endif
#line 91
                if ((player->slot % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (!(brain->clearance[dir] < 100.0f)) {
#if __SIZEOF_POINTER__ > 4
                    (GUEST_GET(brain->player, Actor *))->strafe = -speed;
#else
#line 95
                    ((Actor *)brain->player)->strafe = -speed;
#endif
#line 96
                } else {
                    goto halt;
                }
            } else if (pattern == 1) {
#if __SIZEOF_POINTER__ > 4
                dir = Wheel_GetDirectionSector(((GUEST_GET(brain->player, Actor *))->yaw - 3.1415927f) + 1.5707964f);
#else
#line 100
                dir = Wheel_GetDirectionSector((((Actor *)brain->player)->yaw - 3.1415927f) + 1.5707964f);
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
                player = (GUEST_GET(brain->player, Actor *));
#else
#line 101
                player = ((Actor *)brain->player);
#endif
#line 102
                if ((player->slot % 2) == g_lightingBufferIndex) {
                    Wheel_MeasureWheelClearance(player, dir);
                }
                if (brain->clearance[dir] < 100.0f) {
halt:
#if __SIZEOF_POINTER__ > 4
                    (GUEST_GET(brain->player, Actor *))->strafe = 0.0f;
#else
#line 107
                    ((Actor *)brain->player)->strafe = 0.0f;
#endif
#line 108
                    brain->pattern = 2;
                } else {
#if __SIZEOF_POINTER__ > 4
                    (GUEST_GET(brain->player, Actor *))->strafe = speed;
#else
#line 110
                    ((Actor *)brain->player)->strafe = speed;
#endif
#line 111
                }
            } else {
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(brain->player, Actor *))->strafe = 0.0f;
#else
#line 113
                ((Actor *)brain->player)->strafe = 0.0f;
#endif
#line 114
            }
            brain->w14 = -1;
            Portal_DispatchActorBehavior(brain);
        } else {
            brain->destination = route;
            Nav_SteerAlongRoute(brain);
            Nav_UpdatePlayerSteering(brain);
        }
        if (route != brain->node) {
            brain->node = route;
            if (Route_GetRouteRelation(g_navigationGraph, brain->start, route) == 0) {
                Scaled_SetBehaviourState(brain, 1);
            }
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_AI_NAV_STRAFE_STRAFE_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_AI_NAV_STRAFE_STRAFE_C.H"
#endif
#endif
/* end of guest layout checks */

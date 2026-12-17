#include "COMMON/ROUTE_CHASE_RECORDS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/APPROACHLOCATION.H"
#include "WEAPONS/CBARREL_CLASSIFYTRACKTARGET.H"

s32 Cbarrel_ClassifyTrackTarget(LevelActor *actor, RouteChaseBot *routeChaseBot, LevelActor *target) {
    void *controller;

    if (routeChaseBot->node == 0) {
        return 6;
    }
    if (target == 0) {
        if (routeChaseBot->routeReady != 0) {
            return 4;
        }
        return 3;
    }
#if __SIZEOF_POINTER__ > 4
    if (target == GUEST_GET(routeChaseBot->target, LevelActor *)) {
#else
#line 22
    if (target == routeChaseBot->target) {
#endif
#line 23
        return 2;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(target->definition, struct ActorDefinitionFlagsView *)->kind == 5) {
#else
#line 25
    if (target->definition->kind == 5) {
#endif
#line 26
        return 5;
    }
    if (target->type == 1615) {
        return 7;
    }
    if (g_world.visibilityEnabled == 0) {
        if (target->flags & 0x300000) {
#if __SIZEOF_POINTER__ > 4
            controller = GUEST_GET(target->controller, void *);
#else
#line 33
            controller = target->controller;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(((Shared_ActorView *)controller)->controllerOwner, LevelActor *)== actor) &&
#else
#line 34
            if ((((Shared_ActorView *)controller)->controllerOwner == actor) &&
#endif
#line 35
                (((Shared_ActorView *)controller)->controllerMode == 2)) {
                return 1;
            }
        }
        if (actor->renderFlags & 2) {
            if (actor->type != 202) {
                return 1;
            }
        }
    }
    return 0;
}

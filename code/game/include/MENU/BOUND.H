#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_BOUND_H
#define MENU_BOUND_H
#include "TYPES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/LEVEL_ACTOR.H"
struct LevelActor;
struct Dest;
struct ActorRenderSettings;
void Bound_DrawActorWithMenuLighting(struct LevelActor *first, struct Dest *second, struct ActorRenderSettings *third);
void Bound_DrawActorWithRedMenuEffect(LevelActor *object, struct Dest *context, struct ActorRenderSettings *lookup);
#endif

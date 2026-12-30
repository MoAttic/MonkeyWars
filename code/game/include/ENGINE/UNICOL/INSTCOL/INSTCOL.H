#ifndef ENGINE_UNICOL_INSTCOL_INSTCOL_H
#define ENGINE_UNICOL_INSTCOL_INSTCOL_H
#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/LEVEL_ACTOR.H"

struct Query;

void CInstanceCollision_BuildSweepQuery(ActorMotion *motion, f32 *queryStorage);
void CInstanceCollision_TraceInteractiveActors(ActorMotion *obj);
void Instcol_TestEntityContact(ActorMotion *motion, struct Query *sweep, LevelActor *entity);
#endif

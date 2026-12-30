#ifndef AI_ENEMIES_TURRETAI_TURRET_TRACKTARGET_H
#define AI_ENEMIES_TURRETAI_TURRET_TRACKTARGET_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJ.H"

struct LevelActor;
struct Dest;

void Turret_Code_ACTIVATE(struct LevelActor *a, struct Dest *b);
void Turret_Setup(LevelActor *actor, Dest *turret);
s32 Turret_TrackTarget(NavActor *actor,Dest *riderState);
#endif

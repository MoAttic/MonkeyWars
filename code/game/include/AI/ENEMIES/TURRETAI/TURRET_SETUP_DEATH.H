#ifndef AI_ENEMIES_TURRETAI_TURRET_SETUP_DEATH_H
#define AI_ENEMIES_TURRETAI_TURRET_SETUP_DEATH_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct LevelActor;
struct Dest;
struct Trigger;

void Turret_Code_DEATH(LevelActor *actor, Dest *state);
void Turret_Code_FIRE(struct LevelActor *actor, struct Dest *state);
void Turret_Code_IDLE(struct LevelActor *actor, struct Dest *state);
void Turret_LinkEffect_MakeVisible(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void Turret_Setup_DEATH(struct LevelActor *actor, struct Dest *state);
#endif

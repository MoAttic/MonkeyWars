#include "PORT/PTR_OPS.H"
#line 1
#ifndef LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#define LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/VECTOR4F.H"
extern void Actionai_SetDrawHandler(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_CopyTrackBytes(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_DisableTrigger(struct Trigger *triggerRecord);
extern void Actionai_InitBreakableMotion(struct LevelActor *levelActor, struct Dest *behavior);
extern int Actionai_UpdateHealthFlag(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_ClearMotionFlags(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_EnableTrigger(struct Trigger *triggerRecord);
extern int Actionai_UpdateTriggerFlag(struct LevelActor *levelActor, struct Dest *behavior);
struct Lookup;
void Actionai_DrawFadedActor(struct LevelActor *levelActor,
                             struct Dest *behavior,
                             struct ActorRenderSettings *settings);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

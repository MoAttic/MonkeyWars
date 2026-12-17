#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#define LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#include "COMMON/OBJRECAT30.H"
#include "COMMON/VECTOR4F.H"
struct ActionTrackCallbackRecord {
    char pad0[0x30];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callbackHook;
#else
#line 7
    Hook * callbackHook;
#endif
#line 8
};
extern void Actionai_SetDrawHandler(void *unused0, void *motionState);
extern void Actionai_CopyTrackBytes(char *ownerRecord, char *eventRecord);
extern void Actionai_DisableTrigger(struct Trigger *trigger);
extern void Actionai_InitBreakableMotion(struct LevelActor *actor, struct ActorMotionState *motionState);
extern s32 Actionai_UpdateHealthFlag(struct LevelActor *actor);
extern void Actionai_ClearMotionFlags(struct LevelActor *object);
extern void Actionai_EnableTrigger(struct Trigger *trigger);
extern s32 Actionai_UpdateTriggerFlag(struct LevelActor *actor);
void Actionai_DrawFadedActor(struct FadedActorRenderView *actor, struct ActionFadeInput *input, struct Lookup *lookup);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

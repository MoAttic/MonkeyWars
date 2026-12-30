#ifndef LINK_LINK_DISPATCHMATCHINGTRIGGERS_H
#define LINK_LINK_DISPATCHMATCHINGTRIGGERS_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/LISTHEADER.H"
extern void Link_ClearActorFlagMask(struct LevelActor *levelActor,
                                    struct Dest *behavior,
                                    struct Trigger *triggerRecord);
extern void Link_SetActorFlagMask(struct LevelActor *levelActor,
                                  struct Dest *behavior,
                                  struct Trigger *triggerRecord);
extern void Link_RequestOwnerTrack(struct LevelActor *levelActor,
                                   struct Dest *behavior,
                                   struct Trigger *triggerRecord);
extern void Link_RequestGlobalTrack(struct Trigger *triggerRecord);
extern void Link_CaptureActorTransform(struct LevelActor *levelActor,
                                       struct Dest *behavior,
                                       struct Trigger *triggerRecord);
extern void Link_DispatchTriggerAudio(struct LevelActor *levelActor,
                                      struct Dest *behavior,
                                      struct Trigger *triggerRecord);
extern void Link_DeactivateActorState(struct LevelActor *levelActor,
                                      struct Dest *behavior,
                                      struct Trigger *triggerRecord);
extern void Link_PlayTriggerSoundCallback(struct LevelActor *levelActor,
                                          struct Dest *behavior,
                                          struct Trigger *triggerRecord);
extern void Link_SelectTriggerMusic(struct Trigger *triggerRecord);
extern void Link_PlayTriggerSound(struct Trigger *triggerRecord);
extern void Link_SetTriggerTrackCallback(struct LevelActor *levelActor,
                                         struct Dest *behavior,
                                         struct Trigger *triggerRecord);
extern void Link_SetTriggerTrack(struct Trigger *triggerRecord);
extern void Link_ClearActorStateBit(struct LevelActor *levelActor,
                                    struct Dest *behavior,
                                    struct Trigger *triggerRecord);
extern void Link_SetActorStateBit(struct LevelActor *levelActor,
                                  struct Dest *behavior,
                                  struct Trigger *triggerRecord);
extern void Link_DispatchMatchingTriggers(Trigger *triggers, s32 count, s32 require, s32 enter, s32 exclude, s32 group, struct SharedPlayer *arg);
extern s32 Link_CheckTriggerMessage(void *trigger, struct SharedPlayer *player);

void Link_DispatchTriggerExit(Record14 *trigger);
#endif

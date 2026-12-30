#ifndef SOUND_PLAYERAI_OFFSETACTORFORSTATE15_H
#define SOUND_PLAYERAI_OFFSETACTORFORSTATE15_H
#include "COMMON/CALLBACK_TYPES.H"
extern void Playerai_UpdateSequence15Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence72RunEndPose(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence20Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence40Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence50Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence13Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence73RunEndPose(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence60Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence60RunEndPose(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence70Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence71RunEndPose(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence12Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence14Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence11Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);
extern void Playerai_UpdateSequence30Wait(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);

#include "TYPES.H"
struct SharedPlayer;
struct LevelActor;
void Playerai_EnterMovingSequenceState(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep);
void Playerai_EnterStoppedSequenceState(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep);
void Playerai_InitializeActorModelEffect(struct SharedPlayer *effectPlayerState, struct LevelActor *sourceActor);
void Playerai_StartPlayerSequence60(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartPlayerSequence71(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartPlayerSequence72(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartPlayerSequence73(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartPlayerSequence74(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence11(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence12(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence13(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence14(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence15(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence20(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence30(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence40(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence50(struct SharedPlayer *player, struct LevelActor *sequenceActor);
void Playerai_StartSequence70(struct SharedPlayer *player, struct LevelActor *sequenceActor);
#endif

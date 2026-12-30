#ifndef AI_PLAYER_PLAYERAI_OFFSETACTORFORSTATE15_DATA_H
#define AI_PLAYER_PLAYERAI_OFFSETACTORFORSTATE15_DATA_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct LevelActor;
struct SharedPlayer;

void Playerai_BeginRoundEndWait(SharedPlayer *widget, struct LevelActor *unusedBodyActor);
void Playerai_RequestTrackFifty(struct SharedPlayer *requestValue, struct LevelActor *unusedBodyActor);
void Playerai_StartSequenceTen(struct SharedPlayer *a, struct LevelActor *b);
void Playerai_UpdateRoundEndViewAngles(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep);
void Playerai_UpdateRoundEndWait(SharedPlayer *player, struct LevelActor *unusedBodyActor, f32 frameStep);
void Playerai_UpdateRunEndTransition(struct SharedPlayer *runEndPlayer, struct LevelActor *unusedBodyActor, f32 unusedFrameStep);
void Playerai_UpdateSequenceWait(void *player, f32 frameStep);
void Playerai_UpdateShortSequenceWait(struct SharedPlayer *player, struct LevelActor *unusedBodyActor, f32 frameStep);
#endif

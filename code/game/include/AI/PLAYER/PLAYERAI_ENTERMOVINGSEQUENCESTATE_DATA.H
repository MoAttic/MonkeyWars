#ifndef AI_PLAYER_PLAYERAI_ENTERMOVINGSEQUENCESTATE_DATA_H
#define AI_PLAYER_PLAYERAI_ENTERMOVINGSEQUENCESTATE_DATA_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

struct LevelActor;

void Playerai_UpdateTravelSequence(SharedPlayer *player, struct LevelActor *body, f32 frameStep);
#endif

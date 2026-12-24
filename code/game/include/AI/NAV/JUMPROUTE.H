#ifndef AI_NAV_JUMPROUTE_H
#define AI_NAV_JUMPROUTE_H
#include "COMMON/CALLBACK_TYPES.H"
#include "AI/SOURCE.H"
struct SharedPlayer;
extern void Nav_UpdateTransientJumpRoute(struct SharedPlayer *sharedPlayer);
void Nav_InitTimedJumpRoute(struct SharedPlayer *sharedPlayer);
#endif

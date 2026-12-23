#ifndef AI_NAV_JUMPROUTE_H
#define AI_NAV_JUMPROUTE_H
#include "AI/SOURCE.H"
struct SharedPlayer;
extern void Nav_UpdateTransientJumpRoute(struct SharedPlayer *player);
void Nav_InitTimedJumpRoute(struct SharedPlayer *player);
#endif

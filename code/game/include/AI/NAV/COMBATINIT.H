#ifndef AI_NAV_COMBATINIT_H
#define AI_NAV_COMBATINIT_H
#include "COMMON/SELF.H"
struct SharedPlayer;
extern void Nav_InitRangedCombat(struct SharedPlayer *actor);
extern void Nav_InitVisiblePursuit(struct SharedPlayer *actor);
#endif

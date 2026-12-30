#ifndef AI_NAV_COMBATINIT_H
#define AI_NAV_COMBATINIT_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/SELF.H"
struct SharedPlayer;
extern void Nav_InitRangedCombat(struct SharedPlayer *sharedPlayer);
extern void Nav_InitVisiblePursuit(struct SharedPlayer *sharedPlayer);

#include "COMMON/SHAREDPLAYER.H"
void Nav_InitCloseCombat(SharedPlayer *actor);
#endif

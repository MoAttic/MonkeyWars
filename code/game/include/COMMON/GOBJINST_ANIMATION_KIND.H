#ifndef COMMON_GOBJINST_ANIMATION_KIND_H
#define COMMON_GOBJINST_ANIMATION_KIND_H

#include "TYPES.H"

/* Picks one animation kind from a list of signed halfword pairs (kind, weight) ended by -1 that the actor can play.
   The answer is a kind number, never a pointer: both the definition and its callers see this one prototype. */
extern s16 Gobjinst_ChooseAvailableAnimationKind(void *actor, s16 *kinds, s32 excludedAnimation);

#endif

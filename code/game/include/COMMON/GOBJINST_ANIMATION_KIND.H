#ifndef COMMON_GOBJINST_ANIMATION_KIND_H
#define COMMON_GOBJINST_ANIMATION_KIND_H

#include "TYPES.H"

/* Picks one animation kind that the actor can play from a list of pairs (kind, weight) ended by the kind -1.
   The answer is a kind number, never a pointer: both the definition and its callers see this one prototype. */
extern s16 Gobjinst_ChooseAvailableAnimationKind(void *actor, const s16 (*choices)[2], s32 excludedAnimation);

#endif

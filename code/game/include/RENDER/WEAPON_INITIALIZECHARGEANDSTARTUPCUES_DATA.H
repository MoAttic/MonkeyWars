#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA_H
#define RENDER_WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA_H
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void Playerai_StopPrimaryAttachedSound(void *);
/** Moves both weapon loops of a player to its camera, or to its body when it has none. */
extern void Playerai_MoveAttachedSounds(const SharedPlayer *player);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
void Playerai_StartSecondaryAttachedSound(SharedPlayer *actor, s32 soundId);
void Playerai_StartTransitionState(void *player, s32 transitionParameter);
#endif

#include "COMMON/LEVEL_ACTOR.H"
#include <stddef.h>
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORREC.H"
#include "TYPES.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BOX_CONTACT.H"
#include "GAME/ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR.H"

extern void ReselectCloseAttack(void *);


s32 Scaled_SetBehaviourState(void *, s32);

s32 Reselect_ChooseWeightedAttackBehavior(void *);

/* The original MIPS preserves a0 for either close-attack update. */
s32 UpdateCloseAttack(void *brainAddress) {
    AiController *brain = brainAddress;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(brain->target)!= 0) {
#else
#line 22
    if (brain->target != 0) {
#endif
#line 23
        if ((u32)(brain->state - 3) < 3U) {
            ReselectCloseAttack(brainAddress);
            return 1;
        }
        Attack_SelectWeightedAttackBehavior(brainAddress);
        return 1;
    }
    return 1;
}

void Attack_SelectWeightedAttackBehavior(void *brainAddress) {
    s32 selectedBehavior;
#if __SIZEOF_POINTER__ > 4
    selectedBehavior = Reselect_ChooseWeightedAttackBehavior(GUEST_PTR((((struct AttackBehaviorDefinitionView *) (GUEST_GET(((struct WeightedAttackSelectionBrainView *) ((s8 *) brainAddress))->actor, s8 *)))->attackDefinitionAddress) + ((ptrdiff_t)offsetof(ActorDefinitionHeader, flags)), void *));
#else
#line 35
    selectedBehavior = Reselect_ChooseWeightedAttackBehavior(GUEST_PTR((((struct AttackBehaviorDefinitionView *) ((s8 *) ((struct WeightedAttackSelectionBrainView *) ((s8 *) brainAddress))->actor))->attackDefinitionAddress) + ((ptrdiff_t)offsetof(ActorDefinitionHeader, flags)), void *));
#endif
#line 36
    (((struct WeightedAttackSelectionBrainView *) ((s8 *) brainAddress))->selectedBehavior) = selectedBehavior;
    Scaled_SetBehaviourState(brainAddress, selectedBehavior);
}

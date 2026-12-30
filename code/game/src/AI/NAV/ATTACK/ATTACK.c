#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORREC.H"
#include "TYPES.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BOX_CONTACT.H"
#include "GAME/ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR.H"
#include "AI/NAV/ATTACK/ATTACK.H"

extern void ReselectCloseAttack(void *);


s32 Scaled_SetBehaviourState(void *, s32);

s32 Reselect_ChooseWeightedAttackBehavior(WeightSource *);

/* The original MIPS preserves a0 for either close-attack update. */
s32 UpdateCloseAttack(void *brainAddress) {
    AiController *brain = brainAddress;
    if (((uintptr_t)(brain->target))!= 0) {
#line 23
        if ((u32)(brain->state - 3) < 3U) {
            ReselectCloseAttack(brainAddress);
            return 1;
        }
        Attack_SelectWeightedAttackBehavior(brain);
        return 1;
    }
    return 1;
}

void Attack_SelectWeightedAttackBehavior(struct AiController *brain) {
    s32 selectedBehavior;
    selectedBehavior = Reselect_ChooseWeightedAttackBehavior((WeightSource *)((SharedPlayer *)brain->player)->actor.definition);
    brain->combat = selectedBehavior;
    Scaled_SetBehaviourState(brain, selectedBehavior);
}

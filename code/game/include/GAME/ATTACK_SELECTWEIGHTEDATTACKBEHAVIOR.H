#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H
#define GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BOX_CONTACT.H"
struct WeightSource {
    char pad[0x2C];
    f32 first;
    f32 second;
    f32 third;
};
struct WeightedAttackSelectionBrainView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 15
    void * actor;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    char pad0[0x230 - 0x0 - sizeof(N64cGuestPtr)];
#else
#line 16
    char pad0[0x230 - 0x0 - sizeof(void*)];
#endif
#line 17
    s32 selectedBehavior;
};
struct AttackBehaviorDefinitionView {
    char pad0[0x18];
    s32 attackDefinitionAddress;
};
extern void Attack_SelectWeightedAttackBehavior(void *brainAddress);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

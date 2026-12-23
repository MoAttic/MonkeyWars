#include "PORT/PTR_OPS.H"
#line 1
#ifndef GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H
#define GAME_ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BOX_CONTACT.H"
/* The attack weights of an actor definition: the common header, the variant fields the selection does not read, then the
 * weight of each of the three attack behaviors. */
struct WeightSource {
    ActorDefinitionHeader header;
    u8 variantFields[0x40 - sizeof(ActorDefinitionHeader)];
    f32 first;
    f32 second;
    f32 third;
};
_Static_assert(offsetof(struct WeightSource, first) == 0x40, "attack weights follow the variant fields");
/* Unused views kept until the forward declarations in the other headers are gone. */
struct AiController;
extern void Attack_SelectWeightedAttackBehavior(struct AiController *brain);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

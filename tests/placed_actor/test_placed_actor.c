/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Placing an actor does not touch its storage before Gobjinst_InitializeActor owns it. The console tested the actor's state
 * bit on the stale word and dropped the answer, and the port once wrote that word (zero in the Enhanced edition, turned
 * end for end in the 1:1 edition) so both builds took one branch. The real function runs here with the callee faked: the
 * storage it hands over holds the stale bytes it had, and the state bit test is never called. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_INPUT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"

extern void Gobjinst_InitializePlacedActor(void *actorStorage, LevelPlacedActorRecord *placement, s32 mode, s32 index);

#define STALE_FLAGS 0x4D544E32

static int initialised;
static s32 flags_handed_over;
static int state_bit_tests;

Shared_World g_world;
f32 g_actorOffsetTransformConstants[4] = {0.0f, 1.0f, 2.0f, 3.0f};

void *Scene_GetActorDefinition(void *world, s32 index) {
    (void)world;
    (void)index;
    return NULL;
}
s32 Scene_GetModelSectionTwoRecord(void *world, s32 index) {
    (void)world;
    (void)index;
    return 0;
}
s32 Rumble_TestActorStateBit(void *world, void *actor) {
    (void)world;
    (void)actor;
    state_bit_tests++;
    return 0;
}
void Gobjinst_InitializeActor(void *actor, u16 kind, u16 variant, s32 id, void *definition, s32 owner, s32 resource,
                              f32 amount, CVector3 position, u8 spawn, CVector3 rotation, CVector3 zero) {
    (void)kind; (void)variant; (void)id; (void)definition; (void)owner; (void)resource; (void)amount;
    (void)position; (void)spawn; (void)rotation; (void)zero;
    initialised++;
    flags_handed_over = ((LevelActor *)actor)->flags;
}

int main(void) {
    static LevelActor actor;
    LevelPlacedActorRecord placement;
    memset(&placement, 0, sizeof placement);
    placement.resource20 = 0xFFFF;
    actor.flags = STALE_FLAGS;
    Gobjinst_InitializePlacedActor(&actor, &placement, 0, 0);
    assert(initialised == 1);
    assert(state_bit_tests == 0);
    assert(flags_handed_over == STALE_FLAGS);
    assert(actor.flags == STALE_FLAGS);
    printf("placed actor: storage untouched before the initialiser\n");
    return 0;
}

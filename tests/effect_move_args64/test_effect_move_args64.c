/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SetN64_UpdateEffectMotionAndBounds moves an effect through Unicol_MoveActorWithCollision, which takes its target as one
   CVector3 by value. On a 64 bit host that record travels in two registers, so a caller that passes three float arguments
   hands the callee x, then a zero, then y. The stub here has the signature of the definition (UNICOL.c), and the effect
   must arrive at it with its own x, y and z (lockstep gate, frame 229). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RESULTS.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void SetN64_UpdateEffectMotionAndBounds(SceneEffect *effect);

#define GUEST_BASE 0x1000u

static struct {
    char low[0x100];
    SceneEffect effect;
} arena;

f32 g_frameElapsedTime = 1.0f;
f32 g_effectDefaultRadius = 2.0f;
char g_primaryCollisionContext, g_secondaryCollisionContext;
ActorDefinitionHeader g_defaultEffectDefinition;
static CVector3 received;
static int moves;

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    if (word == 0xFFFF0000u) return &g_defaultEffectDefinition;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if (host == (const void *)&g_defaultEffectDefinition) return 0xFFFF0000u;
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

void Simpinst_UpdateModelAndScale(SceneEffect *effect) { (void)effect; }

/* the signature of the definition: the target is one record */
s32 Unicol_MoveActorWithCollision(SceneEffect *effect, CVector3 position, void *settings) {
    (void)effect;
    (void)settings;
    received = position;
    moves++;
    return 0;
}

int main(void) {
    SceneEffect *effect = &arena.effect;
    memset(&arena, 0, sizeof arena);
    GUEST_SET(effect->definition, &g_defaultEffectDefinition);
    effect->position.x = -143.36f;
    effect->position.y = -612.4f;
    effect->position.z = -153.6f;
    SetN64_UpdateEffectMotionAndBounds(effect);
    assert(moves == 1);
    assert(received.x == -143.36f && "the effect x reaches the move");
    assert(received.y == -612.4f && "the effect y reaches the move");
    assert(received.z == -153.6f && "the effect z reaches the move");
    puts("effect_move_args64 ok");
    return 0;
}

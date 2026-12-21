#include "COMMON/ACTOR_DEFINITION.H"
#include "include_asm.h"
#include "COMMON/RESULTS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "RENDER/EFFECT_POOL_OPERATIONS.H"
#include "COMMON/TRIPLE.H"

extern void Playerai_InitializeCompactAnimationState(void *definition);
/* Initialises the pool of 32 effect slots in a world record: threads them into a free list (slot 0 has no
 * predecessor, slot 31 no successor), empties the live list, sets up the two shared effect definitions
 * and points every slot at the default definition through InitializeEffectSlot. */
void Effect_InitEffectPool(EffectSlotPool *world) {
    s32 i;

    ((world->free) = (world->slots));
#line 16
    ((world->tail) = (void *)(0));
#line 17
    ((world->head) = (void *)(0));
#line 18
    for (i = 0; i < EFFECT_SLOTS - 1; i++) {
        ((world->slots[i].next) = (&world->slots[i + 1]));
#line 20
        world->slots[i + 1].prev = &world->slots[i];
#line 21
    }
    ((world->slots[0].prev) = (void *)(0));
#line 23
    ((world->slots[EFFECT_SLOTS - 1].next) = (void *)(0));
#line 24
    Playerai_InitializeCompactAnimationState(&g_defaultEffectDefinition);
    ((ActorDefinitionHeader *)&g_defaultEffectDefinition)->kind = 8;
    ((ActorDefinitionHeader *)&g_defaultEffectDefinition)->flags = 1;
    ((ActorDefinitionHeader *)&g_defaultEffectDefinition)->send = 0;
    Playerai_InitializeCompactAnimationState(&g_boundedEffectDefinition);
    ((EffectDefinitionBounds *)&g_boundedEffectDefinition)->header.kind = 8;
    ((EffectDefinitionBounds *)&g_boundedEffectDefinition)->header.flags = 0;
    ((EffectDefinitionBounds *)&g_boundedEffectDefinition)->header.send = 0;
    ((EffectDefinitionBounds *)&g_boundedEffectDefinition)->boundsA = g_effectDefinitionDefaultBounds;
    ((EffectDefinitionBounds *)&g_boundedEffectDefinition)->boundsB = g_effectDefinitionDefaultBounds;
    for (i = 0; i < EFFECT_SLOTS; i++) {
        InitializeEffectSlot(&world->slots[i]);
    }
}

#if defined(VERSION_EU_X)
extern char g_Menu_DrawMenuItemLabelPackedAddress243[];
void * k_EffectEncodedWords[1] = {
    (void *)&g_Menu_DrawMenuItemLabelPackedAddress243,
};
#endif

/* ROM-grounded data: src/g_Effect_InitEffectPoolConstantWords_Effect.c */
const float g_Effect_InitEffectPoolConstantWords[1] = {
    122.88f,
};

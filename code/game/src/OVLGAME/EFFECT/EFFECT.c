#include "COMMON/ACTOR_DEFINITION.H"
#include "include_asm.h"
#include "COMMON/RESULTS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "RENDER/EFFECT_POOL_OPERATIONS.H"
#include "COMMON/TRIPLE.H"

extern void Playerai_InitializeCompactAnimationState(void *definition);
/* Initialises the pool of 32 effect slots in a world record: threads them into a free list (slot 0 has no
 * predecessor, slot 31 no successor), empties the live list, sets up the two shared effect definitions
 * and points every slot at the default definition through SetN64_InitializeEffectSlot. */
void Effect_InitEffectPool(EffectSlotPool *world) {
    s32 i;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(world->free, world->slots);
#else
#line 15
    world->free = world->slots;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(world->tail, 0);
#else
#line 16
    world->tail = 0;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(world->head, 0);
#else
#line 17
    world->head = 0;
#endif
#line 18
    for (i = 0; i < EFFECT_SLOTS - 1; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(world->slots[i].next, &world->slots[i + 1]);
#else
#line 19
        world->slots[i].next = &world->slots[i + 1];
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(world->slots[i].prev, GUEST_WORD(u32, world->slots) + (i - 1) * sizeof(world->slots[0]));
#else
#line 20
        world->slots[i].prev = (struct EffectSlot *)((u32)world->slots + (i - 1) * sizeof(world->slots[0]));
#endif
#line 21
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(world->slots[0].prev, 0);
#else
#line 22
    world->slots[0].prev = 0;
#endif
#line 23
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(world->slots[EFFECT_SLOTS - 1].next, 0);
#else
#line 23
    world->slots[EFFECT_SLOTS - 1].next = 0;
#endif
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
        SetN64_InitializeEffectSlot(&world->slots[i]);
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

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The size of a scene effect: a slot of the effect pool points at one of two shared kind 8 definitions, and collision reads
 * the radius and the height of that definition. The definitions here have the declared types, so under AddressSanitizer a
 * definition shorter than what the readers read fails. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROBE.H"
#include "COMMON/RESULTS.H"
#include "test_check.h"

extern void Effect_InitEffectPool(EffectSlotPool *world);
extern f32 Gobjinst_GetActorHeight(LevelActor *actor);
extern f32 Gobjinst_GetActorRadius(LevelActor *actor);

enum { KIND_SCENE_EFFECT = 3, DEFINITION_SCENE_EFFECT = 8 };

typeof(g_defaultEffectDefinition) g_defaultEffectDefinition;
typeof(g_boundedEffectDefinition) g_boundedEffectDefinition;
float g_effectDefinitionDefaultBounds = 122.88f;
f32 g_activePlayerActorRadius = -1.0f;
f32 g_collisionShapeRadiusScale = -1.0f;

void Playerai_InitializeCompactAnimationState(void *definition)
{
    ActorDefinitionHeader *header = definition;
    header->gate = 1;
    header->kind = 0;
    header->send = -1;
}

void InitializeEffectSlot(struct EffectSlot *slot)
{
    slot->definition = &g_defaultEffectDefinition;
    slot->active = KIND_SCENE_EFFECT;
}

f32 InstHdr_GetInactiveActorHeight(LevelActor *actor)
{
    (void)actor;
    Test_Check(false, "a scene effect is no fallen actor");
    return 0.0f;
}

int main(void)
{
    static EffectSlotPool pool;
    LevelActor *effect = (LevelActor *)&pool.slots[0];

    Effect_InitEffectPool(&pool);
    Test_Check(effect->kind == KIND_SCENE_EFFECT, "the pool hands out scene effects");
    Test_Check(effect->definition == (void *)&g_defaultEffectDefinition, "a new slot has the default definition");
    Test_Check(((ActorDefinitionHeader *)effect->definition)->kind == DEFINITION_SCENE_EFFECT, "of the scene effect kind");
    /* The cartridge never writes the radius of the default definition, and its flag gives the height. */
    Test_Check(Gobjinst_GetActorRadius(effect) == 0.0f, "the default definition has no radius");
    Test_Check(Gobjinst_GetActorHeight(effect) == 122.88f, "the default definition has the fixed height");

    /* A multiplayer match gives its effects the bounded definition. */
    effect->definition = (void *)&g_boundedEffectDefinition;
    g_effectDefinitionDefaultBounds = 50.0f;
    Effect_InitEffectPool(&pool);
    effect->definition = (void *)&g_boundedEffectDefinition;
    Test_Check(Gobjinst_GetActorRadius(effect) == 50.0f, "the bounded definition has the default bounds as its radius");
    Test_Check(Gobjinst_GetActorHeight(effect) == 50.0f, "and as its height");
    puts("effect_extent: ok");
    return 0;
}

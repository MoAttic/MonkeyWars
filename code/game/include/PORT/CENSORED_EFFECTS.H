#ifndef PORT_CENSORED_EFFECTS_H
#define PORT_CENSORED_EFFECTS_H

/* The effects the German cartridge's model directory leaves out, named once. The German build drops them at
 * compile time (Events_SpawnAttachedEffect under VERSION_DE), the censored-models setting drops the same ones at
 * run time, and both read the ids from here. */

/* The attached effect kind (Extra.id of Events_SpawnAttachedEffect) that is never spawned. */
#define CENSORED_ATTACHED_EFFECT_KIND 801

/* The animation object variants (Animpool_SpawnAnimationObject) that are never spawned: four attachment effects. */
#define CENSORED_ANIMATION_VARIANT_FIRST 1140
#define CENSORED_ANIMATION_VARIANT_LAST 1143

static inline int Censored_IsAnimationVariant(int variant)
{
    return variant >= CENSORED_ANIMATION_VARIANT_FIRST && variant <= CENSORED_ANIMATION_VARIANT_LAST;
}

static inline int Censored_IsAttachedEffect(int kind)
{
    return kind == CENSORED_ATTACHED_EFFECT_KIND;
}

#endif

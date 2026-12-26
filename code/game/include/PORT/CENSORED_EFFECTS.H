#ifndef PORT_CENSORED_EFFECTS_H
#define PORT_CENSORED_EFFECTS_H

/* The effects the German cartridge's model directory leaves out, named once. The censored models setting drops them where
 * every one of them is spawned, in Events_SpawnAttachedEffect. */

/* The attached effect kind (Extra.id of Events_SpawnAttachedEffect) that is never spawned. */
#define CENSORED_ATTACHED_EFFECT_KIND 801

/* The kinds of the four effects worn by a player that are never spawned. */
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

/* Tells whether the g_censoredModels option drops an effect of a kind now. Answers 0 for every kind while it is off. */
int G_CensorsEffect(int kind);

#endif

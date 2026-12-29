/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FX_FX_BLOODPICTURE_H
#define FX_FX_BLOODPICTURE_H
/**
 * @module The picture of a blood mark. The cartridge marks no wall with blood, so a mark shows what its splash of a hit on
 * flesh shows in the air: the texture of the widest sprite of that effect, at the size the effect gives that sprite.
 */
#include "TYPES.H"

struct EffectEntry;

/** The effect of a hit on flesh, the group of records that splash blood. */
enum { EFFECT_SPLASH = 31 };

/** The record of the effect pack that a blood mark shows, and half the size of its sprite in game units. */
typedef struct FxBloodPicture {
    const struct EffectEntry *entry;
    f32 half_width, half_height;
} FxBloodPicture;

/**
 * Finds the picture of the blood marks. A pack whose splash has no blood sprite stops the game.
 * @param resource The effect pack of the world.
 * @return The widest sprite of the splash that takes the blood color. Where the record holds a range of sizes, its middle.
 */
FxBloodPicture Fx_BloodPictureOf(void *resource);

#endif

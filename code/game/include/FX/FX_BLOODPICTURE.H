/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef FX_FX_BLOODPICTURE_H
#define FX_FX_BLOODPICTURE_H
/**
 * @module The picture of a blood mark. The cartridge marks no wall with blood, so a mark shows the splatter it draws in the
 * air: the texture of the widest blood sprite of that effect, at the size the effect gives that sprite.
 */
#include "TYPES.H"

struct EffectEntry;

/** The effect that shows a splatter of blood in one still picture. The splash of a hit on flesh is a burst that dissolves. */
enum { EFFECT_SPLATTER = 22 };

/** The record of the effect pack that a blood mark shows, and half the size of its sprite in game units. */
typedef struct FxBloodPicture {
    const struct EffectEntry *entry;
    f32 half_width, half_height;
} FxBloodPicture;

/**
 * Finds the picture of the blood marks. A pack whose splatter has no blood sprite stops the game.
 * @param resource The effect pack of the world.
 * @return The widest sprite of the splatter that takes the blood color. Where the record holds a range of sizes, its middle.
 */
FxBloodPicture Fx_BloodPictureOf(void *resource);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cartridge's effect bus: one delay line with six feedback sections, fed by the effect send of every voice.
 */
#ifndef S_REVERB_H
#define S_REVERB_H

#include <stdint.h>

/**
 * The effect bus.
 * @behavior Each section reads the line at two delays, feeds the sum back at the nearer one, filters it into the farther
 * one and adds its share to the output.
 * @invariant Every feedback factor is under 1, so a bus with no input falls to silence.
 */
typedef struct S_Reverb S_Reverb;

/**
 * Creates a silent effect bus. The section delays are the cartridge's sample counts at its 22050 Hz synth, scaled to the
 * output rate so an echo lasts the same time at every rate.
 *
 * @param sample_rate The output rate in Hz, 8000 to 192000.
 * @return The bus, or null for a rate outside that range or no memory.
 */
[[nodiscard]] S_Reverb *S_ReverbCreate(uint32_t sample_rate);

/**
 * Destroys an effect bus.
 *
 * @param reverb The bus, may be null.
 */
void S_ReverbDestroy(S_Reverb *reverb);

/**
 * Runs the bus for one frame.
 *
 * @param reverb The bus.
 * @param send The sum of the voices' effect sends. A value that is not finite enters as silence.
 * @return The sample to add to both channels.
 */
float S_ReverbSample(S_Reverb *reverb, float send);

/**
 * Splits a voice between the direct mix and the effect bus along a quarter circle, as the cartridge's mixer does.
 *
 * @param effect The effect mix, 0 for all direct to 127 for all effect.
 * @param dry Receives the direct factor.
 * @param wet Receives the effect factor.
 */
void S_ReverbSplit(unsigned effect, float *dry, float *wet);

#endif

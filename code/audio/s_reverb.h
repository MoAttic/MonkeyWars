/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The echo of the cartridge: the six sections of its effect bus, and how a voice is split between it and the mix.
 */
#ifndef S_REVERB_H
#define S_REVERB_H

#include <stdint.h>

#include "motech/echo.h"

/**
 * Creates a silent effect bus. The section delays are the cartridge's sample counts at its 22050 Hz synth, scaled to the
 * output rate so an echo lasts the same time at every rate.
 *
 * @param sample_rate The output rate in Hz, 8000 to 192000.
 * @return The echo, freed with motech_echo_destroy, or null for a rate outside that range or no memory.
 */
[[nodiscard]] MoTechEcho *S_ReverbCreate(uint32_t sample_rate);

/**
 * Splits a voice between the direct mix and the effect bus along a quarter circle, as the cartridge's mixer does.
 *
 * @param effect The effect mix, 0 for all direct to 127 for all effect.
 * @param dry Receives the direct factor.
 * @param wet Receives the effect factor.
 */
void S_ReverbSplit(unsigned effect, float *dry, float *wet);

#endif

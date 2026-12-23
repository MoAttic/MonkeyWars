/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_FADE_H
#define UI_FADE_H

#include <stdint.h>

#include "motech/render.h"
#include "motech/status.h"

/**
 * @module The black veil of the cartridge's session fade, drawn at the render rate.
 *
 * The cartridge steps its fade once a built frame, which is every second retrace. The veil is not baked into the built
 * frame: each built frame only reports the alpha it stands at, and every render draws the veil at the alpha the render's
 * phase between the previous and the newest built frame gives. The veil covers the whole target, so a boot picture that
 * keeps its own aspect fades with the bars around it and is never stretched.
 */

/**
 * Reports the alpha of a newly built frame.
 * @behavior The alpha of the frame before becomes the start of the ramp and the new alpha its end. A step from 0 to 255
 *           is a cut and is not blended.
 * @param alpha The veil alpha of the built frame, 0 clear to 255 black.
 */
void UI_FadeBuilt(uint8_t alpha);

/**
 * Sets how far the render stands between the previous and the newest built frame.
 * @param phase The fraction, clamped to 0 to 1.
 */
void UI_FadePhaseSet(double phase);

/**
 * Forgets every built frame: the next one starts the ramp where it stands, with no step from the old alpha.
 */
void UI_FadeReset(void);

/**
 * Gives the veil alpha of a render.
 * @param before The alpha of the previous built frame.
 * @param now The alpha of the newest built frame.
 * @param phase The fraction between them, clamped to 0 to 1.
 * @return The alpha, rounded to the nearest step. The ends are exact.
 */
uint8_t UI_FadeAlphaAt(uint8_t before, uint8_t now, double phase);

/**
 * Draws the veil over the whole target.
 * @behavior Draws one black quad at the interpolated alpha, and nothing while it is clear.
 * @return MOTECH_OK or the status of the renderer.
 */
int UI_FadeEmit(const MoTechRendererApi *renderer, float target_w, float target_h);

#endif

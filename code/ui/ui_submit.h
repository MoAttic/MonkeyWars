/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_SUBMIT_H
#define UI_SUBMIT_H
#include <stdint.h>
#include "hud.h"

#ifdef __cplusplus
extern "C" {
#endif

void UI_DrawFlashTile(const uint8_t *coverage, int width, int height, float x, float y,
                      const HudCorner *corner, uint32_t tint, float ref_w, float ref_h);

/* Packed intensity, or RGB5551 with a separate opacity plane. Color is RRGGBBAA. */
void UI_DrawTile(const uint8_t *pixels, const uint8_t *opacity, int width, int height,
                 float x, float y, float w, float h, uint32_t rgba, float view_w, float view_h);

#ifdef __cplusplus
}
#endif
#endif

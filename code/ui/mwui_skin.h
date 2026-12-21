/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. The cartridge draws its menu panels as scanline gradients and not as one texture, so
 * there is no ROM image to cut a 9 rect from: each skin is made here, at the size and with the insets the theme names,
 * and the engine registers the result as it does any texture. The panel, the console drawer and the console grip are the
 * metallic frame template of the Artist's MonkeyWars 1.1 spec: a 2 texel gunmetal bevel, square corners with a chamfer,
 * a rivet and an amber notch, smooth gradient edges with no ribs, an amber hairline and recessed glass. The other skins
 * are plain bodies with a rim in the theme's rim color. A pack that ships a PNG at the
 * skin's pack path is not read yet. */
#ifndef MWUI_SKIN_H
#define MWUI_SKIN_H

#include "mwui_theme.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes the RGBA8 texels (row 0 on top) of a skin into rgba, which holds capacity bytes. The size is the theme's size for
 * that skin. Returns the byte count written, or 0 for a skin the theme does not have or a buffer too small. */
size_t mwui_skin_pixels(const MwuiTheme *theme, MwuiSkin skin, uint8_t *rgba, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif

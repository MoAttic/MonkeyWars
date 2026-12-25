/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pixels of the theme's skins. The cartridge draws its menu boxes as fills and not as one texture, so there is no ROM
 * image to cut a 9 rect from: each skin is made here, at the size and with the insets the theme names. The importer and
 * the skin_gen tool write the result as a PNG at the skin's pack path, which the menu loads through the VFS. A menu pane
 * has no skin: the scene draws its glass as fills. The inset frame and the socket are gunmetal frames with an amber
 * hairline, the console drawer and its grip keep the drawer's own template and the other skins are plain bodies. */
#ifndef SKIN_PIXELS_H
#define SKIN_PIXELS_H

#include "mwui_theme.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes the RGBA8 texels (row 0 on top) of a skin into rgba, which holds capacity bytes. The size is the theme's size for
 * that skin. Returns the byte count written, or 0 for a skin the theme does not have or a buffer too small. */
size_t skin_pixels(const MwuiTheme *theme, MwuiSkin skin, uint8_t *rgba, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif

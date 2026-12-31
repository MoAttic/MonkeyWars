/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef STEEL_PACK_H
#define STEEL_PACK_H

#include "motech/pack.h"
#include "steel_caps.h"

/**
 * @module The button pack read from textures/ui/buttons and data/ui/buttons through the VFS.
 *
 * The pictures are atlas.png, font.png and the left, middle and right slice of the styles cap, pill-red and pill-black. The
 * tables are atlas.json, the stored icons, and cap-metrics.json, the slices and the letters.
 */

/**
 * Loads the pack and makes it the pack steel_caps.c reads.
 * @behavior Reads and decodes the pictures, parses both tables, adds the icons drawn from slices and those that share a picture,
 *           and builds the sheet with every key of the keyboard on it.
 * @invariant A missing or malformed file, a name no lookup gives, a lookup with no picture or a key the font cannot set is the
 *            error of the call and the previous pack stays. Nothing is substituted.
 */
int SteelPack_Load(MoTechVfs *vfs);

/**
 * Releases the loaded pack.
 * @behavior Frees every buffer and leaves no pack in use.
 * @invariant Safe when no pack is loaded.
 */
void SteelPack_Unload(void);

/**
 * The pack in use.
 * @behavior Returns the loaded pack, or nullptr before SteelPack_Load succeeded.
 * @invariant The pointer is valid until SteelPack_Unload or the next successful load.
 */
const SteelPack *SteelPack_Current(void);

#endif

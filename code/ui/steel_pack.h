/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef STEEL_PACK_H
#define STEEL_PACK_H

#include "motech/pack.h"
#include "steel_caps.h"

/**
 * @module The steel cap pack read from images/ui/buttons through the VFS.
 *
 * The directory holds atlas.png and atlas.json, font.png, cap-left.png, cap-middle.png and cap-right.png.
 */

/**
 * Loads the pack and makes it the pack steel_caps.c reads.
 * @behavior Reads and decodes the five PNG files and parses atlas.json through motech_vfs_read.
 * @invariant A missing or malformed file is the error of the call and the previous pack stays. Nothing is substituted.
 */
int SteelPack_Load(const MoTechVfs *vfs);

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

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_STEEL_H
#define INST_STEEL_H
/**
 * @module The button prompt pack: the pictures of textures/ui/buttons and the two tables of data/ui/buttons of the UI asset
 * folder, embedded in the installer and written below a staging folder.
 */
#include "packaging/native/inst_images.h"

/** The folder of the pack pictures inside the staging folder. */
#define INST_STEEL_DIR "textures/ui/buttons"

/** The folder of the pack index, JSON files belonging under data. */
#define INST_STEEL_DATA_DIR "data/ui/buttons"

/** The number of files in the pack: the atlas, the font, three slices in each of three styles, and two tables. */
#define INST_STEEL_FILES 13

/**
 * Writes the button prompt files below a staging folder, making the folders they need.
 *
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_steel_export(const char *stage, InstWriteFile write);
#endif

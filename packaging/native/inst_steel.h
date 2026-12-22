/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_STEEL_H
#define INST_STEEL_H
/**
 * @module The steel button cap pack: the six files of code/assets/ui/images/ui/buttons, embedded in the installer and
 * written to images/ui/buttons below a staging folder.
 */
#include "packaging/native/inst_images.h"

/** The folder of the pack inside the staging folder. */
#define INST_STEEL_DIR "images/ui/buttons"

/** The number of files in the pack: atlas.json, atlas.png, cap-left.png, cap-middle.png, cap-right.png and font.png. */
#define INST_STEEL_FILES 6

/**
 * Writes the six steel cap files to images/ui/buttons below a staging folder.
 *
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_steel_export(const char *stage, InstWriteFile write);
#endif

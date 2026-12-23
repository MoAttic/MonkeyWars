/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CURSOR_H
#define INST_CURSOR_H
/**
 * @module The menu cursor pictures: textures/ui/cursor.png and textures/ui/cursor_hover.png of the UI asset folder,
 * embedded in the installer and written below a staging folder. The menu requires both at startup.
 */
#include "packaging/native/inst_images.h"

/** The number of files: cursor.png and cursor_hover.png. */
#define INST_CURSOR_FILES 2

/**
 * Writes the two cursor files below a staging folder, making the folders they need.
 *
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_cursor_export(const char *stage, InstWriteFile write);
#endif

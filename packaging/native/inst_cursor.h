/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CURSOR_H
#define INST_CURSOR_H
/**
 * @module The menu cursor pictures: textures/ui/cursor.png, cursor_hover.png, cursor_tekbow.png and
 * cursor_tekbow_hover.png of the UI asset folder, embedded in the installer and written below a staging folder. The menu requires both at startup.
 */
#include "packaging/native/inst_images.h"

/** The number of files: a normal and a hover picture for each of the two styles. */
#define INST_CURSOR_FILES 4

/**
 * Writes the four cursor files below a staging folder, making the folders they need.
 *
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_cursor_export(const char *stage, InstWriteFile write);
#endif

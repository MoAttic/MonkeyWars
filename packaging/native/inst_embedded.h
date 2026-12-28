/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_EMBEDDED_H
#define INST_EMBEDDED_H
/**
 * @module Files embedded in the installer and written below a staging folder: the menu cursors (inst_cursor.h) and the
 * steel caps (inst_steel.h).
 */
#include <stddef.h>
#include <stdint.h>

#include "packaging/native/inst_images.h"

/** One embedded file and the name it takes in the pack. */
typedef struct {
    const char *name;
    const uint8_t *data;
    const size_t *size;
} InstEmbeddedFile;

/**
 * Writes embedded files below a staging folder, making the folders they need.
 *
 * @param stage The staging folder, which already exists.
 * @param files The files.
 * @param count How many.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_embedded_export(const char *stage, const InstEmbeddedFile *files, size_t count, InstWriteFile write);
#endif

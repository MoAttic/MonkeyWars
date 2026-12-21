/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_EXPORT_H
#define INST_EXPORT_H
/**
 * @module The world slice export: images/world, models/NNNN.glb, levels/NNNN and data/world, each by its own module
 * (inst_images.h, inst_model.h, inst_level.h).
 */
#include "packaging/native/inst_images.h"

/** What one export wrote. */
typedef struct {
    size_t images, models, levels;
} InstExportCounts;

/**
 * Exports every product of a world slice below a staging folder.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param counts Receives what was written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice that yields no image, no level or no model is EILSEQ.
 */
int inst_export_world(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, InstExportCounts *counts);
#endif

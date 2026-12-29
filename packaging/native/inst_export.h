/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_EXPORT_H
#define INST_EXPORT_H
/**
 * @module The world slice export: textures/world, models/NNNN.glb, levels/NNNN and data/world, each by its own module
 * (inst_images.h, inst_model.h, inst_level.h).
 */
#include "packaging/native/inst_images.h"

/** What one export wrote. */
typedef struct {
    size_t images, models;
} InstExportCounts;

/**
 * Exports the pictures and the models of a world slice below a staging folder, with the menu art of the installer.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param counts Receives what was written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice that yields no image or no model is EILSEQ.
 */
int inst_export_world(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, InstExportCounts *counts);

/**
 * Converts a world slice to native pack data and writes its root groups and its levels.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param levels Receives the number of levels.
 * @return 0 on success, -1 with errno set. A slice that yields no level is EILSEQ.
 */
int inst_export_levels(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *levels);
#endif

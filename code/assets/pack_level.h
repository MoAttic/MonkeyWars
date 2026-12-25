/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Pack level reader for levels/NNNN/level.json, level.glb, and binary sections.
 */
#ifndef PACK_LEVEL_H
#define PACK_LEVEL_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "motech/pack.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Named non-geometry binary section stored inside an imported level pack directory.
 */
typedef struct Pack_LevelSectionData {
    char name[64];
    uint8_t *bytes;
    size_t size;
} Pack_LevelSectionData;

/**
 * Opened level pack containing world geometry and named data sections.
 */
typedef struct Pack_Level {
    uint32_t id;
    Pack_Model geometry;
    Pack_LevelSectionData *sections;
    size_t section_count;
} Pack_Level;

/**
 * Opens levels/NNNN from the mounted MoTech VFS.
 * @param vfs Mounted MoTech virtual file system.
 * @param id Numeric level identifier.
 * @param out Destination Pack_Level populated on success.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT, MOTECH_ERR_NOMEM, or the status of
 * a failed pack read.
 */
int Pack_LevelOpen(MoTechVfs *vfs, uint32_t id, Pack_Level *out);

/**
 * Releases geometry and section buffers owned by a Pack_Level.
 * @param level Level handle to close.
 */
void Pack_LevelClose(Pack_Level *level);

/**
 * Returns the static world geometry model of an open level.
 * @param level Open level handle.
 * @return Pointer to the level's Pack_Model geometry, or nullptr when invalid.
 */
const Pack_Model *Pack_LevelGeometry(const Pack_Level *level);

/**
 * Looks up one named non-geometry binary section in an open level.
 * @param level Open level handle.
 * @param name Section name without extension.
 * @param bytes Output pointer receiving the read-only section bytes.
 * @param size Output byte length of the section.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int Pack_LevelSection(const Pack_Level *level, const char *name, const uint8_t **bytes, size_t *size);

#ifdef __cplusplus
}
#endif

#endif

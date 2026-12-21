/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LEVEL_H
#define INST_LEVEL_H
/**
 * @module The ROM level exporter. A level is an entry of the world's root group 5 (levels_index): a pack of 13 sections
 * named in inst_level_section_name. The exporter writes levels/NNNN/level.json, levels/NNNN/level.glb when a geometry
 * file is given, and one levels/NNNN/<name>.bin for every section, RNC streams unpacked.
 *
 * The world's root groups 0 to 23 are written whole as data/world/<name>.bin by inst_level_write_roots.
 */
#include "packaging/native/inst_images.h"

#define INST_LEVEL_GROUP 5u
#define INST_LEVEL_SECTIONS 13u
#define INST_LEVEL_ROOTS 24u

/**
 * Names a level section.
 *
 * @param index The section, 0 to INST_LEVEL_SECTIONS - 1.
 * @return The name without extension, nullptr for an index past the table.
 */
const char *inst_level_section_name(size_t index);

/**
 * Names a root group of the world slice.
 *
 * @param group The group, 0 to INST_LEVEL_ROOTS - 1.
 * @return The name without extension, nullptr for an index past the table.
 */
const char *inst_level_root_name(size_t group);

/**
 * Writes one level below stage/levels/NNNN.
 *
 * @param stage The staging folder, which already exists.
 * @param id The level's place in group 5.
 * @param entry The level's pack, big endian.
 * @param size Its length.
 * @param glb The geometry file, nullptr for a level whose geometry is not exported.
 * @param glb_size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set (EILSEQ for a pack that is not 13 sections).
 */
int inst_level_write(const char *stage, size_t id, const uint8_t *entry, size_t size, const uint8_t *glb, size_t glb_size,
                     InstWriteFile write);

/**
 * Writes every level of the world slice.
 *
 * @param stage The staging folder.
 * @param world The world slice.
 * @param size Its length.
 * @param write Writes one new file.
 * @param levels Receives the number of levels written, may be nullptr.
 * @return 0 on success, -1 with errno set.
 */
int inst_level_write_all(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *levels);

/**
 * Writes the root groups of the world slice whole below stage/data/world.
 *
 * @param stage The staging folder.
 * @param world The world slice.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_level_write_roots(const char *stage, const uint8_t *world, size_t size, InstWriteFile write);
#endif

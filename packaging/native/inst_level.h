/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LEVEL_H
#define INST_LEVEL_H
/**
 * @module The ROM level exporter. A level is an entry of the converted levels_index group: a native pack of 13
 * sections named in inst_level_section_name. The exporter writes levels/NNNN/level.json, levels/NNNN/level.glb when a
 * geometry file is given, and one levels/NNNN/<name>.bin for every section, byte for byte as the pack holds it.
 *
 * The converted root groups are written whole as data/world/<name>.bin by inst_level_write_roots.
 */
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_images.h"

/**
 * Names a level section.
 *
 * @param index The section, 0 to INST_CART_LEVEL_SECTIONS - 1.
 * @return The name without extension, nullptr for an index past the table.
 */
const char *inst_level_section_name(size_t index);

/**
 * Names a root group of the world slice.
 *
 * @param group The group, 0 to INST_CART_ROOT_GROUPS - 1.
 * @return The name without extension, nullptr for the retired groups 20 and 22 and for an index past the table.
 */
const char *inst_level_root_name(size_t group);

/**
 * Writes one level below stage/levels/NNNN.
 *
 * @param stage The staging folder, which already exists.
 * @param id The level's place in the levels_index group.
 * @param pack The level's pack, native.
 * @param size Its length.
 * @param glb The geometry file, nullptr for a level whose geometry is not exported.
 * @param glb_size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set (EILSEQ for a pack that is not 13 sections).
 */
[[nodiscard]] int inst_level_write(const char *stage, size_t id, const uint8_t *pack, size_t size, const uint8_t *glb,
                                   size_t glb_size, InstWriteFile write);

/**
 * Writes every level of the converted world.
 *
 * @param stage The staging folder.
 * @param world The converted world.
 * @param write Writes one new file.
 * @param levels Receives the number of levels written, may be nullptr.
 * @return 0 on success, -1 with errno set.
 */
[[nodiscard]] int inst_level_write_all(const char *stage, const InstCartWorld *world, InstWriteFile write, size_t *levels);

/**
 * Writes the converted root groups whole below stage/data/world. The retired groups have no file.
 *
 * @param stage The staging folder.
 * @param world The converted world.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set (EILSEQ for a live group with no bytes).
 */
[[nodiscard]] int inst_level_write_roots(const char *stage, const InstCartWorld *world, InstWriteFile write);
#endif

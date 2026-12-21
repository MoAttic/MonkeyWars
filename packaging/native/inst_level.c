/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The level exporter of inst_level.h. */
#include "packaging/native/inst_level.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_world.h"

static const char *const section_names[INST_LEVEL_SECTIONS] = {
    "level_info", "collision", "level_paths", "animated_instances", "grid_bounds", "scene_index", "sky_layers",
    "actor_links", "section_08", "nav_points", "nav_links", "nav_vision", "visibility"};

static const char *const root_names[INST_LEVEL_ROOTS] = {
    "objects_index", "scene_geometry", "object_types", "textures_index", "particle_effects", "levels_index",
    "section_06", "section_07", "warp_dests", "binaries_index", "object_types_extra", "particle_swooshes",
    "section_12", "curves", "rumble_labels", "section_15", "sprites_index", "section_17", "cinemas_index",
    "link_group_types", "section_20", "bloodlust_levels_index", "section_22", "bloodlust_weapon_data"};

/**
 * Names a level section.
 * @param index The section, 0 to INST_LEVEL_SECTIONS - 1.
 * @return The name without extension, nullptr for an index past the table.
 */
const char *inst_level_section_name(size_t index)
{
    return index < INST_LEVEL_SECTIONS ? section_names[index] : nullptr;
}

/**
 * Names a root group of the world slice.
 * @param group The group, 0 to INST_LEVEL_ROOTS - 1.
 * @return The name without extension, nullptr for an index past the table.
 */
const char *inst_level_root_name(size_t group)
{
    return group < INST_LEVEL_ROOTS ? root_names[group] : nullptr;
}

/**
 * Makes one folder, which may already exist.
 * @param path The folder.
 * @return 0 when the folder is there, -1 otherwise.
 */
static int make_dir(const char *path)
{
    return mkdir(path, 0755) && errno != EEXIST ? -1 : 0;
}

/**
 * Writes one level below stage/levels/NNNN.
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
                     InstWriteFile write)
{
    char top[4096], dir[4096], path[4096];
    char *json = nullptr;
    size_t json_size = 0, json_capacity = 0;
    int result = -1;
    if (!stage || !entry || !write || (glb && !glb_size) || inst_world_pack_count(entry, size) != INST_LEVEL_SECTIONS) {
        errno = inst_world_pack_count(entry, size) == INST_LEVEL_SECTIONS ? EINVAL : EILSEQ;
        return -1;
    }
    if (snprintf(top, sizeof top, "%s/levels", stage) >= (int)sizeof top ||
        snprintf(dir, sizeof dir, "%s/levels/%04zu", stage, id) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(top) || make_dir(dir)) return -1;
    json_capacity = 1024;
    json = malloc(json_capacity);
    if (!json) return -1;
    json_size = (size_t)snprintf(json, json_capacity, "{\"id\":%zu,", id);
    if (glb) {
        json_size += (size_t)snprintf(json + json_size, json_capacity - json_size,
                                      "\"geometry\":\"levels/%04zu/level.glb\",", id);
        if (snprintf(path, sizeof path, "%s/level.glb", dir) >= (int)sizeof path || write(path, glb, glb_size)) goto done;
    }
    json_size += (size_t)snprintf(json + json_size, json_capacity - json_size, "\"sections\":[");
    for (size_t s = 0; s < INST_LEVEL_SECTIONS; ++s) {
        const uint8_t *raw, *bytes;
        size_t raw_size, length;
        uint8_t *owned = nullptr;
        if (inst_world_pack_section(entry, size, s, &raw, &raw_size)) {
            errno = EILSEQ;
            goto done;
        }
        bytes = raw_size ? inst_rnc_unpack_block(raw, raw_size, &owned, &length) : raw;
        if (!bytes) {
            errno = EILSEQ;
            goto done;
        }
        if (!raw_size) length = 0;
        const int bad = snprintf(path, sizeof path, "%s/%s.bin", dir, section_names[s]) >= (int)sizeof path ||
                        write(path, bytes, length);
        free(owned);
        if (bad) goto done;
        json_size += (size_t)snprintf(json + json_size, json_capacity - json_size, "%s\"%s\"", s ? "," : "",
                                      section_names[s]);
    }
    json_size += (size_t)snprintf(json + json_size, json_capacity - json_size, "]}");
    if (snprintf(path, sizeof path, "%s/level.json", dir) >= (int)sizeof path || write(path, (const uint8_t *)json, json_size))
        goto done;
    result = 0;
done:
    free(json);
    return result;
}

/**
 * Writes every level of the world slice.
 * @param stage The staging folder.
 * @param world The world slice.
 * @param size Its length.
 * @param write Writes one new file.
 * @param levels Receives the number of levels written, may be nullptr.
 * @return 0 on success, -1 with errno set.
 */
int inst_level_write_all(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *levels)
{
    size_t count = 0, local = 0;
    if (!levels) levels = &local;
    *levels = 0;
    if (!stage || !world || !write || inst_world_group_count(world, size, INST_LEVEL_GROUP, &count) || !count) {
        errno = EILSEQ;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned;
        const uint8_t *entry;
        size_t length;
        if (inst_world_group_entry(world, size, INST_LEVEL_GROUP, i, &owned, &entry, &length)) {
            errno = EILSEQ;
            return -1;
        }
        const int bad = inst_level_write(stage, i, entry, length, nullptr, 0, write);
        free(owned);
        if (bad) return -1;
        ++*levels;
    }
    return 0;
}

/**
 * Writes the root groups of the world slice whole below stage/data/world.
 * @param stage The staging folder.
 * @param world The world slice.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_level_write_roots(const char *stage, const uint8_t *world, size_t size, InstWriteFile write)
{
    char top[4096], dir[4096], path[4096];
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    if (snprintf(top, sizeof top, "%s/data", stage) >= (int)sizeof top ||
        snprintf(dir, sizeof dir, "%s/data/world", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(top) || make_dir(dir)) return -1;
    for (unsigned g = 0; g < INST_LEVEL_ROOTS; ++g) {
        uint8_t *owned;
        const uint8_t *bytes;
        size_t length;
        if (inst_world_group_bytes(world, size, g, &owned, &bytes, &length)) {
            errno = EILSEQ;
            return -1;
        }
        const int bad = snprintf(path, sizeof path, "%s/%s.bin", dir, root_names[g]) >= (int)sizeof path ||
                        write(path, bytes, length);
        free(owned);
        if (bad) return -1;
    }
    return 0;
}

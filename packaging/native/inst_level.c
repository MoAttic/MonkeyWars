/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The level exporter of inst_level.h. */
#include "packaging/native/inst_level.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *const section_names[INST_CART_LEVEL_SECTIONS] = {
    "level_info", "collision", "level_paths", "animated_instances", "grid_bounds", "scene_index", "sky_layers",
    "actor_links", "section_08", "nav_points", "nav_links", "nav_vision", "visibility"};

static const char *const root_names[INST_CART_ROOT_GROUPS] = {
    "objects_index", "scene_geometry", "object_types", "textures_index", "particle_effects", "levels_index",
    "section_06", "section_07", "warp_dests", "binaries_index", "object_types_extra", "particle_swooshes",
    "section_12", "curves", "rumble_labels", "section_15", "sprites_index", "section_17", "cinemas_index",
    "link_group_types", "section_20", "bloodlust_levels_index", "section_22", "bloodlust_weapon_data"};

const char *inst_level_section_name(size_t index)
{
    return index < INST_CART_LEVEL_SECTIONS ? section_names[index] : nullptr;
}

const char *inst_level_root_name(size_t group)
{
    return group < INST_CART_ROOT_GROUPS ? root_names[group] : nullptr;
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
 * Tells whether the arguments of a level write are complete.
 * @param stage The staging folder.
 * @param pack The level pack.
 * @param glb The geometry, may be nullptr.
 * @param glb_size Its length, not 0 when there is geometry.
 * @param write Writes one new file.
 * @return True when the level can be written.
 */
static bool write_args_ok(const char *stage, const uint8_t *pack, const uint8_t *glb, size_t glb_size,
                          InstWriteFile write)
{
    const bool given = stage && pack && write;
    const bool glb_empty = glb && !glb_size;
    return given && !glb_empty;
}

/**
 * Writes every section of one level pack and lists it in the level's JSON text.
 * @param dir The level folder.
 * @param pack The level pack.
 * @param size Its length.
 * @param write Writes one new file.
 * @param json The JSON text.
 * @param json_capacity Its room.
 * @param json_size Its length, which grows.
 * @return 0 on success, -1 with errno set.
 */
static int write_sections(const char *dir, const uint8_t *pack, size_t size, InstWriteFile write, char *json,
                          size_t json_capacity, size_t *json_size)
{
    char path[4096];
    for (size_t s = 0; s < INST_CART_LEVEL_SECTIONS; ++s) {
        const uint8_t *bytes;
        size_t length;
        if (inst_cart_section(pack, size, (uint32_t)s, &bytes, &length)) {
            errno = EILSEQ;
            return -1;
        }
        if (snprintf(path, sizeof path, "%s/%s.bin", dir, section_names[s]) >= (int)sizeof path || write(path, bytes, length))
            return -1;
        *json_size += (size_t)snprintf(json + *json_size, json_capacity - *json_size, "%s\"%s\"", s ? "," : "",
                                       section_names[s]);
    }
    return 0;
}

int inst_level_write(const char *stage, size_t id, const uint8_t *pack, size_t size, const uint8_t *glb, size_t glb_size,
                     InstWriteFile write)
{
    char top[4096], dir[4096], path[4096];
    char *json = nullptr;
    size_t json_size = 0;
    const size_t json_capacity = 1024;
    int result = -1;
    if (!write_args_ok(stage, pack, glb, glb_size, write)) {
        errno = EINVAL;
        return -1;
    }
    if (inst_cart_section_count(pack, size) != INST_CART_LEVEL_SECTIONS) {
        errno = EILSEQ;
        return -1;
    }
    if (snprintf(top, sizeof top, "%s/levels", stage) >= (int)sizeof top ||
        snprintf(dir, sizeof dir, "%s/levels/%04zu", stage, id) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(top) || make_dir(dir)) return -1;
    json = malloc(json_capacity);
    if (!json) return -1;
    json_size = (size_t)snprintf(json, json_capacity, "{\"id\":%zu,", id);
    if (glb) {
        json_size += (size_t)snprintf(json + json_size, json_capacity - json_size,
                                      "\"geometry\":\"levels/%04zu/level.glb\",", id);
        if (snprintf(path, sizeof path, "%s/level.glb", dir) >= (int)sizeof path || write(path, glb, glb_size)) goto done;
    }
    json_size += (size_t)snprintf(json + json_size, json_capacity - json_size, "\"sections\":[");
    if (write_sections(dir, pack, size, write, json, json_capacity, &json_size)) goto done;
    json_size += (size_t)snprintf(json + json_size, json_capacity - json_size, "]}");
    if (snprintf(path, sizeof path, "%s/level.json", dir) >= (int)sizeof path || write(path, (const uint8_t *)json, json_size))
        goto done;
    result = 0;
done:
    free(json);
    return result;
}

int inst_level_write_all(const char *stage, const InstCartWorld *world, InstWriteFile write, size_t *levels)
{
    size_t local = 0;
    if (!levels) levels = &local;
    *levels = 0;
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    const InstCartBuffer *index = &world->group[INST_CART_LEVEL_GROUP];
    const size_t count = inst_cart_section_count(index->bytes, index->size);
    if (!count) {
        errno = EILSEQ;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *pack;
        size_t length;
        if (inst_cart_section(index->bytes, index->size, (uint32_t)i, &pack, &length)) {
            errno = EILSEQ;
            return -1;
        }
        if (inst_level_write(stage, i, pack, length, nullptr, 0, write)) return -1;
        ++*levels;
    }
    return 0;
}

int inst_level_write_roots(const char *stage, const InstCartWorld *world, InstWriteFile write)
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
    for (unsigned g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const InstCartBuffer *group = &world->group[g];
        if (!group->size) {
            errno = EILSEQ;
            return -1;
        }
        if (snprintf(path, sizeof path, "%s/%s.bin", dir, root_names[g]) >= (int)sizeof path ||
            write(path, group->bytes, group->size))
            return -1;
    }
    return 0;
}

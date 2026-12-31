/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world slice export of inst_export.h. */
#include "packaging/native/inst_export.h"
#include "packaging/native/inst_cursor.h"
#include "packaging/native/inst_steel.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "packaging/native/inst_level.h"
#include "packaging/native/inst_model.h"

/**
 * Converts a world slice to native pack data and writes its root groups and its levels.
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param levels Receives the number of levels.
 * @return 0 on success, -1 with errno set. A slice that yields no level is EILSEQ.
 */
int inst_export_levels(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *levels)
{
    InstCartWorld converted = {0};
    *levels = 0;
    int status = inst_cart_world_convert(world, size, &converted);
    if (!status) status = inst_level_write_roots(stage, &converted, write);
    if (!status) status = inst_level_write_all(stage, &converted, write, levels);
    const int saved = errno;
    inst_cart_world_free(&converted);
    errno = saved;
    if (status || *levels) return status;
    errno = EILSEQ;
    return -1;
}

/**
 * Exports the pictures of a world slice and the menu art, then counts its model objects.
 * @param stage The staging folder.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param counts Receives the number of images.
 * @param objects Receives the number of model objects.
 * @return 0 on success, -1 with errno set.
 */
static int export_pictures(const char *stage, const uint8_t *world, size_t size, InstWriteFile write,
                           InstExportCounts *counts, size_t *objects)
{
    if (inst_images_export(stage, world, size, write, &counts->images)) return -1;
    if (inst_images_export_whoosh(stage, world, size, write, nullptr)) return -1;
    if (inst_images_export_skins(stage, write)) return -1;
    if (inst_steel_export(stage, write)) return -1;
    if (inst_cursor_export(stage, write)) return -1;
    if (inst_images_export_font(stage, world, size, write)) return -1;
    return inst_model_count(world, size, objects) ? -1 : 0;
}

/**
 * Builds and writes one variant of a model object.
 * @param stage The staging folder.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param i The model object.
 * @param v The variant.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int export_variant(const char *stage, const uint8_t *world, size_t size, size_t i, size_t v, InstWriteFile write)
{
    uint8_t *glb = nullptr;
    size_t glb_size = 0;
    char path[4096];
    if (inst_model_build_variant(world, size, i, v, &glb, &glb_size)) {
        fprintf(stderr, "import: variant %zu of model object %zu does not read\n", v, i);
        if (errno == ENOENT) errno = EILSEQ;
        return -1;
    }
    char name[64];
    const int bad = inst_model_path(name, sizeof name, i, v) ||
                    snprintf(path, sizeof path, "%s/%s", stage, name) >= (int)sizeof path || write(path, glb, glb_size);
    free(glb);
    return bad ? -1 : 0;
}

/**
 * Exports every variant of one model object.
 * @param stage The staging folder.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param i The model object.
 * @param objects The number of model objects.
 * @param write Writes one new file.
 * @param counts The number of models grows.
 * @return 0 on success, -1 with errno set.
 */
static int export_object(const char *stage, const uint8_t *world, size_t size, size_t i, size_t objects,
                         InstWriteFile write, InstExportCounts *counts)
{
    size_t variants = 0;
    if (inst_model_variant_count(world, size, i, &variants) || !variants) {
        fprintf(stderr, "import: model object %zu of %zu holds no model\n", i, objects);
        errno = EILSEQ;
        return -1;
    }
    for (size_t v = 0; v < variants; ++v) {
        if (export_variant(stage, world, size, i, v, write)) return -1;
        ++counts->models;
    }
    return 0;
}

/**
 * Exports the pictures and the models of a world slice below a staging folder, with the menu art of the installer.
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param counts Receives what was written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice that yields no image or no model is EILSEQ.
 */
int inst_export_world(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, InstExportCounts *counts)
{
    InstExportCounts local = {0};
    char dir[4096];
    size_t objects = 0;
    if (!counts) counts = &local;
    *counts = (InstExportCounts){0};
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    if (export_pictures(stage, world, size, write, counts, &objects)) return -1;
    if (snprintf(dir, sizeof dir, "%s/models", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (mkdir(dir, 0755) && errno != EEXIST) return -1;
    for (size_t i = 0; i < objects; ++i) {
        if (export_object(stage, world, size, i, objects, write, counts)) return -1;
    }
    if (!counts->images || !counts->models) {
        errno = EILSEQ;
        return -1;
    }
    return 0;
}

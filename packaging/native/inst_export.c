/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world slice export of inst_export.h. */
#include "packaging/native/inst_export.h"
#include "packaging/native/inst_steel.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "packaging/native/inst_level.h"
#include "packaging/native/inst_model.h"

/**
 * Exports every product of a world slice below a staging folder.
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param counts Receives what was written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice that yields no image, no level or no model is EILSEQ.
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
    if (inst_images_export(stage, world, size, write, &counts->images) ||
        inst_images_export_whoosh(stage, world, size, write, nullptr) || inst_images_export_skins(stage, write) ||
        inst_steel_export(stage, write) || inst_images_export_font(stage, world, size, write) ||
        inst_level_write_all(stage, world, size, write, &counts->levels) || inst_level_write_roots(stage, world, size, write) ||
        inst_model_count(world, size, &objects))
        return -1;
    if (snprintf(dir, sizeof dir, "%s/models", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (mkdir(dir, 0755) && errno != EEXIST) return -1;
    for (size_t i = 0; i < objects; ++i) {
        uint8_t *glb = nullptr;
        size_t glb_size = 0;
        char path[4096];
        if (inst_model_build(world, size, i, &glb, &glb_size)) {
            if (errno == ENOENT) continue; /* an object with no mesh has no model file */
            return -1;
        }
        const int bad = snprintf(path, sizeof path, "%s/%04zu.glb", dir, i) >= (int)sizeof path || write(path, glb, glb_size);
        free(glb);
        if (bad) return -1;
        ++counts->models;
    }
    if (!counts->images || !counts->levels || !counts->models) {
        errno = EILSEQ;
        return -1;
    }
    return 0;
}

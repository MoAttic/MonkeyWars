/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steel cap pack export of inst_steel.h. */
#include "packaging/native/inst_steel.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

extern const uint8_t inst_steel_atlas_json_data[];
extern const size_t inst_steel_atlas_json_size;
extern const uint8_t inst_steel_atlas_png_data[];
extern const size_t inst_steel_atlas_png_size;
extern const uint8_t inst_steel_cap_left_data[];
extern const size_t inst_steel_cap_left_size;
extern const uint8_t inst_steel_cap_middle_data[];
extern const size_t inst_steel_cap_middle_size;
extern const uint8_t inst_steel_cap_right_data[];
extern const size_t inst_steel_cap_right_size;
extern const uint8_t inst_steel_font_data[];
extern const size_t inst_steel_font_size;

/** One embedded file and the name it takes in the pack. */
typedef struct {
    const char *name;
    const uint8_t *data;
    const size_t *size;
} SteelFile;

/**
 * Makes one folder, which may already exist.
 * @param path The folder.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int make_dir(const char *path)
{
    return mkdir(path, 0755) && errno != EEXIST ? -1 : 0;
}

int inst_steel_export(const char *stage, InstWriteFile write)
{
    static const SteelFile files[INST_STEEL_FILES] = {
        {INST_STEEL_DATA_DIR "/atlas.json", inst_steel_atlas_json_data, &inst_steel_atlas_json_size},
        {INST_STEEL_DIR "/atlas.png", inst_steel_atlas_png_data, &inst_steel_atlas_png_size},
        {INST_STEEL_DIR "/cap-left.png", inst_steel_cap_left_data, &inst_steel_cap_left_size},
        {INST_STEEL_DIR "/cap-middle.png", inst_steel_cap_middle_data, &inst_steel_cap_middle_size},
        {INST_STEEL_DIR "/cap-right.png", inst_steel_cap_right_data, &inst_steel_cap_right_size},
        {INST_STEEL_DIR "/font.png", inst_steel_font_data, &inst_steel_font_size},
    };
    char path[4096];
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < INST_STEEL_FILES; i++) {
        if (snprintf(path, sizeof path, "%s/%s", stage, files[i].name) >= (int)sizeof path) {
            errno = ENAMETOOLONG;
            return -1;
        }
        /* Make every folder of the file's path below the staging folder, each of which may already exist. */
        for (char *slash = path + strlen(stage) + 1; (slash = strchr(slash, '/')) != nullptr; ++slash) {
            *slash = '\0';
            const int bad = make_dir(path);
            *slash = '/';
            if (bad) return -1;
        }
        if (write(path, files[i].data, *files[i].size)) return -1;
    }
    return 0;
}

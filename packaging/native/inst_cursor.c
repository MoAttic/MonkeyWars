/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu cursor export of inst_cursor.h. */
#include "packaging/native/inst_cursor.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

extern const uint8_t inst_cursor_normal_data[];
extern const size_t inst_cursor_normal_size;
extern const uint8_t inst_cursor_hover_data[];
extern const size_t inst_cursor_hover_size;
extern const uint8_t inst_cursor_tekbow_normal_data[];
extern const size_t inst_cursor_tekbow_normal_size;
extern const uint8_t inst_cursor_tekbow_hover_data[];
extern const size_t inst_cursor_tekbow_hover_size;

/** One embedded file and the name it takes in the pack. */
typedef struct {
    const char *name;
    const uint8_t *data;
    const size_t *size;
} CursorFile;

/**
 * Makes one folder, which may already exist.
 * @param path The folder.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int make_dir(const char *path)
{
    return mkdir(path, 0755) && errno != EEXIST ? -1 : 0;
}

int inst_cursor_export(const char *stage, InstWriteFile write)
{
    static const CursorFile files[INST_CURSOR_FILES] = {
        {INST_IMAGES_UI_DIR "/cursor.png", inst_cursor_normal_data, &inst_cursor_normal_size},
        {INST_IMAGES_UI_DIR "/cursor_hover.png", inst_cursor_hover_data, &inst_cursor_hover_size},
        {INST_IMAGES_UI_DIR "/cursor_tekbow.png", inst_cursor_tekbow_normal_data, &inst_cursor_tekbow_normal_size},
        {INST_IMAGES_UI_DIR "/cursor_tekbow_hover.png", inst_cursor_tekbow_hover_data, &inst_cursor_tekbow_hover_size},
    };
    char path[4096];
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < INST_CURSOR_FILES; i++) {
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

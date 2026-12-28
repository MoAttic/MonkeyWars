/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The embedded file export of inst_embedded.h. */
#include "packaging/native/inst_embedded.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/**
 * Makes one folder, which may already exist.
 * @param path The folder.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int make_dir(const char *path)
{
    return mkdir(path, 0755) && errno != EEXIST ? -1 : 0;
}

/**
 * Makes every folder of a file's path below the staging folder, each of which may already exist.
 * @param path The file, changed while the folders are made and whole again after.
 * @param below The part of path after the staging folder and its slash.
 * @return 0 when the folders are there, -1 with errno set.
 */
static int make_parents(char *path, char *below)
{
    for (char *slash = below; (slash = strchr(slash, '/')) != nullptr; ++slash) {
        *slash = '\0';
        const int bad = make_dir(path);
        *slash = '/';
        if (bad) return -1;
    }
    return 0;
}

int inst_embedded_export(const char *stage, const InstEmbeddedFile *files, size_t count, InstWriteFile write)
{
    char path[4096];
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < count; i++) {
        if (snprintf(path, sizeof path, "%s/%s", stage, files[i].name) >= (int)sizeof path) {
            errno = ENAMETOOLONG;
            return -1;
        }
        if (make_parents(path, path + strlen(stage) + 1)) return -1;
        if (write(path, files[i].data, *files[i].size)) return -1;
    }
    return 0;
}

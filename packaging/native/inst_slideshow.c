/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_slideshow.h"
#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static bool has_png_suffix(const char *name) {
    size_t n = strlen(name);
    return n > 4 && !strcmp(name + n - 4, ".png");
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

void inst_slideshow_free(InstSlideshow *show) {
    for (size_t i = 0; i < show->count; i++)
        free(show->name[i]);
    free(show->name);
    show->name = NULL;
    show->count = 0;
}

int inst_slideshow_scan(const char *dir, InstSlideshow *show) {
    *show = (InstSlideshow){0};
    DIR *d = opendir(dir);
    if (!d)
        return -1;
    size_t capacity = 0;
    for (;;) {
        errno = 0;
        const struct dirent *entry = readdir(d);
        if (!entry)
            break;
        if (entry->d_name[0] == '.' || !has_png_suffix(entry->d_name))
            continue;
        if (show->count == capacity) {
            capacity = capacity ? 2 * capacity : 16;
            char **grown = realloc(show->name, capacity * sizeof *grown);
            if (!grown) {
                closedir(d);
                inst_slideshow_free(show);
                return -1;
            }
            show->name = grown;
        }
        char *copy = strdup(entry->d_name);
        if (!copy) {
            closedir(d);
            inst_slideshow_free(show);
            return -1;
        }
        show->name[show->count++] = copy;
    }
    const bool cut_short = errno != 0; /* a partial list would play a shorter transition */
    closedir(d);
    if (cut_short || !show->count) {
        inst_slideshow_free(show);
        return -1;
    }
    qsort(show->name, show->count, sizeof *show->name, by_name);
    return 0;
}

size_t inst_slideshow_frame(size_t count, uint32_t elapsed, uint32_t duration) {
    if (!count || !duration)
        return 0;
    if (elapsed >= duration)
        return count - 1;
    return (size_t)((uint64_t)elapsed * count / duration);
}

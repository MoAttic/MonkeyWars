/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct {
    bool installed;
    N64cShadowHost host;
    bool opened, failed;
    uint32_t width, height;
    N64cNativePresent *present;
    N64cDlArena arena;
    unsigned long frames;
    bool have_last;
    N64cPresentStats last;
} shadow;

void n64c_native_shadow_install(const N64cShadowHost *host) {
    n64c_native_shadow_reset();
    memset(&shadow, 0, sizeof shadow);
    if (!host || !host->open || !host->present.render || !host->present.update_resources)
        return;
    shadow.host = *host;
    shadow.installed = true;
}

bool n64c_native_shadow_active(void) { return shadow.installed && !shadow.failed; }

void n64c_native_shadow_reset(void) {
    if (shadow.present)
        n64c_native_present_close(shadow.present);
    shadow.present = NULL;
    n64c_dl_arena_free(&shadow.arena);
    memset(&shadow.arena, 0, sizeof shadow.arena);
    shadow.opened = false;
}

static bool open_once(void) {
    if (shadow.opened)
        return true;
    if (shadow.failed || !shadow.installed)
        return false;
    uint32_t width = 0, height = 0;
    if (!shadow.host.open(shadow.host.present.user, &width, &height) || !width || !height) {
        fprintf(stderr, "native-shadow: the backend did not open, so the native picture is not drawn\n");
        shadow.failed = true;
        return false;
    }
    shadow.present = n64c_native_present_open(&shadow.host.present);
    if (!shadow.present) {
        fprintf(stderr, "native-shadow: the present did not open\n");
        shadow.failed = true;
        return false;
    }
    shadow.width = width;
    shadow.height = height;
    shadow.opened = true;
    fprintf(stderr, "native-shadow: drawing beside the interpreter on %ux%u\n", width, height);
    return true;
}

void n64c_native_shadow_task(const N64cGfxMem *mem, uint32_t dl) {
    if (!mem || !n64c_native_shadow_active() || !open_once())
        return;
    n64c_dl_arena_reset(&shadow.arena);
    N64cDlStats translated;
    memset(&translated, 0, sizeof translated);
    const uintptr_t *root = n64c_dl_translate(mem, dl, &shadow.arena, &translated, NULL);
    if (!root)
        return;
    N64cPresentStats stats;
    const bool ok = n64c_native_present_frame(shadow.present, root, shadow.width, shadow.height, NULL, &stats);
    shadow.last = stats;
    shadow.have_last = true;
    ++shadow.frames;
    /* The first task and then every 300th, so a run's log shows how the native share of the picture moves. */
    if (!ok || shadow.frames == 1 || shadow.frames % 300 == 0)
        fprintf(stderr,
                "native-shadow: task %lu %s: tags %zu (fills %zu rects %zu draws %zu) passes %zu, guest commands left %zu, "
                "unsupported draws %zu, missing %zu\n",
                shadow.frames, ok ? "drawn" : "REFUSED", stats.items, stats.fills, stats.texrects, stats.draws,
                stats.passes, stats.foreign, stats.skipped_unsupported, stats.skipped_missing);
}

bool n64c_native_shadow_last(N64cPresentStats *stats) {
    if (!shadow.have_last)
        return false;
    if (stats)
        *stats = shadow.last;
    return true;
}

bool n64c_native_shadow_capture_beside(const char *shot_path) {
    if (!shot_path || !shadow.present || !shadow.have_last)
        return false;
    const size_t length = strlen(shot_path);
    const char *ending = ".ppm";
    const size_t stem = length >= 4 && !strcmp(shot_path + length - 4, ending) ? length - 4 : length;
    const char *suffix = ".native.ppm";
    char *path = malloc(stem + strlen(suffix) + 1);
    if (!path)
        return false;
    memcpy(path, shot_path, stem);
    strcpy(path + stem, suffix);
    const bool ok = n64c_native_present_capture(shadow.present, path);
    free(path);
    return ok;
}

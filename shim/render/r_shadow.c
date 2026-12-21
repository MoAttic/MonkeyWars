/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct {
    bool installed;
    R_ShadowHost host;
    bool opened, failed;
    uint32_t width, height;
    R_Present *present;
    R_TranslateArena arena;
    unsigned long frames;
    bool have_last;
    R_PresentStats last;
} shadow;

void R_ShadowInstall(const R_ShadowHost *host) {
    R_ShadowReset();
    memset(&shadow, 0, sizeof shadow);
    if (!host || !host->open || !host->present.render || !host->present.update_resources)
        return;
    shadow.host = *host;
    shadow.installed = true;
}

bool R_ShadowActive(void) { return shadow.installed && !shadow.failed; }

void R_ShadowReset(void) {
    if (shadow.present)
        R_PresentClose(shadow.present);
    shadow.present = NULL;
    R_TranslateArenaFree(&shadow.arena);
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
    shadow.present = R_PresentOpen(&shadow.host.present);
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

void R_ShadowTask(const R_GuestMem *mem, uint32_t dl) {
    if (!mem || !R_ShadowActive() || !open_once())
        return;
    R_TranslateArenaReset(&shadow.arena);
    R_TranslateStats translated;
    memset(&translated, 0, sizeof translated);
    const uintptr_t *root = R_Translate(mem, dl, &shadow.arena, &translated, NULL);
    if (!root)
        return;
    R_PresentStats stats;
    const bool ok = R_PresentFrame(shadow.present, root, shadow.width, shadow.height, NULL, &stats);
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

bool R_ShadowLast(R_PresentStats *stats) {
    if (!shadow.have_last)
        return false;
    if (stats)
        *stats = shadow.last;
    return true;
}

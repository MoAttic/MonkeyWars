/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner's seam to the native renderer. runner.c reads the renderer's diagnostics only through the hook here, so it
 * links no renderer and no window: the host that has them (native_shadow_host.c, with N64C_NATIVE_SHADOW=1) installs it
 * from a constructor, and a run without it reports "native": {"available": 0}. */
#ifndef RAGE_RUNNER_NATIVE_H
#define RAGE_RUNNER_NATIVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the native renderer did with the last graphics task (N64cPresentStats). */
typedef struct {
    size_t items, fills, texrects, draws, passes;
    size_t foreign;             /* guest commands in the list the native renderer does not draw */
    size_t skipped_unsupported; /* draws that need the guest's own matrices or the frame's lights */
    size_t skipped_missing;     /* draws, textures or materials that were not there or were refused */
} RunnerNativeFrame;

/* The sums of the frames over the measured window, and the pictures that held a frame. */
typedef struct {
    unsigned long long pictures;
    struct {
        unsigned long long items, fills, texrects, draws, passes, foreign, skipped_unsupported, skipped_missing;
    } frame;
} RunnerNativeTotals;

typedef struct {
    /* Fills *out with what the renderer drew last. False before its first task. */
    bool (*last)(RunnerNativeFrame *out);
} RunnerNativeHooks;

/* Before the run. The hooks are copied; NULL removes them. */
void runner_native_install(const RunnerNativeHooks *hooks);
#endif

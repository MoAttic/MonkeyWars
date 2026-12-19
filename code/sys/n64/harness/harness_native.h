/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The harness's seam to the native renderer. harness.c reads the renderer's diagnostics and the size of its render target
 * only through the two hooks here, so it links no renderer and no window: the host that has them (native_shadow_host.c,
 * with N64C_NATIVE_SHADOW=1) installs them from a constructor, and a run without them reports "native": {"available": 0}
 * and takes its shots at the size of the game's own picture. */
#ifndef RAGE_HARNESS_NATIVE_H
#define RAGE_HARNESS_NATIVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the native renderer did with the last graphics task (N64cPresentStats). */
typedef struct {
    size_t items, fills, texrects, draws, passes;
    size_t foreign;             /* guest commands in the list the native renderer does not draw */
    size_t skipped_unsupported; /* draws that need the guest's own matrices or the frame's lights */
    size_t skipped_missing;     /* draws, textures or materials that were not there or were refused */
} HarnessNativeFrame;

/* The sums of the frames over the measured window, and the pictures that held a frame. */
typedef struct {
    unsigned long long pictures;
    struct {
        unsigned long long items, fills, texrects, draws, passes, foreign, skipped_unsupported, skipped_missing;
    } frame;
} HarnessNativeTotals;

typedef struct {
    /* Fills *out with what the renderer drew last. False before its first task. */
    bool (*last)(HarnessNativeFrame *out);
    /* The size of the render target in pixels (Sys_RenderTargetSize). False with no window. */
    bool (*target_size)(uint32_t *width, uint32_t *height);
} HarnessNativeHooks;

/* Before the run. The hooks are copied; NULL removes them. */
void harness_native_install(const HarnessNativeHooks *hooks);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The harness build's side of the native renderer (harness_native.h). The boot frame loop draws every graphics task on the
 * native host (render/native_host.h), so the harness reads what the host drew last and the size of its render target
 * through two hooks, installed from a constructor so the game's entry and the unit tests that build it need no change. */
#include "frame_rig.h"
#include "harness_native.h"
#include "render/native_host.h"
#include <stdio.h>

static bool harness_last(HarnessNativeFrame *out) {
    N64cPresentStats stats;
    if (!n64c_native_host_last(n64c_frame_native_host(), &stats))
        return false;
    *out = (HarnessNativeFrame){.items = stats.items,
                                .fills = stats.fills,
                                .texrects = stats.texrects,
                                .draws = stats.draws,
                                .passes = stats.passes,
                                .foreign = stats.foreign,
                                .skipped_unsupported = stats.skipped_unsupported,
                                .skipped_missing = stats.skipped_missing};
    return true;
}

static bool harness_target_size(uint32_t *width, uint32_t *height) {
    N64cNativeHost *host = n64c_frame_native_host();
    if (!host)
        return false;
    n64c_native_host_target(host, width, height);
    return *width && *height;
}

__attribute__((constructor)) static void install_native_hooks(void) {
    const HarnessNativeHooks diagnostics = {harness_last, harness_target_size};
    harness_native_install(&diagnostics);
}

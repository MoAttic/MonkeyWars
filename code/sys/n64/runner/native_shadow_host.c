/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner build's side of the native renderer (runner_native.h). The boot frame loop draws every graphics task on the
 * native host (render/native_host.h), so the runner reads what the host drew last
 * through a hook, installed from a constructor so the game's entry and the unit tests that build it need no change. */
#include "frame_rig.h"
#include "runner_native.h"
#include "render/native_host.h"
#include <stdio.h>

static bool runner_last(RunnerNativeFrame *out) {
    N64cPresentStats stats;
    if (!n64c_native_host_last(n64c_frame_native_host(), &stats))
        return false;
    *out = (RunnerNativeFrame){.items = stats.items,
                                .fills = stats.fills,
                                .texrects = stats.texrects,
                                .draws = stats.draws,
                                .passes = stats.passes,
                                .foreign = stats.foreign,
                                .skipped_unsupported = stats.skipped_unsupported,
                                .skipped_missing = stats.skipped_missing};
    return true;
}

__attribute__((constructor)) static void install_native_hooks(void) {
    const RunnerNativeHooks diagnostics = {runner_last};
    runner_native_install(&diagnostics);
}

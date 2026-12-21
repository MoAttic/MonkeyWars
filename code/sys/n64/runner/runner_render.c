/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner build's side of the renderer (runner_render.h). The boot frame loop draws every graphics task on the
 * render host (renderer/r_host.h), so the runner reads what the host drew last
 * through a hook, installed from a constructor so the game's entry and the unit tests that build it need no change. */
#include "frame_rig.h"
#include "runner_render.h"
#include "renderer/r_host.h"
#include <stdio.h>

static bool runner_last(RunnerRenderFrame *out) {
    R_PresentStats stats;
    if (!R_HostLast(n64c_frame_native_host(), &stats))
        return false;
    *out = (RunnerRenderFrame){.items = stats.items,
                                .fills = stats.fills,
                                .texrects = stats.texrects,
                                .draws = stats.draws,
                                .passes = stats.passes,
                                .foreign = stats.foreign,
                                .skipped_unsupported = stats.skipped_unsupported,
                                .skipped_missing = stats.skipped_missing};
    return true;
}

__attribute__((constructor)) static void install_render_hooks(void) {
    const RunnerRenderHooks diagnostics = {runner_last};
    runner_render_install(&diagnostics);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The harness build's side of the native shadow (shim/render/native_shadow.h). With N64C_NATIVE_SHADOW=1 in the
 * environment the standalone backend draws each graphics task beside the interpreter and writes its picture next to each
 * shot the harness takes, and the log counts what the native renderer drew and what it left to guest commands. Without
 * the variable nothing is installed and the run is as it was. The window is the platform's own, opened on the first task.
 * It installs from a constructor, so the game's entry and the unit tests that build it need no change. */
#include "core/n64c_host_fpu.h"
#include "frame.h"
#include "harness_native.h"
#include "render/native_shadow.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>

static bool shadow_open(void *user, uint32_t *width, uint32_t *height) {
    (void)user;
    const Sys_Config config = {.application_id = "monkeywars-native-shadow",
                               .window_title = "MonkeyWars native shadow",
                               .width = 640,
                               .height = 480,
                               .headless = false};
    if (!Sys_Init(&config))
        return false;
    *width = (uint32_t)config.width;
    *height = (uint32_t)config.height;
    return true;
}

static bool shadow_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)user;
    return Sys_UpdateRenderResources(resources, keep);
}

static bool shadow_render(void *user, const R_CommandList *commands) {
    (void)user;
    return Sys_Render(commands);
}

static bool shadow_capture(void *user, const char *path) {
    (void)user;
    return Sys_CaptureFrame(path);
}

/* The graphics task runs on a guest thread with the guest's FPU traps unmasked, and the window and the GPU driver do host
 * float work that traps under them (SIGFPE in Sys_VideoInit). The whole shadow runs in the host FPU environment. */
static void shadow_task(const void *gfx_mem, u32 dl) {
    N64C_HOST_FPU_SCOPE();
    n64c_native_shadow_task((const N64cGfxMem *)gfx_mem, dl);
}

static int shadow_shot(const char *shot_path) {
    N64C_HOST_FPU_SCOPE();
    return n64c_native_shadow_capture_beside(shot_path) ? 1 : 0;
}

static bool harness_last(HarnessNativeFrame *out) {
    N64cPresentStats stats;
    if (!n64c_native_shadow_last(&stats))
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
    return Sys_RenderTargetSize(width, height);
}

__attribute__((constructor)) static void install_native_shadow(void) {
    const char *enabled = getenv("N64C_NATIVE_SHADOW");
    if (!enabled || !*enabled || *enabled == '0')
        return;
    const N64cShadowHost host = {.present = {shadow_update, shadow_render, shadow_capture, NULL}, .open = shadow_open};
    n64c_native_shadow_install(&host);
    const N64cFrameNativeHooks hooks = {shadow_task, shadow_shot};
    n64c_boot_frame_set_native(&hooks);
    const HarnessNativeHooks diagnostics = {harness_last, harness_target_size};
    harness_native_install(&diagnostics);
    fprintf(stderr, "boot-config: N64C_NATIVE_SHADOW=1\n");
}

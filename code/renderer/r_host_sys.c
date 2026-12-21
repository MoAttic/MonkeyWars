/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real platform's table for the native host (r_host.h). It is its own unit so a test of the host links no window. */
#include "r_host.h"

/* The options slider runs 0 to 100 with 50 as the picture as drawn. The platform takes a multiplier of the colour, 1.0 as
 * drawn, so 0 is black, 50 neutral and 100 twice as bright. */
static bool sys_brightness(int percent) {
    if (percent < 0 || percent > 100)
        return false;
    return Sys_SetBrightness((float)percent / 50.0f);
}

static bool sys_texture_filter(int mode) {
    if (mode < SYS_TEXTURE_FILTER_HARDWARE || mode > SYS_TEXTURE_FILTER_POINT)
        return false;
    return Sys_SetTextureFilter((Sys_TextureFilter)mode);
}

static bool sys_world_smooth(int on) {
    Sys_SetWorldSmooth(on != 0);
    return true;
}

/* A window mode alone: the size and the render scale stay as they are (zero keeps them). */
static bool sys_window_mode(int mode) {
    if (mode < SYS_WINDOW_WINDOWED || mode > SYS_WINDOW_FULLSCREEN)
        return false;
    const Sys_DisplayRequest request = {.mode = (Sys_WindowMode)mode, .width = 0, .height = 0, .scale = 0.0f};
    float applied = 0.0f;
    char error[128];
    return Sys_ApplyDisplay(&request, &applied, error, sizeof error);
}

/* The platform's hook takes the SDL event by its own type. The host hands it on as the platform made it. */
static struct {
    R_HostEventHookFn hook;
    void *context;
} event_sink;

static void sys_event(void *context, const union SDL_Event *event) {
    (void)context;
    if (event_sink.hook)
        event_sink.hook(event_sink.context, event);
}

static void sys_event_hook(R_HostEventHookFn hook, void *context) {
    event_sink.hook = hook;
    event_sink.context = context;
    Sys_SetEventHook(hook ? sys_event : NULL, NULL);
}

static bool sys_init_host(const Sys_Config *config) {
    if (!config)
        return false;
    Sys_Config local = *config;
    /* A headless host renders offscreen, so a capture has pixels. */
    if (local.headless) {
        local.headless = false;
        local.offscreen = true;
    }
    return Sys_Init(&local);
}

const R_HostSys *R_HostGetSys(void) {
    static const R_HostSys sys = {
        .init = sys_init_host,
        .shutdown = Sys_Shutdown,
        .poll_input = Sys_PollInput,
        .apply_display = Sys_ApplyDisplay,
        .get_display_info = Sys_GetDisplayInfo,
        .get_topology = Sys_GetTopology,
        .set_present_mode = Sys_SetPresentMode,
        .set_msaa = Sys_SetMsaa,
        .set_monitor = Sys_SetMonitor,
        .set_lifecycle_hook = Sys_SetLifecycleHook,
        .set_audio_device_hook = Sys_SetAudioDeviceHook,
        .lifecycle_epoch = Sys_LifecycleEpoch,
        .present = Sys_Present,
        .capture_to_memory = Sys_CaptureFrameToMemory,
        .free_capture = Sys_FreeCapture,
        .arm_capture = Sys_ArmCapture,
        .read_armed_capture = Sys_ReadArmedCapture,
        .capture_file = Sys_CaptureFrame,
        .render_target_size = Sys_RenderTargetSize,
        .update_resources = Sys_UpdateRenderResources,
        .render = Sys_Draw, /* the host presents each picture itself, once */
        .video_size = Sys_VideoSize,
        .window = Sys_Window,
        .msaa_supported = Sys_MsaaSupported,
        .capture_pending = Sys_CapturePending,
        .set_brightness = sys_brightness,
        .set_texture_filter = sys_texture_filter,
        .set_world_smooth = sys_world_smooth,
        .set_window_mode = sys_window_mode,
        .set_event_hook = sys_event_hook,
        .set_render_size = Sys_SetRenderSize,
    };
    return &sys;
}

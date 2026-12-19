/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real platform's table for the native host (native_host.h). It is its own unit so a test of the host links no window. */
#include "native_host.h"

const N64cHostSys *n64c_native_host_sys(void) {
    static const N64cHostSys sys = {
        .init = Sys_Init,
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
        .render = Sys_Render,
        .video_size = Sys_VideoSize,
        .msaa_supported = Sys_MsaaSupported,
        .capture_pending = Sys_CapturePending,
        /* The platform has no brightness, texture filter, world smooth, three state window mode or event hook call yet.
         * Their ops stay NULL and the host calls for them return false until it does. */
    };
    return &sys;
}

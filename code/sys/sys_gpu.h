/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The GPU device under the one sys_video.c body.
 *
 * sys_video.c owns the window, the render target sizes, the frame loop, the loading bar, the display and the capture
 * files, and drives one Sys_GpuDevice. sys_gpu_sdl.c is the desktop device (SDL_GPU over SPIR-V). sys_gpu_gl.c is the
 * OpenGL ES device over the same shader bodies, with sys_gpu_gles3.c (3.0) for Android or sys_gpu_gles2.c (2.0) for the Tiny
 * target. sys_gpu_soft.c draws on the processor alone. One of them is built into a platform, and it answers Sys_GpuBackend. The shared body never names a platform.
 */
#ifndef SYS_GPU_H
#define SYS_GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"
#include "sys/sys_public.h"

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;

/**
 * What the device says about itself, for the display report and the topology.
 */
typedef struct Sys_GpuInfo {
    uint32_t max_texture; /* the largest texture edge, 0 when the device does not say */
    bool software;        /* the device is a software rasteriser */
    char renderer[128];   /* the driver or API version */
    char adapter[128];    /* the adapter name, empty when the device names none */
} Sys_GpuInfo;

/**
 * One GPU device. Every call but bind_thread and unbind_thread runs on the thread that owns the device, and a failed
 * call has already said why through Sys_VideoFail. A device that needs its context current on the calling thread takes
 * it for the length of a call when no thread holds it, so a frame thread and a render thread (r_smp) hand it over
 * through bind_thread and unbind_thread.
 */
typedef struct Sys_GpuDevice {
    /** Makes the device for window, or for no surface when headless. */
    bool (*open)(struct SDL_Window *window, bool headless, char *error, size_t size);
    /** Releases every GPU object and the device. */
    void (*close)(void);
    /** Makes the device current on the calling thread. */
    bool (*bind_thread)(void);
    /** Releases the device from the calling thread. */
    void (*unbind_thread)(void);
    /** Makes the colour and depth targets for the size and the sample count. */
    bool (*target)(uint32_t width, uint32_t height, uint32_t msaa);
    /** Replaces the texture set with mesh's textures, keeping the first keep. */
    bool (*upload)(const R_Mesh *mesh, size_t keep);
    /** Draws the frame into the target. */
    bool (*draw)(const R_CommandList *commands);
    /** Shows the target in the window with the present mode, on the thread that made the window (sys_video_show.h). */
    bool (*present)(Sys_PresentMode mode);
    /** Reads the target as tightly packed RGB rows from the top, in memory freed with SDL_free. */
    bool (*read_pixels)(unsigned char **rgb, uint32_t *width, uint32_t *height);
    /** Gives the stats of the last drawn frame. */
    bool (*stats)(R_RenderStats *out);
    /** Names the device for the log. */
    const char *(*name)(void);
    /** Tells the player what the machine must offer for the device, in a sentence that names its API. */
    const char *(*needs)(void);
    /** Says whether the window can present with the mode. */
    bool (*present_supported)(Sys_PresentMode mode);
    /** Says whether the targets can have samples samples. */
    bool (*msaa_supported)(uint32_t samples);
    /** Says whether the device draws lit passes. One that does not draws the baked light of the levels alone. */
    bool (*draws_lights)(void);
    /** Says whether the target is shown through the filters of MoTech. */
    bool (*shows_filters)(void);
    /** Sets how many frames the device queues, false when it has no such setting. */
    bool (*frames_in_flight)(uint32_t frames);
    /** Fills the device's description. */
    bool (*info)(Sys_GpuInfo *out);
    /** Asks the next drawn frame to be copied for a later non waiting read. */
    bool (*arm_capture)(void);
    /** Says whether an armed capture is asked for or waiting. */
    bool (*capture_pending)(void);
    /** Reads the armed capture when the device finished it, never waiting. */
    bool (*read_armed)(unsigned char **rgb, uint32_t *width, uint32_t *height);
    /** Waits until the GPU finished every submitted frame. A closed device has nothing to wait for. */
    void (*wait_idle)(void);
    /**
     * Chooses the API the next open makes: renderer is auto, opengl, vulkan or software and adapter is auto or a name to
     * find in the adapter the device reports. A choice this device cannot make is refused with the exact cause and the
     * choice stays as it was. The choice takes effect at the next open.
     */
    bool (*select)(const char *renderer, const char *adapter, char *error, size_t size);
} Sys_GpuDevice;

/**
 * Returns the device this platform is built with, from sys_gpu_sdl.c, sys_gpu_gl.c or sys_gpu_soft.c.
 * @return The static device table.
 */
const Sys_GpuDevice *Sys_GpuBackend(void);

/**
 * Gives the SDL window flags the device needs, and sets any attribute SDL needs before the window exists.
 * @return The SDL_WindowFlags to create the window with.
 */
uint64_t Sys_GpuWindowFlags(void);

/**
 * Records a failed video step: logs it with the SDL error, keeps it for Sys_GetLastError and answers false.
 * @param stage The step that failed.
 * @return Always false, so a caller can return it.
 */
bool Sys_VideoFail(const char *stage);

/**
 * Names the stage the video path is in, for the hang report.
 * @param stage A string that outlives the stage.
 */
void Sys_VideoStageSet(const char *stage);

/**
 * Says whether the loading bar frames are drawing, which do not wait for a swapchain image or a frame in flight.
 * @return True during the prewarm.
 */
bool Sys_VideoPrewarming(void);

/**
 * Tells the shared body this draw or present took nothing and shows no new frame, because the device had no room yet.
 */
void Sys_VideoFrameSkipped(void);

/**
 * Makes the device current on the calling thread. r_smp calls it on the render thread before a draw.
 * @return True when the device is current here, or needs no binding.
 */
bool Sys_VideoBindThread(void);

/**
 * Releases the device from the calling thread. r_smp calls it on the render thread after a draw, and on the frame
 * thread when it hands the device over.
 */
void Sys_VideoUnbindThread(void);

#ifdef __cplusplus
}
#endif

#endif

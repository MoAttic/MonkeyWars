/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unified GPU device vtable underneath the single sys_video.c body (SDL_GPU and GLES3).
 */
#ifndef SYS_GPU_H
#define SYS_GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"
#include "sys/sys_public.h"
#include "sys/sys_world_seal.h"

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;

/**
 * Low-level GPU backend device table driven by sys_video.c.
 */
typedef struct Sys_GpuDevice {
    bool (*open)(struct SDL_Window *window, bool headless, char *error, size_t size);
    void (*close)(void);
    bool (*bind_thread)(void);
    void (*unbind_thread)(void);
    bool (*target)(uint32_t width, uint32_t height, uint32_t msaa);
    bool (*upload)(const R_Mesh *mesh, size_t keep);
    bool (*draw)(const R_CommandList *commands, const SysSealRange *seals, size_t seal_count);
    bool (*present)(Sys_PresentMode mode);
    bool (*read_pixels)(unsigned char **rgb, uint32_t *width, uint32_t *height);
    bool (*stats)(R_RenderStats *out);
    const char *(*name)(void);
} Sys_GpuDevice;

/**
 * Returns the desktop SDL_GPU backend device table (sys_gpu_sdl.c).
 * @return Pointer to the static SDL_GPU Sys_GpuDevice table.
 */
const Sys_GpuDevice *Sys_GpuSdl(void);

/**
 * Returns the Android OpenGL ES 3.0 backend device table (sys_gpu_gles3.c).
 * @return Pointer to the static GLES3 Sys_GpuDevice table.
 */
const Sys_GpuDevice *Sys_GpuGles3(void);

#ifdef __cplusplus
}
#endif

#endif

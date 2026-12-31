/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one way a finished picture reaches the window: a show of the MoTech GPU device,
 * through the filters of MoTech.
 *
 * A device of the game (sys_gpu_sdl.c, sys_gpu_gles3.c) draws the scene into a texture of its own
 * and lends that texture. The show reads it where it lies, with no copy. The MoTech device takes
 * the image of the window, clears it to black, draws the picture at its place and presents it. The
 * game has no present of its own beside this one.
 *
 * Sys_ShowDrop may run on the render thread, which makes the targets. Every other call runs on the
 * thread that made the window, and never while the render thread draws. So a new texture is lent by
 * the next show and not when it is made, and a texture that is still lent stays until that show has
 * ended its loan.
 */
#ifndef SYS_VIDEO_SHOW_H
#define SYS_VIDEO_SHOW_H

#include <stdint.h>

#include "motech/gpu.h"
#include "sys_video_policy.h"

/** A texture of the game that holds a finished picture. The member of the other API is nullptr or
 * 0. */
typedef struct SysShowTexture {
    void *object;        /* the SDL_GPUTexture, or the pixels of the software device */
    uint32_t gl_texture; /* the OpenGL name */
    uint32_t width, height;
    bool bottom_up; /* row 0 is the lowest one, as OpenGL draws */
} SysShowTexture;

/** Frees a texture of the game. */
typedef void (*SysShowFree)(const SysShowTexture *texture);

/**
 * Puts the filters around a device and shows through them from now on.
 * @param device The MoTech device, which outlives the shows.
 * @param free_texture Frees a texture that Sys_ShowDrop was given.
 * @return True when ready. False has said why through Sys_VideoFail.
 */
[[nodiscard]] bool Sys_ShowOpen(const MoTechGpuApi *device, SysShowFree free_texture);

/** Ends the loan, frees a texture that waited for it and takes the filters away. The device stays.
 */
void Sys_ShowClose(void);

/**
 * Gives the longest side of a picture and of a window that the device shows.
 * @return The side in pixels, 0 when nothing is open.
 */
[[nodiscard]] uint32_t Sys_ShowEdge(void);

/**
 * Frees a texture the game no longer draws into, at once or as soon as its loan has ended.
 * @param texture The texture.
 */
void Sys_ShowDrop(const SysShowTexture *texture);

/**
 * Shows a picture in the window, over black. The texture is lent when it is not the one on loan.
 * @param texture The picture, drawn and submitted.
 * @param window_width Width of the window in pixels.
 * @param window_height Height of the window in pixels.
 * @return True when the device took the show. False has said why through Sys_VideoFail.
 */
[[nodiscard]] bool Sys_Show(const SysShowTexture *texture, uint32_t window_width,
                            uint32_t window_height);

#endif

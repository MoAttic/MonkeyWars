/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The video rules both GPU devices (sys_gpu_sdl.c on SDL_GPU, sys_gpu_gles3.c on GLES) and sys_video.c share, as plain functions with
 * no SDL and no device, so tests/sys_hooks proves them without a window: the brightness range, the texture filter a draw
 * is sampled with, the filter that scales the render target to the window, and the SDL window state of each window mode. */
#ifndef SYS_VIDEO_POLICY_H
#define SYS_VIDEO_POLICY_H
#include "renderer/r_public.h"
#include "sys_public.h"
#include <math.h>

_Static_assert((int)SYS_TEXTURE_FILTER_HARDWARE == (int)R_TEXFILTER_HARDWARE &&
                   (int)SYS_TEXTURE_FILTER_THREE_POINT == (int)R_TEXFILTER_THREE_POINT &&
                   (int)SYS_TEXTURE_FILTER_POINT == (int)R_TEXFILTER_POINT,
               "Sys_TextureFilter follows R_TextureFilterMode");

/* 1.0 leaves the picture as drawn. Zero is black. The most is 4. */
enum { SYS_BRIGHTNESS_MAX_TIMES_TEN = 40 };
static inline bool Sys_BrightnessValid(float brightness) {
    return isfinite(brightness) && brightness >= 0.0f && brightness <= (float)SYS_BRIGHTNESS_MAX_TIMES_TEN / 10.0f;
}

/* A pass that names a filter keeps it. A pass left on the hardware filter takes the one the player chose. */
static inline uint32_t Sys_EffectiveTextureFilter(Sys_TextureFilter chosen, uint32_t pass_filter) {
    return pass_filter == R_TEXFILTER_HARDWARE ? (uint32_t)chosen : pass_filter;
}

/* The render target is copied to the window as it is when the sizes match, and scaled by the linear filter only when
 * they differ and the world is smooth. Off, a scaled target keeps its hard pixels. */
static inline bool Sys_ScaleLinear(bool same_size, bool world_smooth) { return !same_size && world_smooth; }

/* What SDL is told for a window mode. Borderless is the desktop fullscreen (no display mode change), the one the game
 * always used. Fullscreen is exclusive: the display mode closest to the window size, or the desktop's with no size. */
typedef struct {
    bool fullscreen;
    bool exclusive;
} Sys_WindowPlan;
static inline bool Sys_WindowPlanFor(Sys_WindowMode mode, Sys_WindowPlan *plan) {
    switch (mode) {
    case SYS_WINDOW_WINDOWED:
        *plan = (Sys_WindowPlan){false, false};
        return true;
    case SYS_WINDOW_BORDERLESS:
        *plan = (Sys_WindowPlan){true, false};
        return true;
    case SYS_WINDOW_FULLSCREEN:
        *plan = (Sys_WindowPlan){true, true};
        return true;
    }
    return false;
}
/* The mode a window is in, read back from SDL: whether it is fullscreen and whether it holds a display mode of its own. */
static inline Sys_WindowMode Sys_WindowModeOf(bool fullscreen, bool exclusive) {
    return !fullscreen ? SYS_WINDOW_WINDOWED : exclusive ? SYS_WINDOW_FULLSCREEN : SYS_WINDOW_BORDERLESS;
}
#endif

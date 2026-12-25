/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The video rules both GPU devices (sys_gpu_sdl.c on SDL_GPU, sys_gpu_gles3.c on GLES) and sys_video.c share, as plain functions with
 * no SDL and no device, so tests/sys_hooks proves them without a window: the brightness range, the texture filter a draw
 * is sampled with, the filter that scales the render target to the window, the SDL window state of each window mode,
 * the sizes those modes take and when the system cursor shows. */
#ifndef SYS_VIDEO_POLICY_H
#define SYS_VIDEO_POLICY_H
#include "renderer/r_public.h"
#include "sys_public.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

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

/* The part of the window the render target is drawn into. A window of another aspect than the target takes the target
 * whole, scaled to the largest size that fits, centered, with the rest cleared to black: bars at the sides of a window
 * wider than the target and bars above and below a window taller than it. The picture is never stretched. */
typedef struct {
    uint32_t x, y, width, height;
} Sys_PresentRect;
static inline bool Sys_PresentFit(uint32_t source_width, uint32_t source_height, uint32_t window_width,
                                  uint32_t window_height, Sys_PresentRect *rect) {
    if (!source_width || !source_height || !window_width || !window_height || !rect)
        return false;
    const uint64_t wide = (uint64_t)source_width * window_height; /* source aspect over window aspect, cross multiplied */
    const uint64_t tall = (uint64_t)window_width * source_height;
    uint32_t width = window_width, height = window_height;
    if (wide > tall) { /* the source is wider: it fills the width */
        height = (uint32_t)(((uint64_t)window_width * source_height + source_width / 2) / source_width);
        if (height < 1)
            height = 1;
    } else if (wide < tall) { /* the source is taller: it fills the height */
        width = (uint32_t)(((uint64_t)window_height * source_width + source_height / 2) / source_height);
        if (width < 1)
            width = 1;
    }
    *rect = (Sys_PresentRect){(window_width - width) / 2, (window_height - height) / 2, width, height};
    return true;
}

/* What SDL is told for a window mode. Borderless is the desktop fullscreen (no display mode change), the one the game
 * always used. Fullscreen is exclusive: the display's own desktop mode. The window size never chooses it. */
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
/* The size of the automatic window (r_windowWidth and r_windowHeight 0): the largest 4:3 size that takes at most three
 * quarters of the usable desktop on each axis, such as 2160x1620 on 3840x2160. False for a desktop too small to hold one
 * or of unknown size. */
static inline bool Sys_AutoWindowSize(uint32_t usable_w, uint32_t usable_h, uint32_t *out_w, uint32_t *out_h) {
    const uint64_t by_height = (uint64_t)usable_h * 3 / 4;
    const uint64_t by_width = (uint64_t)usable_w * 9 / 16; /* the height whose 4:3 width is three quarters of usable_w */
    const uint64_t units = (by_height < by_width ? by_height : by_width) / 3;
    if (!units || units > INT32_MAX / 4)
        return false;
    *out_w = (uint32_t)(units * 4);
    *out_h = (uint32_t)(units * 3);
    return true;
}

/* A stick or trigger moved far enough to count as the player using the pad, past the drift of a resting one. */
enum { SYS_PAD_USE_AXIS = 8000 };
static inline bool Sys_PadAxisUsed(int value) { return value > SYS_PAD_USE_AXIS || value < -SYS_PAD_USE_AXIS; }

/* Whether the system cursor shows. The capture policy decides, and a fullscreen window played last with a pad never
 * shows it. */
static inline bool Sys_SystemCursorShown(bool capture_shows, bool fullscreen, bool pad_used_last) {
    return capture_shows && !(fullscreen && pad_used_last);
}

/* The render target for a swapchain of width by height at a scale, rounded to whole pixels and never under one pixel
 * on an axis, so a tiny window at a small scale still has a target. False when the size overflows 32 bits. */
static inline bool Sys_ScaledTargetSize(uint32_t width, uint32_t height, double scale, uint32_t *out_w, uint32_t *out_h) {
    double w = floor((double)width * scale + 0.5);
    double h = floor((double)height * scale + 0.5);
    if (!(w <= 4294967295.0 && h <= 4294967295.0) || !(scale > 0.0) || !width || !height)
        return false;
    if (w < 1.0)
        w = 1.0;
    if (h < 1.0)
        h = 1.0;
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return true;
}
/* The mode a window is in, read back from SDL: whether it is fullscreen and whether it holds a display mode of its own. */
static inline Sys_WindowMode Sys_WindowModeOf(bool fullscreen, bool exclusive) {
    return !fullscreen ? SYS_WINDOW_WINDOWED : exclusive ? SYS_WINDOW_FULLSCREEN : SYS_WINDOW_BORDERLESS;
}
#endif

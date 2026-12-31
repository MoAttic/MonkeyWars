/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The video rules the GPU devices (sys_gpu_sdl.c on SDL_GPU, sys_gpu_gl.c on GLES) and sys_video.c share, as plain functions with
 * no SDL and no device, so sys/tests/test_sys_hooks.c proves them without a window: the brightness range, the texture
 * filter a draw is sampled with, the filter that scales the render target to the window, the SDL window state of each
 * window mode, the sizes those modes take and when the system cursor shows. */
#ifndef SYS_VIDEO_POLICY_H
#define SYS_VIDEO_POLICY_H
#include "motech/viewport.h"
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

/* The sampler one draw is read with: the NEAREST or LINEAR sampler of the device, and in three_point 1 when the shader
 * blends three texels over the point sample. own is the R_Filter of the draw and pass_filter the filter in effect. */
static inline uint32_t Sys_SampleFilter(uint32_t own, uint32_t pass_filter, float *three_point) {
    *three_point = 0.0f;
    if (pass_filter == R_TEXFILTER_POINT)
        return (uint32_t)R_FILTER_NEAREST;
    if (own == R_FILTER_PICTURE)
        return (uint32_t)R_FILTER_LINEAR;
    if (own == R_FILTER_LINEAR && pass_filter == R_TEXFILTER_THREE_POINT) {
        *three_point = 1.0f;
        return (uint32_t)R_FILTER_NEAREST;
    }
    return own;
}

/* The render target is copied to the window as it is when the sizes match, and scaled by the linear filter only when
 * they differ and the world is smooth. Off, a scaled target keeps its hard pixels. */
static inline bool Sys_ScaleLinear(bool same_size, bool world_smooth) { return !same_size && world_smooth; }

/* The sampler filter of one draw. The composite draw scales the world picture by the world filter, any other draw keeps
 * its own. */
static inline uint32_t Sys_DrawFilter(bool composite, uint32_t own_filter, bool world_smooth) {
    if (!composite)
        return own_filter;
    return Sys_ScaleLinear(false, world_smooth) ? (uint32_t)R_FILTER_LINEAR : (uint32_t)R_FILTER_NEAREST;
}

/* Whether a draw holds each pixel of its picture hard, so a scaled picture keeps its squares: the three point filter of a
 * material, or an edge smoothing composite while the world is not smooth. */
static inline float Sys_DrawHard(bool edge_smoothing, float three_point, bool world_smooth) {
    return edge_smoothing && !world_smooth ? 1.0f : three_point;
}

/* The most pixels a render target holds: its RGBA8 bytes stay inside a 32 bit signed size, so the readback, the capture
 * and every size product hold on a 32 bit build. */
enum { SYS_TARGET_PIXELS_MAX = 0x1FFFFFFF };
/* The largest window edge the windowing layers take. */
enum { SYS_WINDOW_EDGE_MAX = 32767 };

/* What a render target takes on a device: no side past max_edge (0 when the device does not say) and no more than
 * SYS_TARGET_PIXELS_MAX pixels. motech_viewport_clamp cuts a size to it with its shape kept, and the present scales the
 * smaller picture up to the window. */
static inline MoTechViewportLimit Sys_TargetLimit(uint32_t max_edge) {
    return (MoTechViewportLimit){.max_side = max_edge ? max_edge : UINT32_MAX, .max_pixels = SYS_TARGET_PIXELS_MAX};
}

/* The kinds of a graphics device, ranked as the GPU layer picks among them. */
typedef enum { SYS_DEVICE_OTHER, SYS_DEVICE_CPU, SYS_DEVICE_VIRTUAL, SYS_DEVICE_INTEGRATED, SYS_DEVICE_DISCRETE } Sys_DeviceRank;

/* One device's kind and the largest edge of an image and framebuffer it makes. */
typedef struct {
    Sys_DeviceRank rank;
    uint32_t edge;
} Sys_DeviceEdge;

/* The edge every device the GPU layer may pick can make: the smallest among those of the best rank present. 0 when no
 * device names one. */
static inline uint32_t Sys_PickedDeviceEdge(const Sys_DeviceEdge *devices, size_t count) {
    Sys_DeviceRank best = SYS_DEVICE_OTHER;
    uint32_t edge = 0;
    for (size_t i = 0; devices && i < count; ++i) {
        const bool outranked = edge && devices[i].rank < best;
        if (!devices[i].edge || outranked)
            continue;
        if (!edge || devices[i].rank > best || devices[i].edge < edge)
            edge = devices[i].edge;
        best = devices[i].rank;
    }
    return edge;
}

/* Cuts a size to the shape r_aspectRatio names: the largest picture of that shape inside it. Choice 0 keeps the size. The
 * window shows the rest as bars, so the picture of a fixed ratio is never stretched. False for an unknown choice. */
static inline bool Sys_AspectCut(int choice, uint32_t *width, uint32_t *height) {
    static const uint32_t shapes[SYS_ASPECT_CHOICES][2] = {{0, 0}, {4, 3}, {16, 9}, {16, 10}, {21, 9}};
    if (choice < 0 || choice >= SYS_ASPECT_CHOICES)
        return false;
    if (choice == 0)
        return true;
    const uint64_t across = shapes[choice][0], down = shapes[choice][1];
    const uint64_t wide = ((uint64_t)*height * across + down / 2) / down;
    const uint64_t tall = ((uint64_t)*width * down + across / 2) / across;
    if (wide < *width)
        *width = wide ? (uint32_t)wide : 1u;
    else if (tall < *height)
        *height = tall ? (uint32_t)tall : 1u;
    return true;
}

/* The part of the window the render target is drawn into. A window of another aspect than the target takes the target
 * whole, scaled to the largest size that fits, centered, with the rest cleared to black: bars at the sides of a window
 * wider than the target and bars above and below a window taller than it. The picture is never stretched. A target
 * within one of its own pixels of the window's aspect is that window cut to a device limit, and fills it. */
typedef struct {
    uint32_t x, y, width, height;
} Sys_PresentRect;
static inline bool Sys_PresentFit(uint32_t source_width, uint32_t source_height, uint32_t window_width,
                                  uint32_t window_height, Sys_PresentRect *rect) {
    const bool sized = source_width && source_height && window_width;
    if (!sized || !window_height || !rect)
        return false;
    const uint64_t wide = (uint64_t)source_width * window_height; /* source aspect over window aspect, cross multiplied */
    const uint64_t tall = (uint64_t)window_width * source_height;
    uint32_t width = window_width, height = window_height;
    const uint64_t apart = wide > tall ? wide - tall : tall - wide;
    if (apart < (window_width > window_height ? window_width : window_height)) {
        /* the rounding of a cut target: the whole window */
    } else if (wide > tall) { /* the source is wider: it fills the width */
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

/* The part of a swapchain the render target is drawn into. A surface may make its swapchain smaller than its window
 * and scale it to the window, so the target is fitted to the window and that rectangle mapped into the swapchain. */
static inline bool Sys_PresentInto(uint32_t source_width, uint32_t source_height, uint32_t window_width,
                                   uint32_t window_height, uint32_t swap_width, uint32_t swap_height,
                                   Sys_PresentRect *rect) {
    Sys_PresentRect shown;
    if (!swap_width || !swap_height || !rect)
        return false;
    if (!Sys_PresentFit(source_width, source_height, window_width, window_height, &shown))
        return false;
    const uint32_t x = (uint32_t)((uint64_t)shown.x * swap_width / window_width);
    const uint32_t y = (uint32_t)((uint64_t)shown.y * swap_height / window_height);
    const uint32_t right = (uint32_t)(((uint64_t)(shown.x + shown.width) * swap_width + window_width / 2u) / window_width);
    const uint32_t bottom =
        (uint32_t)(((uint64_t)(shown.y + shown.height) * swap_height + window_height / 2u) / window_height);
    const uint32_t width = right > x ? right - x : 1u;
    *rect = (Sys_PresentRect){x, y, width, bottom > y ? bottom - y : 1u};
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

/* Whether the system cursor shows. The capture policy decides, a pad used last hides it in every window, and a fullscreen
 * window shows it only over a menu. Boot, a demo and play have no menu up, so they never show it there, with or without
 * the keyboard focus. */
static inline bool Sys_SystemCursorShown(bool capture_shows, bool fullscreen, bool menu_open, bool pad_used_last) {
    const bool mouse_in_use = capture_shows && !pad_used_last;
    const bool full_without_menu = fullscreen && !menu_open;
    return mouse_in_use && !full_without_menu;
}

/* The mode a window is in, read back from SDL: whether it is fullscreen and whether it holds a display mode of its own. */
static inline Sys_WindowMode Sys_WindowModeOf(bool fullscreen, bool exclusive) {
    if (!fullscreen)
        return SYS_WINDOW_WINDOWED;
    return exclusive ? SYS_WINDOW_FULLSCREEN : SYS_WINDOW_BORDERLESS;
}
#endif

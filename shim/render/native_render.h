/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_RENDER_H
#define N64C_NATIVE_RENDER_H

#include "renderer/r_public.h"
#include "renderer/r_ui.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_NATIVE_MAX_OVERLAYS = 16,
    N64C_NATIVE_MAX_VERTICES = N64C_NATIVE_MAX_OVERLAYS * 4,
    N64C_NATIVE_MAX_INDICES = N64C_NATIVE_MAX_OVERLAYS * 6,
    N64C_NATIVE_MAX_MATERIALS = N64C_NATIVE_MAX_OVERLAYS,
    N64C_NATIVE_MAX_BATCHES = N64C_NATIVE_MAX_OVERLAYS
};

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
    int32_t ref_width;
    int32_t ref_height;
} N64cNativeOverlay;

typedef struct {
    R_Vertex vertices[N64C_NATIVE_MAX_VERTICES];
    uint32_t indices[N64C_NATIVE_MAX_INDICES];
    R_Material materials[N64C_NATIVE_MAX_MATERIALS];
    R_Batch batches[N64C_NATIVE_MAX_BATCHES];
    R_DrawState draw_states[1];
} N64cNativeRenderScratch;

/* Clears pending native overlays and resets last telemetry snapshot. */
void n64c_native_render_reset(void);

/* Game-facing seam for SCENE_DRAWTRANSITIONCOLOROVERLAY.c on native 64-bit builds.
 * Submits a full-screen color transition overlay off guest GBI onto native R_UIBuilder quads. */
void n64c_native_render_submit_transition_overlay(uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                                                  int32_t ref_width, int32_t ref_height);

/* Submits an arbitrary color rectangle in reference coordinates into the native overlay queue. */
void n64c_native_render_submit_color_rect(uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t left,
                                          int32_t top, int32_t right, int32_t bottom,
                                          int32_t ref_width, int32_t ref_height);

/* Overlays dropped because the queue was full, and overlays refused for a reference size that is not positive. Each cause
 * prints one error line the first time it happens (native_report.h) and counts after. */
unsigned long n64c_native_render_dropped_count(void);
unsigned long n64c_native_render_refused_count(void);

bool n64c_native_render_has_pending(void);
size_t n64c_native_render_pending_count(void);

/* Builds a validated multi-pass R_CommandList from explicit overlay records using R_UIBuilder. */
bool n64c_native_render_build_overlay_list(const N64cNativeOverlay *overlays, size_t overlay_count,
                                           uint32_t viewport_width, uint32_t viewport_height,
                                           N64cNativeRenderScratch *scratch,
                                           R_CommandList *out_list, R_RenderStats *out_stats);

/* Consumes all queued native overlays for the current frame and builds a validated R_CommandList.
 * Returns false if no overlays were pending or building failed. */
bool n64c_native_render_consume_command_list(uint32_t viewport_width, uint32_t viewport_height,
                                             N64cNativeRenderScratch *scratch,
                                             R_CommandList *out_list, R_RenderStats *out_stats);

void n64c_native_render_record_stats(const R_RenderStats *stats);
bool n64c_native_render_last_stats(R_RenderStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif

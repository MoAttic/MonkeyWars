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

/* Build storage for one overlay list. It grows to the overlay count of the frame and holds the memory the built
 * R_CommandList points into, so release it only after the list is drawn. Start it zeroed. */
typedef struct {
    R_Vertex *vertices;
    uint32_t *indices;
    R_Material *materials;
    R_Batch *batches;
    size_t capacity; /* overlays the arrays hold */
    R_DrawState draw_states[1];
} N64cNativeRenderScratch;

/* Frees the arrays of a scratch and leaves it zeroed, ready to be used again. */
void n64c_native_render_scratch_release(N64cNativeRenderScratch *scratch);

/* Clears pending native overlays and resets last telemetry snapshot. The queue has no fixed size (ruling 2143). */
void n64c_native_render_reset(void);

/* Game-facing seam for SCENE_DRAWTRANSITIONCOLOROVERLAY.c on native 64-bit builds.
 * Submits a full-screen color transition overlay off guest GBI onto native R_UIBuilder quads. */
void n64c_native_render_submit_transition_overlay(uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                                                  int32_t ref_width, int32_t ref_height);

/* Submits an arbitrary color rectangle in reference coordinates into the native overlay queue. */
void n64c_native_render_submit_color_rect(uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t left,
                                          int32_t top, int32_t right, int32_t bottom,
                                          int32_t ref_width, int32_t ref_height);

/* Overlays dropped because memory for the queue ran out, and overlays refused for a reference size that is not positive. Each cause
 * prints one error line the first time it happens (native_report.h) and counts after. */
unsigned long n64c_native_render_dropped_count(void);
unsigned long n64c_native_render_refused_count(void);

bool n64c_native_render_has_pending(void);
size_t n64c_native_render_pending_count(void);

/* Builds a validated R_CommandList from the first overlays that fit one list (the renderer bounds a list's vertices),
 * using R_UIBuilder. used, when given, gets the number of records taken, skipped ones included. */
bool n64c_native_render_build_overlay_list(const N64cNativeOverlay *overlays, size_t overlay_count,
                                           uint32_t viewport_width, uint32_t viewport_height,
                                           N64cNativeRenderScratch *scratch,
                                           R_CommandList *out_list, R_RenderStats *out_stats,
                                           size_t *used);

/* Consumes the queued native overlays for the current frame that fit one validated R_CommandList. A frame past one
 * list keeps the rest queued, so call again until it returns false. Returns false if no overlays were pending or
 * building failed. */
bool n64c_native_render_consume_command_list(uint32_t viewport_width, uint32_t viewport_height,
                                             N64cNativeRenderScratch *scratch,
                                             R_CommandList *out_list, R_RenderStats *out_stats);

/* The same for the first limit queued overlays only, in submit order: the in order seam draws the run a list marker
 * names (n64c_dl_tags.h) and leaves the later overlays queued for their own markers. consumed gets the number of
 * records taken, also when the list is not drawn. Call again while consumed is below the run and not zero. */
bool n64c_native_render_consume_upto(uint32_t viewport_width, uint32_t viewport_height, size_t limit,
                                     N64cNativeRenderScratch *scratch, R_CommandList *out_list,
                                     R_RenderStats *out_stats, size_t *consumed);

void n64c_native_render_record_stats(const R_RenderStats *stats);
bool n64c_native_render_last_stats(R_RenderStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif

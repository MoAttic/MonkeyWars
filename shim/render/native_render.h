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

/* The guest's rectangle space: the RDP's native screen, which every fill rectangle is laid out on. */
#define N64C_NATIVE_REF_WIDTH 320
#define N64C_NATIVE_REF_HEIGHT 240

/* The renderer tells the seam whether the picture is widescreen (n64c_f3d_widescreen), which changes where the
 * interpreter places a fill. */
void n64c_native_render_set_widescreen(bool on);

/* Game-facing seam for a fill rectangle that must keep its place among the guest's draws (SetN64_DrawColorRectangle).
 * The game writes the fill into its list as two tagged no-ops (n64c_dl_tags.h) and the renderer draws it there, in
 * place of the fill's commands. True when that draw lands where the guest's fill would: the edges fit the list's 10 bits
 * and the picture is not widescreen, where the interpreter places a fill by its own rules. When false the game writes the
 * fill's guest commands. */
bool n64c_native_render_fill_in_list_exact(int32_t left, int32_t top, int32_t right, int32_t bottom);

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

void n64c_native_render_record_stats(const R_RenderStats *stats);
bool n64c_native_render_last_stats(R_RenderStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif

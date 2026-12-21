/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_RENDER_H
#define N64C_NATIVE_RENDER_H

#include "native_sprite.h"
#include "renderer/r_native.h"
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
    float left; /* in the reference space, whole numbers for a queued overlay, any value for a placed fill */
    float top;
    float right;
    float bottom;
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
    R_Texture textures[1]; /* the texture of a sprite list, which the built mesh points to until the scratch is reused */
    uint8_t *minified;     /* the box filtered copy of a texture a sprite shrinks, when it needs one */
    size_t minified_capacity;
} N64cNativeRenderScratch;

/* Frees the arrays of a scratch and leaves it zeroed, ready to be used again. */
void n64c_native_render_scratch_release(N64cNativeRenderScratch *scratch);

/* Native textures. A texture is registered once by its content: the same width, height and RGBA8 bytes give the same id
 * on every call, and the registry holds one immutable copy for as long as the process runs, so the pointer in an
 * R_Texture it hands out stays valid and a draw can name the texture by its id (24 bits). The registry grows as needed. */
#define N64C_NATIVE_TEXTURE_MAX_ID 0xffffffu

/* Registers a texture and returns its id (1 or more), or 0 when the size is empty or past the renderer's bounds or memory
 * ran out. The pixels are copied, rows top to bottom, 4 bytes a pixel. */
uint32_t n64c_native_texture_register(uint32_t width, uint32_t height, const uint8_t *rgba8);

/* The registered texture of an id. False for an id that was never handed out. */
bool n64c_native_texture_get(uint32_t id, R_Texture *out);

/* How many distinct textures are registered. */
size_t n64c_native_texture_count(void);

/* The textured rectangle (N64cNativeSprite) and its placement hook are in native_sprite.h. */

/* Builds the R_CommandList of one textured rectangle on a viewport, as n64c_native_render_build_overlay_list builds a
 * fill. False when the texture is unknown, the rectangle or texture area is empty, or the texture area lies outside the
 * texture. */
bool n64c_native_render_build_sprite_list(const N64cNativeSprite *sprite, uint32_t viewport_width,
                                          uint32_t viewport_height, N64cNativeRenderScratch *scratch,
                                          R_CommandList *out_list, R_RenderStats *out_stats);

/* Clears pending native overlays and resets last telemetry snapshot. The queue has no fixed size. */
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

/* The renderer tells the seam whether the picture is widescreen, which changes where the interpreter places a fill
 * (the rules are in native_widescreen.h). */
void n64c_native_render_set_widescreen(bool on);
/* What the renderer last told the seam. */
bool n64c_native_render_widescreen(void);

/* Game-facing seam for a fill rectangle that must keep its place among the guest's draws (SetN64_DrawColorRectangle).
 * The game submits the fill to the native queue at its list place (native_queue_fill) and the renderer draws it
 * there, in place of the fill's commands. True when that draw lands where the guest's fill would: the edges fit the list's 10 bits
 * and the picture is not widescreen, where the interpreter places a fill by its own rules. When false the game writes the
 * fill's guest commands. */
bool n64c_native_render_fill_in_list_exact(int32_t left, int32_t top, int32_t right, int32_t bottom);

/* Overlays dropped because memory for the queue ran out, and overlays refused for a reference size that is not positive. Each cause
 * prints one error line the first time it happens (native_report.h) and counts after. */
unsigned long n64c_native_render_dropped_count(void);
unsigned long n64c_native_render_refused_count(void);

bool n64c_native_render_has_pending(void);
size_t n64c_native_render_pending_count(void);

/* Takes the queued overlays whole as a malloc'd copy the caller frees, and empties the queue. False when none were
 * queued. The renderer keeps the copy for every picture of the same game frame: the queue itself
 * serves one picture only, so a retrace that shows the frame again would show it without its fade. */
bool n64c_native_render_take_overlays(N64cNativeOverlay **out, size_t *count);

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

/* In order native mesh and quad draws (r_native.h). The game submits a draw, gets its id, and queues the id at the place
 * of its list the draw belongs (native_queue_draw, render/native_queue.h). The renderer draws it there, in list
 * order with the draws around it. The translated list names the draw by id and not by value, so a replay of the
 * translated list draws it again.
 * The store keeps a draw until the game releases it. Release the draws of lists that no replay will run again,
 * for example everything older than the frame before last, with n64c_native_render_release_before.
 * Ids are never zero. Zero means the draw was refused (invalid, or memory ran out). */
uint64_t n64c_native_render_submit_draw(const R_NativeDraw *draw);
/* Builds count 2D quads under one material in a design space and submits them as one draw. scissor is in design pixels. */
uint64_t n64c_native_render_submit_quads(const R_Quad *quads, size_t count, R_MaterialHandle material,
                                         float ref_width, float ref_height, const R_Scissor *scissor);
/* One 2D quad with a colour on each corner (top left, top right, bottom right, bottom left, red green blue alpha), in the
 * design space ref_width by ref_height with the origin at the top left, as one draw. The colours blend linearly over the
 * two triangles that split the quad on its top left to bottom right diagonal. Zero when the quad is empty. */
uint64_t n64c_native_render_submit_gradient(float left, float top, float right, float bottom, const uint8_t rgba[4][4],
                                            float ref_width, float ref_height);
/* Sets the lookup the extractor asks for the engine's published sample of each matrix operand (the frame interpolation,
 * render/native_interp.h, supplies it). Draws extracted afterwards keep the factors of the matrices that move. NULL
 * clears it. Set once at start, before lists are translated. */
void n64c_native_render_set_matrix_sample(bool (*sample)(void *user, const void *matrix, R_NativeInterpFactor *out),
                                          void *user);
/* The user pointer the matrix sample lookup was set with, NULL when none is set. */
void *n64c_native_render_matrix_sample_user(void);
/* The sample the frame interpolation published for a guest matrix record (the previous and current tick and its kind),
 * as a native draw keeps it among its factors. False when none was published or the matrix did not move. */
bool native_render_sample(const void *matrix, R_NativeInterpFactor *out);
/* The id the next submitted draw gets. A caller keeps it as a release mark. */
uint64_t n64c_native_render_next_draw_id(void);
/* Frees every stored draw with an id below the given one. A draw being drawn is freed when its draw ends. */
void n64c_native_render_release_before(uint64_t id);
/* Frees the one stored draw with this id (a list that named it no longer runs). A draw being drawn is freed when its draw
 * ends. An unknown or freed id does nothing. */
void n64c_native_render_release(uint64_t id);
/* The renderer's side: holds a draw for drawing, then puts it back. NULL when the id is unknown or released and nobody
 * holds it. A draw released while held stays drawable until its last holder puts it back. */
const R_NativeDraw *n64c_native_render_draw_acquire(uint64_t id);
void n64c_native_render_draw_put(uint64_t id);
/* Stored draws now. */
size_t n64c_native_render_draw_count(void);

void n64c_native_render_record_stats(const R_RenderStats *stats);
bool n64c_native_render_last_stats(R_RenderStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif

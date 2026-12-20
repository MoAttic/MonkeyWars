/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_PRESENT_H
#define N64C_NATIVE_PRESENT_H

#include "native_item_place.h"
#include "native_list.h"
#include "renderer/r_native.h"
#include "renderer/r_public.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The standalone present of a frame, with no Fast3D in it: the list the game built (what n64c_dl_translate returns) is
 * walked for the tags the game wrote for the native renderer (native_list.h), each becomes a native draw, the draws
 * become the passes of one renderer command list (R_NativeBuildPasses), and a backend draws it. The backend is the three
 * calls of the platform's video (Sys_UpdateRenderResources, Sys_Render, Sys_CaptureFrame), handed in so the unit tests
 * run the module with a fake and the game wires the real ones.
 *
 * What the picture holds is what the game converted. A guest command in the list is not drawn and is counted, and so is
 * a native draw this path cannot make yet (it names the guest's own matrices, such as the sky fan, or it names a draw the
 * store no longer holds). Fills, rectangles and 2D quad draws are laid on the target by the placement hook
 * (n64c_native_present_set_place), which puts each where the HUD, border and aspect rules of its spans send it. With no
 * hook they are the 320 by 240 screen of the RDP scaled to the target. */
typedef struct {
    bool (*update_resources)(void *user, const R_Mesh *resources, size_t keep); /* Sys_UpdateRenderResources */
    bool (*render)(void *user, const R_CommandList *commands);                  /* Sys_Render */
    bool (*capture)(void *user, const char *path);                              /* Sys_CaptureFrame, may be NULL */
    void *user;
} N64cPresentBackend;

typedef struct {
    size_t items;      /* tags read from the list: fills, rectangles and draws */
    size_t fills;
    size_t texrects;
    size_t depth_clears; /* mid frame depth fills the passes honour: a later pass clears depth and keeps the colour */
    size_t draws;
    size_t passes;     /* passes drawn */
    size_t foreign;    /* guest commands in the list the native renderer does not draw */
    size_t skipped_unsupported;    /* draws that need the guest's own matrices or the frame's lights */
    size_t skipped_missing;        /* draws, textures or materials that were not there or were refused */
    size_t missing_draws;          /* of those, the draws the store no longer held when the frame asked for them */
} N64cPresentStats;

typedef struct N64cNativePresent N64cNativePresent;

/* NULL when memory ran out or the backend has no render call. The backend is copied. */
N64cNativePresent *n64c_native_present_open(const N64cPresentBackend *backend);
void n64c_native_present_close(N64cNativePresent *present);

/* Walks the list at root and draws the frame on a target of target_width by target_height, cleared to clear (black when
 * NULL). False when the backend refused the frame or memory ran out. stats may be NULL. A frame with nothing to draw is
 * drawn as the clear colour. */
bool n64c_native_present_frame(N64cNativePresent *present, const uintptr_t *root, uint32_t target_width,
                               uint32_t target_height, const float clear[4], N64cPresentStats *stats);

/* Draws the items of a list the caller already holds (n64c_native_list_walk made it, or the frame interpolation kept it)
 * as n64c_native_present_frame draws the items of a root. list_ok false is a list that could not be read in full and
 * draws nothing. The list is only read: the caller frees it. */
bool n64c_native_present_list(N64cNativePresent *present, const N64cList *list, bool list_ok, uint32_t target_width,
                              uint32_t target_height, const float clear[4], N64cPresentStats *stats);

/* A hook run on every stored draw before it joins the frame. It may return a copy of the draw that the frame draws
 * instead, and the copy may borrow the vertices, normals and indices of the original, which stays held until the frame is
 * released. The hook owns the copy's memory and keeps it valid until the present call returns: the frame never frees it.
 * NULL keeps the draw as it is. Frame interpolation uses it to set the matrices of the tick in between. */
typedef R_NativeDraw *(*N64cPresentDrawFilter)(void *user, const R_NativeDraw *draw);
void n64c_native_present_set_filter(N64cNativePresent *present, N64cPresentDrawFilter filter, void *user);

/* Whether a mesh draw is a menu's 3D preview, which is mapped into the centred 4:3 frame: it has vertices, is clipped by
 * a viewport or scissor, belongs to no split screen panel, and that clip leaves out part of the draw's reference space.
 * The world of a one player match is drawn through the whole view and is no preview, so it fills the target. */
bool n64c_native_present_is_preview(const R_NativeDraw *draw, const N64cListPlace *place);

/* Whether a placed rectangle (left, top, right, bottom in target pixels) covers the whole target, to half a pixel. */
bool n64c_native_present_covers_target(const float rect[4], float target_w, float target_h);

/* Moves the menu 3D previews (draws with fit_frame) among the first backdrop_end draws to just after them, keeping every
 * other order, so the page's wallpaper, drawn last of those, does not paint over them. backdrop_end is the count of draws
 * up to and including the wallpaper: 0 or past count changes nothing. False only when memory ran out (the order stays). */
bool n64c_native_present_previews_after_backdrop(const R_NativeDraw **draws, size_t count, size_t backdrop_end);

/* The last frame's picture to a file through the backend's capture. False when the backend has none or it failed. */
bool n64c_native_present_capture(N64cNativePresent *present, const char *path);

#ifdef __cplusplus
}
#endif

#endif

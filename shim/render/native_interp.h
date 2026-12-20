/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_INTERP_H
#define N64C_NATIVE_INTERP_H

#include "native_extract.h"
#include "native_present.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Live frame interpolation for the native renderer, with no Fast3D in it. The game runs at its fixed tick rate and the
 * display runs at any rate, so a picture the game built is shown again between ticks with the matrices the engine moves
 * (code/renderer/r_interp.h) set part of the way from the tick before to the tick it was built on.
 *
 * Capture is double buffered by colour image: the frame group of a tick is kept as the list of native items it drew
 * (draws held in the store, fills and rectangles as written) and replaces the frame the same image held before. The loop
 *   group_begin, task for each task the tick ran, group_end,
 *   select to pick the frame the presented image shows,
 *   draw at alpha, present, and read for a picture taken back
 * has the shape the retained frame of the interpreter had, so the boot frame loop can swap one for the other.
 *
 * The draw at alpha is pure arithmetic on the matrices: the factors of each draw are evaluated at alpha (exact at 0 and 1,
 * rotation by shortest arc, translation and scale linearly, a camera split from its lens) and multiplied in the guest's
 * order. Alpha comes from the caller's accumulator and nothing here reads a clock, a frame rate or a target size, so the
 * picture is the same at 10000 frames a second and at any resolution. A camera cut or a teleport is a snapped sample
 * (prev equals curr) and shows no smear. With no new group the same frame draws the same picture at the same alpha, which
 * is what a paused game shows. */
typedef struct {
    /* Shows the last drawn picture and flips (Sys_Present of the platform). NULL when drawing already shows it. */
    bool (*present)(void *user);
    /* Reads the last drawn picture back as w by h RGBA words, row 0 on top. NULL when the platform cannot. */
    bool (*read)(void *user, uint32_t *rgba, uint32_t w, uint32_t h);
    void *user;
} N64cInterpDisplay;

typedef struct N64cNativeInterp N64cNativeInterp;

/* NULL when memory ran out or there is no present. The display may be NULL. */
N64cNativeInterp *n64c_native_interp_open(N64cNativePresent *present, const N64cInterpDisplay *display);
void n64c_native_interp_close(N64cNativeInterp *interp);

/* The size of the target a draw lands on, in pixels. Only the placement of the 2D items reads it. */
void n64c_native_interp_set_target(N64cNativeInterp *interp, uint32_t width, uint32_t height);

/* The translator's hooks (N64cDlHooks.matrix_bound and build_tick) that tell the interpolation which engine sample each
 * matrix operand of the list holds, and the extractor hook that reads it back. matrix_bound runs while a list is
 * translated, so the user pointer of the translation's hooks is the interpolation. */
void n64c_native_interp_matrix_bound(void *interp, const uintptr_t cmd[2], uintptr_t guest_addr);
void n64c_native_interp_build_tick(void *interp, uint32_t tick16);
bool n64c_native_interp_matrix_sample(void *interp, const void *matrix, R_NativeInterpFactor *out);

/* Before the tick's tasks run: forgets the matrix samples of the tick before and starts an empty group. */
void n64c_native_interp_group_begin(N64cNativeInterp *interp);
/* A task of the group, with the root the extractor returned for it and the physical address of the colour image it drew. */
void n64c_native_interp_task(N64cNativeInterp *interp, const uintptr_t *root, uint32_t surface);
/* After the tasks: 0 when none ran, else 1, plus 2 when the group is kept for interpolation (one task, moving matrices).
 * A group that is not kept leaves no frame behind, of its image or of any other: the picture the game drew last is the one
 * the window shows, and an older frame must not be replayed over it. */
int n64c_native_interp_group_end(N64cNativeInterp *interp);
/* The serial of the frame the colour image at physical shows, or 0 when there is none. sequence nonzero keeps only a frame
 * with a moving 3D camera (a game frame with menus over it stays on the picture the game drew). */
uint64_t n64c_native_interp_select(N64cNativeInterp *interp, uint32_t physical, int sequence);
/* How many draws of the selected frame moved with the last draw. */
unsigned n64c_native_interp_active_transforms(const N64cNativeInterp *interp);
/* The late mouse look of the next draw, in radians (yaw right, pitch up), 0 and 0 for none. The camera of that picture turns by
 * it on top of the pose the game tick built, so the mouse shows on this display frame and not on the next tick. It stays until
 * set again. */
void n64c_native_interp_set_late_look(N64cNativeInterp *interp, float yaw, float pitch);
/* Draws the selected frame at alpha from 0 to 1 (NaN and out of range are cut to the ends). 1 on success. */
int n64c_native_interp_draw(N64cNativeInterp *interp, float alpha);
int n64c_native_interp_present(N64cNativeInterp *interp);
int n64c_native_interp_read(N64cNativeInterp *interp, uint32_t *rgba, uint32_t w, uint32_t h);

#ifdef __cplusplus
}
#endif

#endif

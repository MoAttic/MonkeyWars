/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_FRAME_INTERP_H
#define R_FRAME_INTERP_H

#include "r_list_present.h"
#include "renderer/r_draw.h"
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
} R_FrameInterpDisplay;

typedef struct R_FrameInterp R_FrameInterp;

/* NULL when memory ran out or there is no present. The display may be NULL. */
R_FrameInterp *R_FrameInterpOpen(R_Present *present, const R_FrameInterpDisplay *display);
void R_FrameInterpClose(R_FrameInterp *interp);

/* The size of the target a draw lands on, in pixels. Only the placement of the 2D items reads it. */
void R_FrameInterpSetTarget(R_FrameInterp *interp, uint32_t width, uint32_t height);

/* The translator's hooks (R_TranslateHooks.matrix_bound and build_tick) that tell the interpolation which engine sample each
 * matrix operand of the list holds, and the lookup the model capture reads it back with. matrix_bound runs while a list is
 * translated, so the user pointer of the translation's hooks is the interpolation. */
void R_FrameInterpMatrixBound(void *interp, const uintptr_t cmd[2], uintptr_t guest_addr);
void R_FrameInterpBuildTick(void *interp, uint32_t tick16);
bool R_FrameInterpMatrixSample(void *interp, const void *matrix, R_InterpFactor *out);

/* Before the tick's tasks run: forgets the matrix samples of the tick before and starts an empty group. */
void R_FrameInterpGroupBegin(R_FrameInterp *interp);
/* A task of the group, with the root its translation returned and the physical address of the colour image it drew. */
void R_FrameInterpList(R_FrameInterp *interp, const R_List *scene, uint32_t surface);
void R_FrameInterpTask(R_FrameInterp *interp, const uintptr_t *root, uint32_t surface);
/* After the tasks: 0 when none ran, else 1, plus 2 when the group is kept for interpolation (one task, moving matrices).
 * A group that is not kept leaves no frame behind, of its image or of any other: the picture the game drew last is the one
 * the window shows, and an older frame must not be replayed over it. */
int R_FrameInterpGroupEnd(R_FrameInterp *interp);
/* The serial of the frame the colour image at physical shows, or 0 when there is none. sequence nonzero keeps only a frame
 * with a moving 3D camera (a game frame with menus over it stays on the picture the game drew). */
uint64_t R_FrameInterpSelect(R_FrameInterp *interp, uint32_t physical, int sequence);
/* How many draws of the selected frame moved with the last draw. */
unsigned R_FrameInterpActiveTransforms(const R_FrameInterp *interp);
/* The late mouse look of the next draw, in radians (yaw right, pitch up), 0 and 0 for none. The camera of that picture turns by
 * it on top of the pose the game tick built, so the mouse shows on this display frame and not on the next tick. It stays until
 * set again. */
void R_FrameInterpSetLateLook(R_FrameInterp *interp, float yaw, float pitch);
/* Draws the selected frame at alpha from 0 to 1 (NaN and out of range are cut to the ends). 1 on success. */
int R_FrameInterpDraw(R_FrameInterp *interp, float alpha);
int R_FrameInterpPresent(R_FrameInterp *interp);
int R_FrameInterpRead(R_FrameInterp *interp, uint32_t *rgba, uint32_t w, uint32_t h);

#ifdef __cplusplus
}
#endif

#endif

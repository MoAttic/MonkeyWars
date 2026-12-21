/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The draw store: owned native mesh and quad draws that a frame names by id, plus the matrix sample seam.
 */
#ifndef R_RENDER_H
#define R_RENDER_H

#include "renderer/r_draw.h"
#include "renderer/r_public.h"
#include "renderer/r_ui.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Clears every stored draw and the last telemetry snapshot. */
void R_RenderReset(void);

/* In order native mesh and quad draws (r_draw.h). The game submits a draw, gets its id, and queues the id at the place
 * of its list the draw belongs (R_QueueDraw, renderer/r_queue.h). The renderer draws it there, in list
 * order with the draws around it.
 * The store keeps a draw until the game releases it. Release the draws of lists that no replay will run again,
 * for example everything older than the frame before last, with R_RenderReleaseBefore.
 * Ids are never zero. Zero means the draw was refused (invalid, or memory ran out). Each refusal prints one error line
 * the first time it happens (r_report.h). */
uint64_t R_RenderSubmitDraw(const R_Draw *draw);
/* Builds count 2D quads under one material in a design space and submits them as one draw. scissor is in design pixels. */
uint64_t R_RenderSubmitQuads(const R_Quad *quads, size_t count, R_MaterialHandle material,
                                         float ref_width, float ref_height, const R_Scissor *scissor);
/* One 2D quad with a colour on each corner (top left, top right, bottom right, bottom left, red green blue alpha), in the
 * design space ref_width by ref_height with the origin at the top left, as one draw. The colours blend linearly over the
 * two triangles that split the quad on its top left to bottom right diagonal. Zero when the quad is empty. */
uint64_t R_RenderSubmitGradient(float left, float top, float right, float bottom, const uint8_t rgba[4][4],
                                            float ref_width, float ref_height);
/* Sets the lookup the model capture asks for the engine's published sample of each matrix operand (the frame interpolation,
 * renderer/r_frame_interp.h, supplies it). Draws captured afterwards keep the factors of the matrices that move. NULL
 * clears it. Set once at start, before lists are translated. */
void R_RenderSetMatrixSample(bool (*sample)(void *user, const void *matrix, R_InterpFactor *out),
                                          void *user);
/* The user pointer the matrix sample lookup was set with, NULL when none is set. */
void *R_RenderMatrixSampleUser(void);
/* The sample the frame interpolation published for a matrix record (the previous and current tick and its kind),
 * as a native draw keeps it among its factors. False when none was published or the matrix did not move. */
bool R_RenderSample(const void *matrix, R_InterpFactor *out);
/* The id the next submitted draw gets. A caller keeps it as a release mark. */
uint64_t R_RenderNextDrawId(void);
/* Frees every stored draw with an id below the given one. A draw being drawn is freed when its draw ends. */
void R_RenderReleaseBefore(uint64_t id);
/* Frees the one stored draw with this id (a list that named it no longer runs). A draw being drawn is freed when its draw
 * ends. An unknown or freed id does nothing. */
void R_RenderRelease(uint64_t id);
/* The renderer's side: holds a draw for drawing, then puts it back. NULL when the id is unknown or released and nobody
 * holds it. A draw released while held stays drawable until its last holder puts it back. */
const R_Draw *R_RenderDrawAcquire(uint64_t id);
void R_RenderDrawPut(uint64_t id);
/* Stored draws now. */
size_t R_RenderDrawCount(void);

void R_RenderRecordStats(const R_RenderStats *stats);
bool R_RenderLastStats(R_RenderStats *out_stats);

#ifdef __cplusplus
}
#endif

#endif

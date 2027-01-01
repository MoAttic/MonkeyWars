/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The picture of the Tiny benchmark, drawn on the processor alone. It takes the command
 * list that the renderer builds for a GPU device (renderer/r_public.h) and follows the same rules
 * for depth, fog, cut outs and blending. It draws what the scene of the benchmark uses and refuses
 * every other state. Only the benchmark and its test link it: the game draws on a GPU.
 */
#ifndef TINY_VIEW_H
#define TINY_VIEW_H

#include <stddef.h>
#include <stdint.h>

#include "motech/workers.h"
#include "renderer/r_public.h"

/** The picture. Made by Tiny_ViewCreate and freed by Tiny_ViewDestroy. */
typedef struct TinyView TinyView;

/** The steps of a picture that a run can measure. */
typedef enum TinyStage {
    TINY_STAGE_CLEAR,     /* the color and the depth of a pass */
    TINY_STAGE_TRANSFORM, /* corners through the matrix */
    TINY_STAGE_CLIP,   /* what lies outside, the cut at the near plane and the way to the screen */
    TINY_STAGE_SETUP,  /* how the values of a triangle change, and the ends of its rows */
    TINY_STAGE_DEPTH,  /* the depth test */
    TINY_STAGE_SAMPLE, /* the texture with its perspective */
    TINY_STAGE_SHADE,  /* the light and the cut outs */
    TINY_STAGE_FOG,
    TINY_STAGE_BLEND, /* the blend and the write of the pixels */
    TINY_STAGE_HUD,   /* all of a layer that stands on the screen without a depth */
    TINY_STAGES
} TinyStage;

/** The time of each stage, added up over the threads. A share of the work is measured and stands
 * for the whole. ns holds the reads of the clock too, and reads tells how many it holds. */
typedef struct TinyStages {
    uint64_t ns[TINY_STAGES], reads[TINY_STAGES];
} TinyStages;

/** What a picture is made with. */
typedef struct TinyViewSpec {
    uint32_t width, height; /* in pixels, each from 1 to TINY_VIEW_EDGE */
    /* The threads that draw. The pixels are the same on any number of them. */
    MoTechWorkers workers;
    /* The clock that measures the stages, which every thread may read, or nullptr to measure none.
     */
    uint64_t (*now_ns)(void);
} TinyViewSpec;

/**
 * Makes a picture of a size.
 * @param spec The size, the threads and the clock.
 * @return The picture, nullptr for another size, a table without threads or without memory.
 */
[[nodiscard]] TinyView *Tiny_ViewCreate(const TinyViewSpec *spec);

/** The longest side of a picture. */
enum { TINY_VIEW_EDGE = 8192 };

/**
 * Frees a picture.
 * @param view The picture, or nullptr for none.
 */
void Tiny_ViewDestroy(TinyView *view);

/**
 * Draws every pass of a list. The depth starts at the far end of 1 and ends with the draw.
 * @param view The picture.
 * @param list A list that R_Validate accepts.
 * @return True when all of it was drawn. False for a list that is not valid, for a state that this
 * picture does not draw and without memory.
 */
[[nodiscard]] bool Tiny_ViewDraw(TinyView *view, const R_CommandList *list);

/**
 * Gives the pixels of the last draw.
 * @param view The picture.
 * @return Width times height pixels, 0xAABBGGRR from the top left.
 */
const uint32_t *Tiny_ViewPixels(const TinyView *view);

/**
 * Gives the triangles of the last draw that lay in front of the eye and faced it.
 * @param view The picture.
 * @return The count.
 */
size_t Tiny_ViewTriangles(const TinyView *view);

/**
 * Gives the stages of the last draw.
 * @param view The picture.
 * @return Their times, all 0 without a clock.
 */
const TinyStages *Tiny_ViewStages(const TinyView *view);

#endif

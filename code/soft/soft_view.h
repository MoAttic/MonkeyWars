/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The software picture, drawn on the processor alone. It takes the command list that the
 * renderer builds for a GPU device (renderer/r_public.h) and follows the rules of the mesh shaders
 * (code/sys/shaders). The software device of the game (code/sys/sys_gpu_soft.c) and the Tiny
 * benchmark (code/tiny) draw with it.
 *
 * It differs from a GPU in these points. An image that is drawn small is read from its nearest
 * smaller level and not from a mix of two. A soft surface fades near the depth that stands in the
 * canvas when it is drawn, so no second picture of the scene depth is needed.
 */
#ifndef SOFT_VIEW_H
#define SOFT_VIEW_H

#include <stddef.h>
#include <stdint.h>

#include "motech/workers.h"
#include "renderer/r_public.h"
#include "soft/soft_image.h"
#include "sys/sys_gpu_material.h"

/** The picture. Made by Soft_ViewCreate and freed by Soft_ViewDestroy. */
typedef struct SoftView SoftView;

/** The steps of a picture that a run can measure. */
typedef enum SoftStage {
    SOFT_STAGE_SHADOW,    /* the bodies as the lights see them */
    SOFT_STAGE_KEEP,      /* the light of walls that are kept, made once */
    SOFT_STAGE_CLEAR,     /* the color and the depth of a pass */
    SOFT_STAGE_TRANSFORM, /* corners through the matrix */
    SOFT_STAGE_CLIP,   /* what lies outside, the cut at the near plane and the way to the screen */
    SOFT_STAGE_SETUP,  /* how the values of a triangle change, and the ends of its rows */
    SOFT_STAGE_DEPTH,  /* the depth test */
    SOFT_STAGE_SAMPLE, /* the texture with its perspective */
    SOFT_STAGE_SHADE,  /* the light and the cut outs, and all of a state that is not plain */
    SOFT_STAGE_FOG,
    SOFT_STAGE_BLEND, /* the blend and the write of the pixels */
    SOFT_STAGE_HUD,   /* all of a layer that stands on the screen without a depth */
    SOFT_STAGES
} SoftStage;

/** The time of each stage, added up over the threads. A share of the work is measured and stands
 * for the whole. ns holds the reads of the clock too, and reads tells how many it holds. */
typedef struct SoftStages {
    uint64_t ns[SOFT_STAGES], reads[SOFT_STAGES];
} SoftStages;

/** What a picture is made with. */
typedef struct SoftViewSpec {
    uint32_t width, height; /* in pixels, whose bytes fit the memory */
    /* The threads that draw. The pixels are the same on any number of them. */
    MoTechWorkers workers;
    /* The clock that measures the stages, which every thread may read, or nullptr to measure none.
     */
    uint64_t (*now_ns)(void);
} SoftViewSpec;

/** What a picture shows. */
typedef struct SoftFrame {
    const R_CommandList *list; /* with at least one pass, one that R_ListResolve gave */
    const SoftImages *images;  /* the textures of the list */
    Sys_GpuPicture look;
    bool alone; /* the calling thread draws all of it */
} SoftFrame;

/**
 * Makes a picture of a size.
 * @param spec The size, the threads and the clock.
 * @return The picture, nullptr for another size, a table without threads or without memory.
 */
[[nodiscard]] SoftView *Soft_ViewCreate(const SoftViewSpec *spec);

/**
 * Frees a picture.
 * @param view The picture, or nullptr for none.
 */
void Soft_ViewDestroy(SoftView *view);

/**
 * Draws every pass of a list. The depth starts at the far end of 1 and ends with the draw.
 * @param view The picture.
 * @param frame What to draw.
 * @return nullptr when all of it was drawn, else the reason why not.
 */
[[nodiscard]] const char *Soft_ViewDraw(SoftView *view, const SoftFrame *frame);

/**
 * Gives the pixels of the last draw.
 * @param view The picture.
 * @return Width times height pixels, 0xAABBGGRR from the top left.
 */
uint32_t *Soft_ViewPixels(const SoftView *view);

/**
 * Gives the triangles of the last draw that lay in front of the eye and faced it.
 * @param view The picture.
 * @return The count.
 */
size_t Soft_ViewTriangles(const SoftView *view);

/**
 * Gives the stages of the last draw.
 * @param view The picture.
 * @return Their times, all 0 without a clock.
 */
const SoftStages *Soft_ViewStages(const SoftView *view);

#endif

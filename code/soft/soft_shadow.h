/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shadow atlas of the software picture: the bodies of a frame as its lights see them,
 * one square for a light and a body (motech/shadow.h). The threads draw one square each. The atlas
 * has only the rows that hold a square.
 */
#ifndef SOFT_SHADOW_H
#define SOFT_SHADOW_H

#include <stddef.h>
#include <stdint.h>

#include "motech/workers.h"
#include "renderer/r_public.h"
#include "soft/soft_image.h"

/** The atlas. It is zero before the first frame with a shadow. */
typedef struct SoftShadows {
    float *depth; /* rows from the top, 1 where nothing casts */
    size_t room;
    uint32_t side; /* texels in a row */
} SoftShadows;

/** What casts. */
typedef struct SoftCasters {
    const R_CommandList *list; /* with its kept meshes resolved */
    const R_LightSet *set;     /* of the list, with at least one tile */
    const SoftImages *images;
    MoTechWorkers workers;
    bool alone; /* the calling thread draws all of it */
} SoftCasters;

/**
 * Draws every square of a frame.
 * @param shadows The atlas.
 * @param casters What casts.
 * @return False without memory.
 */
[[nodiscard]] bool Soft_ShadowsDraw(SoftShadows *shadows, const SoftCasters *casters);

/**
 * Frees an atlas and leaves it zero.
 * @param shadows The atlas.
 */
void Soft_ShadowsFree(SoftShadows *shadows);

#endif

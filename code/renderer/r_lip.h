/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lips that close the part joins of a moving model.
 *
 * A gun of the cartridge is several shells on several bones: a barrel, a housing, a sight. The faces its player was not meant
 * to see are left out, so a shell ends in an open rim right beside its neighbour. The two rims share no corner and no bone,
 * and a thin line of the world shows between them. The console hid it under its coverage anti aliasing.
 *
 * Each open rim gets a lip: a strip that goes on in the plane of its face for a small share of the size of the model, so it
 * reaches under the next shell. The lip stands on the bone of its rim, so it follows every pose and needs no neighbour. A model
 * of one shell joins nothing and gets none, and so does a surface the eye sees through. */
#ifndef R_LIP_H
#define R_LIP_H

#include "assets/pack_model.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How far a lip reaches, as a share of the diagonal of the box around the corners of the model. */
#define R_LIP_SHARE 0.002f

/** The open rims of a model. Both arrays are nullptr for a model with none. */
typedef struct R_Lips {
    bool *rim;        /* for each index of the model, whether the edge from it to the next corner of its face is a rim */
    float (*push)[3]; /* for each vertex, the way from a rim corner to the edge of its lip */
} R_Lips;

/**
 * Finds the open rims of a model.
 * @param model Pack model whose references all land inside its arrays.
 * @param out Receives the rims. R_LipsFree empties it.
 * @return True, or false when memory ran out. out is then empty.
 */
[[nodiscard]] bool R_LipsFind(const Pack_Model *model, R_Lips *out);

/**
 * Frees the rims of a model.
 * @param lips Rims to empty.
 */
void R_LipsFree(R_Lips *lips);

#ifdef __cplusplus
}
#endif

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lips that close the part joins of a moving model.
 *
 * A gun of the cartridge is several shells on several bones: a barrel, a housing, a sight. The faces its player was not meant
 * to see are left out, so a shell ends in an open rim. Where the short rim of a housing lies on the long rim of a barrel the two
 * share no corner and no bone, and a thin line of the world shows along the join. The console hid it under its coverage anti
 * aliasing.
 *
 * Two rims of different shells that run along each other each get a lip: a strip that goes on in the plane of the face for a
 * small share of the size of the model, so the shells overlap. A lip stands on the bone of its rim and follows every pose. The
 * rims are compared between the stored corners, since the bones of a gun share one space at rest. A rim that ends in the open or
 * only touches another shell, as the ring of a sight does, is outline. A lip there would show as a line of its own, so it gets
 * none. */
#ifndef R_LIP_H
#define R_LIP_H

#include "assets/pack_model.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How far a lip reaches, and how far apart two rims that meet may be, as a share of the diagonal of the box around the corners of
 * the model. */
#define R_LIP_SHARE 0.002f

/** The open rims of a model that run along a rim of another shell. Both arrays are nullptr for a model with none. */
typedef struct R_Lips {
    bool *rim;        /* for each index of the model, whether the edge from it to the next corner of its face is a rim */
    float (*push)[3]; /* for each vertex, the way from a rim corner to the edge of its lip */
} R_Lips;

/**
 * Finds the open rims of a model that run along a rim of another shell.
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

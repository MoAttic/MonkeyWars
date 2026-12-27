/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_COMPOSITE_H
#define R_COMPOSITE_H

#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The staged form of a frame whose world is drawn at a size of its own: the world passes, one composite pass that lays
 * the world picture over the target, then the HUD and menu passes. A composite starts zeroed. */
typedef struct R_Composite {
    R_CommandList list;
    size_t world_count; /* the passes of list before the composite pass */
    unsigned char *in_world;
    size_t capacity;
} R_Composite;

/* Stages source, whose passes are laid out for a width by height target. A mesh pass that is neither ui nor overlay is
 * world, and so is a ui pass drawn under a later world pass. A pass with no mesh stays with the world and, when it clears
 * depth, clears it for the UI passes too. The staged passes borrow the arrays of source. fxaa smooths
 * the edges of the world picture on the way over. Returns MOTECH_OK,
 * MOTECH_ERR_NOT_FOUND for a frame with no world, MOTECH_ERR_NOMEM, or MOTECH_ERR_CONTRACT for a refused pass. */
int R_CompositeStage(R_Composite *composite, const R_CommandList *source, uint32_t width, uint32_t height, bool fxaa);
/* Releases the arrays and leaves the composite zeroed. */
void R_CompositeFree(R_Composite *composite);

#ifdef __cplusplus
}
#endif

#endif

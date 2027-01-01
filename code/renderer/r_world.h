/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The static level on MoTech World (motech/world.h). The level walk adds every still prop once, builds the world
 * when the last one is there and then draws it in any number of views. The vertices go to the GPU once. A view costs
 * no vertex upload, and a changed light of a prop sends the colours of that prop alone.
 *
 * Order: R_WorldAdd for each prop, R_WorldBuild once, then R_WorldShade and R_WorldDraw, then R_WorldForget. All calls
 * belong to the thread that builds the frames.
 */
#ifndef R_WORLD_H
#define R_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/world.h"
#include "renderer/r_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The GPU side of the static mesh, which the renderer plugin gives. The callbacks are those of MoTechWorldDevice. A draw
 * of the mesh travels in the passes of the frame, so the device needs no draw callback.
 */
typedef struct R_WorldGpu {
    void *self;
    int (*create_mesh)(void *self, const MoTechWorldMesh *mesh, uint32_t *out);
    int (*recolor)(void *self, uint32_t mesh, uint32_t first_vertex, const float *rgba, uint32_t count);
    void (*destroy_mesh)(void *self, uint32_t mesh);
} R_WorldGpu;

/**
 * Binds the GPU side. R_WorldBuild refuses to run without it.
 * @param gpu Device to bind, which is copied, or nullptr to unbind. Binding another device forgets the world.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a device that misses a callback.
 */
int R_WorldDeviceBind(const R_WorldGpu *gpu);

/**
 * Adds one still prop of the level, welded to the level lattice (r_weld.h). Every part of the model is a piece of its
 * material in the group.
 * @param model Registered model, which must stay registered until R_WorldForget.
 * @param world Column major matrix that places it.
 * @param group Sector or room that a view shows or hides, counted from 0.
 * @param look State the prop is drawn with: its mix, fill, colours, blend, depth, variation, bake, caster and its light
 * now (lights or vertex_light). The view, scissor, fog, clock and step of it are not read.
 * @param prop Receives the number of the prop, counted from 0, which R_WorldShade names.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND for an unknown model, MOTECH_ERR_READONLY once the world
 * is built, or MOTECH_ERR_NOMEM.
 */
int R_WorldAdd(R_ModelHandle model, const float world[16], uint32_t group, const R_ModelState *look, uint32_t *prop);

/**
 * Builds the world of the added props and uploads its mesh, once for the life of the level.
 * @return MOTECH_OK, MOTECH_ERR_INVALID with no prop, MOTECH_ERR_CONTRACT without a bound device, MOTECH_ERR_READONLY
 * once built, MOTECH_ERR_NOMEM or the failure of the device.
 */
int R_WorldBuild(void);

/**
 * Tells whether R_WorldBuild succeeded since the last R_WorldForget.
 * @return True for a built world.
 */
bool R_WorldBuilt(void);

/**
 * Gives a prop the light it has now. Its colours are sent again only when they change, so a caller may call this for
 * every prop it sees in every frame.
 * @param prop Number R_WorldAdd gave.
 * @param light State whose lights or vertex_light are the light of the prop.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND for an unknown prop or before the build, MOTECH_ERR_NOMEM
 * or the failure of the device.
 */
int R_WorldShade(uint32_t prop, const R_ModelState *light);

/**
 * Draws the built world in the active view (R_ViewSet): each chunk of a shown group that the view sees. A frame that
 * R_ModelFrameUnseen marked records nothing.
 * @param groups Null to show every group, else one bit for each: bit g of word g / 32 shows group g. The words cover the
 * highest group that was added.
 * @param frame State whose view, scissor, fog, clock, slides and step are those of this view. The rest is not read.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND without a world or a view, MOTECH_ERR_NOMEM or the
 * failure of a pass.
 */
int R_WorldDraw(const uint32_t *groups, const R_ModelState *frame);

/** Frees the world, its mesh and the added props, as at the end of a level. Safe with nothing to free. */
void R_WorldForget(void);

#ifdef __cplusplus
}
#endif

#endif

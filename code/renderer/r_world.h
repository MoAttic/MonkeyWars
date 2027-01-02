/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The static level on MoTech World (motech/world.h). The level walk adds every still prop part, builds the world
 * and then draws it in any number of views. The vertices go to the GPU once. A view costs no vertex upload, and a changed
 * light of a prop sends the colours of that prop alone.
 *
 * Order: R_WorldAdd for each prop part, R_WorldBuild, then in each view R_WorldShade and R_WorldShow as needed and
 * R_WorldDraw, and R_WorldForget at the end of the level. A part added after the build, as a streamed sector brings it,
 * builds the world anew at the next draw, which uploads the mesh again. All calls belong to the thread that builds the
 * frames.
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
 * Binds the GPU side. R_WorldBuild refuses to run without it. Binding forgets the world and its props.
 * @param gpu Device to bind, which is copied, or nullptr to unbind.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a device that misses a callback.
 */
int R_WorldDeviceBind(const R_WorldGpu *gpu);

/**
 * Adds one part of a still prop of the level, welded to the level lattice (r_weld.h). It starts shown.
 * @param model Registered model, which must stay registered until R_WorldForget.
 * @param part Part of the model.
 * @param world Column major matrix that places it.
 * @param look State the part is drawn with: its mix, fill, colours, blend, depth, variation, bake, caster and its light
 * now (lights or vertex_light). The view, scissor, fog, clock, slides and step of it are not read.
 * @param prop Receives the number of the prop part, counted from 0, which R_WorldShade and R_WorldShow name.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND for an unknown model, or MOTECH_ERR_NOMEM.
 */
int R_WorldAdd(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look, uint32_t *prop);

/**
 * Builds the world of the added parts and uploads its mesh.
 * @return MOTECH_OK, MOTECH_ERR_INVALID with no part, MOTECH_ERR_CONTRACT without a bound device, MOTECH_ERR_NOMEM or
 * the failure of the device.
 */
int R_WorldBuild(void);

/**
 * Tells whether the world stands with every added part.
 * @return True for a built world.
 */
bool R_WorldBuilt(void);

/**
 * Gives a prop part the light it has now. Its colours are sent again only when they change, so a caller may call this for
 * every prop it sees in every frame.
 * @param prop Number R_WorldAdd gave.
 * @param light State whose lights or vertex_light are the light of the part.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND for an unknown prop, or MOTECH_ERR_NOMEM.
 */
int R_WorldShade(uint32_t prop, const R_ModelState *light);

/**
 * Says whether and how a prop part shows in the draws that follow, as a view hides it, fades it or swaps it for a far
 * model. It stays until the next call for the part.
 * @param prop Number R_WorldAdd gave.
 * @param look Null to hide the part. Else the state it is drawn with, whose mix, fill, colours, blend, soft, depth,
 * solid, variation and play replace those of R_WorldAdd.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for an unknown prop.
 */
int R_WorldShow(uint32_t prop, const R_ModelState *look);

/**
 * Shows a prop part that R_WorldShow hid as it was drawn before.
 * @param prop Number R_WorldAdd gave.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an unknown prop or the failure of a build.
 */
int R_WorldReveal(uint32_t prop);

/**
 * Draws the shown parts that the active view (R_ViewSet) sees. A frame that R_ModelFrameUnseen marked records nothing.
 * @param frame State whose view, scissor, fog, clock, slides and step are those of this view. The rest is not read.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND with no part or no view, MOTECH_ERR_NOMEM or the failure
 * of a build or a pass.
 */
int R_WorldDraw(const R_ModelState *frame);

/** Frees the world, its mesh and the added parts, as at the end of a level. Safe with nothing to free. */
void R_WorldForget(void);

#ifdef __cplusplus
}
#endif

#endif

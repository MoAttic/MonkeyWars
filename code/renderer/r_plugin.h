/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Renderer plugin contract bridging MoTechRendererApi and R_Pass frame packets.
 */
#ifndef R_PLUGIN_H
#define R_PLUGIN_H

#include <stdint.h>

#include "motech/plugin.h"
#include "motech/render.h"
#include "renderer/r_framequeue.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the MoTech Renderer plugin descriptor for the native GPU renderer.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo R_Plugin(void);

/**
 * Returns the MoTech 2D and frame renderer API table.
 * @return Pointer to the static MoTechRendererApi table.
 */
const MoTechRendererApi *R_RendererApi(void);

/**
 * Begins recording native passes for a frame of the given target dimensions.
 * @param width Target render surface width in pixels.
 * @param height Target render surface height in pixels.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int R_FrameBegin(uint32_t width, uint32_t height);

/**
 * Appends one render pass to the active frame recording.
 * @param pass Pass description and draw batches to submit.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int R_FramePass(const R_Pass *pass);

/**
 * Finalizes the active frame into an immutable frame packet for presentation.
 * @param packet Destination packet receiving the captured frame command list.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int R_FrameEnd(R_FramePacket *packet);

#ifdef __cplusplus
}
#endif

#endif

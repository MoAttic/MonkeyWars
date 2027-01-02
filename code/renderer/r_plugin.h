/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Renderer plugin contract bridging MoTechRendererApi and R_Pass frame packets.
 */
#ifndef R_PLUGIN_H
#define R_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

#include "motech/plugin.h"
#include "motech/render.h"
#include "renderer/r_framequeue.h"
#include "renderer/r_host.h"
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
 * Begins a frame that carries the native passes of the last frame finished through the renderer table's end_frame. The
 * 2D draws of that frame are gone and the caller records new ones, so a menu overlay draws again at any present rate
 * while the 3D and HUD passes stay as the game recorded them. Ending the frame keeps the passes for the next replay.
 * @param width Target width in pixels, the width of the frame the passes came from.
 * @param height Target height in pixels, the height of the frame the passes came from.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID inside a frame, with no passes kept or when the target size changed.
 */
int R_FrameReplay(uint32_t width, uint32_t height);

/**
 * Sets where the picture of the open frame stands between the last two ticks. The model draws with an owner are placed
 * there when the frame is finished (R_ModelsPose), and so is the eye of every pass that has a step or a turn (R_Pass step and
 * turn), so the same passes show them on the way in every replay. A frame begun or replayed starts at 1, the newest tick.
 * @param phase 0 for the tick before to 1 for the newest tick.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame or for a phase outside 0 to 1.
 */
int R_FramePhaseSet(double phase);

/**
 * Sets how far the draws that stand in a menu door (R_ModelState slides) are moved across in the picture of the open frame. The
 * game builds them where the door rests, and the menu knows where the door stands in each picture, so both move as one in the
 * first picture and in every replay. A draw whose scissor leaves the target is left out. A frame begun or replayed starts at 0.
 * @param pixels Target pixels to the right, below 0 to the left.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame or for a distance that is not finite.
 */
int R_FrameSlideSet(float pixels);

/**
 * Sets how many game frames passed from the clock the open frame was built with (R_ModelState clock) to its picture. Materials
 * that fade one image into the next move by it, in the first picture and in every replay. A frame begun or replayed starts
 * at 0, the clock itself.
 * @param passed Game frames, 0 to 2.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame or for a time outside 0 to 2.
 */
int R_FrameClockSet(double passed);

/**
 * Sets the late latch camera offset of one player view of the open frame: the turn of that view since the world of the frame
 * was built. The offset is applied when the frame is finished, to a copy of every perspective pass of that view (R_Pass view)
 * that is not held to the camera (R_Pass held), and never to the view of another player of a split screen. It is a turn of its camera in place: yaw about the up axis of the world and pitch about the level axis across
 * the view, as the game turns a view. So the picture is the one a frame built at that turn shows, at its edges and for a view
 * that looks up or down too. The recorded world and the passes a replay keeps stay as they were built and nothing is rebuilt.
 * Orthographic passes, the HUD and the 2D draws do not move. Each frame holds its own offsets: a frame begun or replayed
 * starts with none, and the offsets are spent when the frame ends.
 * @param player Zero-based player viewport index, the one R_ViewSet was given. There is no limit to their number.
 * @param yaw Turn to the right in radians. The world moves left on screen.
 * @param pitch Turn up in radians. The world moves down on screen.
 * @return MOTECH_OK, MOTECH_ERR_INVALID outside a frame, for no player view or for a value that is not finite, or MOTECH_ERR_UNSUPPORTED for a
 * turn of 1.5 radians or more, which a fast flick reaches and which looks where the built frame drew nothing. A refused turn leaves the view with no
 * offset, so it shows as built, and MOTECH_ERR_NOMEM without memory for a new view.
 */
int R_FrameLatch(int player, double yaw, double pitch);

/**
 * Tells whether R_FrameReplay can begin a frame: a frame finished through end_frame, with or without native passes, and
 * no frame is open.
 * @return True when a replay can begin.
 */
bool R_FrameReplayable(void);

/**
 * Hands out the texture table of the active frame, brought up to the registry, for building a native pass.
 * @param table Receives the table, indexed by texture handle. The frame re-points every native pass at the final table.
 * @param count Receives the number of textures in the table.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame, or MOTECH_ERR_NOMEM.
 */
int R_FrameTextures(const R_Texture **table, size_t *count);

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

/**
 * Marks the active frame as one that no picture shows. Its models, ribbons, skies and passes are checked and not recorded, and
 * R_FrameDrop alone closes it.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame.
 */
int R_FrameUnseen(void);

/**
 * Closes the active frame without building it: no light, shadow or pass of it is worked out. The next frame follows the last one
 * that was built, so a light that moves over some frames goes on from there.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID outside a frame.
 */
int R_FrameDrop(void);

/**
 * Binds an explicit platform table instead of the real one, for the composition root and for tests with a fake platform.
 * Without a bind, the first R_FrameBegin binds the real platform and reads cvar r_smp from the host.
 * @param sys Platform table with render, present, resources, capture and render size calls.
 * @param smp True to draw on the render thread of r_smp.c, false to draw inline on the calling thread.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS when a platform is bound or MOTECH_ERR_CONTRACT for an incomplete table.
 */
int R_PluginBind(const R_HostSys *sys, bool smp);

/**
 * Drains the render thread and switches between inline drawing and drawing on the render thread, live. A render thread
 * that does not start is refused and the plugin keeps drawing inline. Before the first frame it does nothing, since the
 * first frame reads r_smp itself.
 * @param smp True for the render thread of r_smp.c, false for inline drawing.
 * @param error Receives the refusal.
 * @param capacity Size of the error buffer.
 * @return MOTECH_OK, MOTECH_ERR_INVALID inside a frame, or MOTECH_ERR_IO when the render thread did not start.
 */
int R_PluginSetSmp(bool smp, char *error, size_t capacity);

/**
 * Tells whether a platform is bound and it draws on the render thread.
 * @return True when r_smp is in force.
 */
bool R_PluginSmp(void);

/**
 * Marks the texture table dirty so every active texture uploads again from the first on the next frame. A new GPU device
 * and a remount of the packs both call it.
 */
void R_PluginTexturesDirty(void);

/**
 * Sets what says how many bytes of images no frame draws the plugin may keep registered. It is asked at most once a second.
 * @param source The budget in texel bytes, or nullptr for the plugin's own, a share of the memory of the system.
 */
void R_PluginImageBudgetSource(size_t (*source)(void));

/**
 * Stops the render thread and frees everything the plugin holds.
 */
void R_PluginShutdown(void);

#ifdef __cplusplus
}
#endif

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game module of Turok: Rage Wars, which MonkeyWars loads as its MoTechGameModApi plugin. The engine and the port
 * reach the game through this header.
 */
#ifndef G_PUBLIC_H
#define G_PUBLIC_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/engine.h"
#include "motech/input.h"
#include "motech/plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the MoTech GameMod plugin descriptor of Turok: Rage Wars, named COM_GAME_RAGEWARS.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo G_Plugin(void);

/**
 * Initializes the Turok: Rage Wars game module with engine host services.
 * @param self Opaque GameMod instance pointer.
 * @param host Engine host service table.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int G_Init(void *self, const MoTechHost *host);

/**
 * Advances the simulation state of Turok: Rage Wars by one fixed simulation step.
 * @param self Opaque GameMod instance pointer.
 * @param fixed_dt Fixed simulation step duration in seconds.
 */
void G_Tick(void *self, double fixed_dt);

/**
 * Tells the game whether a picture shows the frame of the next G_Tick. A frame that none shows costs its game step and no 3D.
 * @param unseen True when another tick follows before the next picture.
 */
void G_TickUnseen(bool unseen);

/**
 * Tells whether the last G_Tick built a game frame.
 * @return True when the last tick built a game frame.
 */
bool G_TickBuiltFrame(void);

/**
 * Tells whether the last G_Tick built a frame that is also an authored frame. The cartridge steps its frontend, menu
 * panel curves included, once an authored frame, so the menus step on the ticks this answers true.
 * @return True when the last tick built an authored frame.
 */
bool G_TickAuthoredFrame(void);

/**
 * Gives how far through the built frame up now a render stands, 0 on the build to 1 when the next is due.
 * @param alpha Interpolation fraction of the render between two ticks.
 * @return The fraction, 0 to 1.
 */
double G_FramePhase(double alpha);

/**
 * Gives the game frames from the texture clock the built frame up now was drawn with to a render (R_FrameClockSet).
 * @param alpha Interpolation fraction of the render between two ticks.
 * @return Game frames, 0 to 2.
 */
double G_FrameClockPassed(double alpha);

/**
 * Submits interpolated 3D scene, HUD, and declarative UI passes for one frame.
 * @param self Opaque GameMod instance pointer.
 * @param alpha Interpolation factor in [0, 1) between simulation ticks.
 */
void G_Render(void *self, double alpha);

/**
 * Takes one engine input event at the top of a tick. The Input plugin has already applied it to its map.
 * @param self Opaque GameMod instance pointer.
 * @param event Normalized MoTech input event.
 */
void G_OnInput(void *self, const MoTechInputEvent *event);

/**
 * Restarts every random sequence of the game. The engine calls it at boot, on a change of g_rngSeed and on rng_reset.
 * @param self Opaque GameMod instance pointer.
 * @param seed Seed of the run.
 */
void G_Reseed(void *self, uint64_t seed);

/**
 * Names the tick state the engine saves, restores and hashes for the game: the Shared random numbers, as one part.
 * @param self Opaque GameMod instance pointer.
 * @param out Receives the set, which lives as long as the program.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID without out.
 */
int G_State(void *self, MoTechStateSet *out);

/**
 * Receives a tick event. The game emits none, so one that arrives stops the process.
 * @param self Opaque GameMod instance pointer.
 * @param event The event.
 */
void G_OnEvent(void *self, const MoTechTickEvent *event);

/**
 * Gives the presses of a tick to the sequence on screen. Any key or button ends the port notice of the boot and the idle
 * demo, and a click or a confirm ends the camera that opens a match. With none of them on screen it does nothing.
 * @param any A key or button of any kind went down.
 * @param confirm The primary mouse button or a confirm of any seat went down, and no menu took it.
 */
void G_SequencePress(bool any, bool confirm);

/**
 * Releases all resources held by the Turok: Rage Wars game module.
 * @param self Opaque GameMod instance pointer.
 */
void G_Shutdown(void *self);

#ifdef __cplusplus
}
#endif

#endif

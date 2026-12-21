#ifndef PORT_GAME_LOOP_H
#define PORT_GAME_LOOP_H
/**
 * @module Cartridge frame loop of the game module and the renderer seams it needs.
 *
 * G_Tick runs one cartridge frame on the simulation thread: the mode update, the frame timing and the frame build. The
 * build captures its draws into the renderer queue. G_Render takes that capture and submits it through R_FrameBegin,
 * R_FramePass and R_FrameEnd.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/DISPLAY.H"
#include "COMMON/GAME_SESSION.H"
#include "renderer/r_framequeue.h"
#include "renderer/r_queue.h"
#include "TYPES.H"

/**
 * Writes the build version text shown on the debug overlay.
 */
extern void Game_FormatVersion(void);

/**
 * Brings up the session once: frame ring, buffers, menu and player state. Runs from G_Init.
 * @param session The game session record.
 */
extern void Game_Boot(GameSession *session);

/**
 * Runs one cartridge frame: the mode update, then the frame timing and the frame build. Runs from G_Tick.
 * @param session The game session record.
 * @param retraces Video retraces the frame lasts, at least 1.
 */
extern void Game_Tick(GameSession *session, uint32_t retraces);

/**
 * Called by the frame build when the frame is captured and ready to draw.
 * @param display Frame ring of the session.
 * @param frame The frame that was built.
 */
extern void Game_FrameBuilt(Display *display, Frame *frame);

/**
 * Called by the frame build when the frame has nothing to draw, such as while a level loads.
 */
extern void Game_FrameSkipped(void);

/**
 * Takes the frame built by the last Game_Tick, if any.
 * @param scene Receives the captured scene of the frame.
 * @return True when a frame was built since the last call.
 */
extern bool Game_TakeBuiltScene(R_Scene *scene);

/**
 * Binds the clock the frame timing reads. Called once from G_Init.
 * @param clock Seconds from a monotonic clock.
 * @param user Argument passed to the clock.
 */
extern void Game_ClockBind(double (*clock)(void *user), void *user);

/**
 * Reads the frame timing clock in the unit the original counter used, 46.875 million ticks a second.
 * @return Ticks since the clock was bound.
 */
extern uint64_t Game_ClockTicks(void);

/**
 * Walks the passes of a captured scene at an interpolation factor and hands each to emit. Defined by the renderer.
 * @param scene Captured scene of one built frame.
 * @param alpha Interpolation factor in [0, 1) between simulation ticks.
 * @param emit Called once per pass in draw order, stops at the first nonzero result.
 * @param user Argument passed to emit.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
extern int R_SceneEachPass(const R_Scene *scene, double alpha, int (*emit)(const R_Pass *pass, void *user), void *user);

/**
 * Returns the frame queue the present path reads. Defined by the renderer.
 * @return The live frame queue, never null once the renderer plugin booted.
 */
extern R_FrameQueue *R_LiveFrameQueue(void);

#endif

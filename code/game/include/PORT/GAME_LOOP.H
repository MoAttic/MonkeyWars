#ifndef PORT_GAME_LOOP_H
#define PORT_GAME_LOOP_H
/**
 * @module Cartridge frame loop of the game module and the renderer seams it needs.
 *
 * G_Tick runs one fixed simulation step on the simulation thread: the mode update every step, and the frame timing and
 * the frame build every GAME_TICKS_PER_FRAME steps.
 * The build records its draws through the R_Model and R_Hud calls into the live frame queue.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/DISPLAY.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "renderer/r_framequeue.h"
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
 * Runs one simulation step: the per step updates and the mode update, then the frame timing and the frame build when
 * the step is due one (Game_StepFrame). Runs from G_Tick.
 * @param session The game session record.
 * @param fixed_dt Length of the step in seconds, added to the authored time.
 * @return True when the step built a game frame, false while the frame up now still holds.
 */
extern bool Game_Tick(GameSession *session, double fixed_dt);

/**
 * Gives the steps run since the frame up now was built.
 * @return The steps, 0 right after a build.
 */
extern uint32_t Game_TicksSinceFrame(void);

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
 * Binds the clock the frame timing reads. Called once from G_Init.
 * @param clock Seconds from a monotonic clock.
 * @param user Argument passed to the clock.
 */
extern void Game_ClockBind(double (*clock)(void *user), void *user);

/**
 * Reads the frame timing clock.
 * @return Nanoseconds since the clock was bound.
 */
extern uint64_t Game_ClockTicks(void);

#endif

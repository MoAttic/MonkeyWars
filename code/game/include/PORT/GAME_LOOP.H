#ifndef PORT_GAME_LOOP_H
#define PORT_GAME_LOOP_H
/**
 * @module Cartridge frame loop of the game module and the renderer seams it needs.
 *
 * G_Tick runs one retrace of the cartridge on the simulation thread: the mode update every retrace, and the frame timing
 * and the frame build once the frame up now has stayed for its ticks, at most thirty frames a second as on the cartridge.
 * The build records its draws through the R_Model and R_Hud calls into the live frame queue.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/DISPLAY.H"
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
 * Runs the retraces of one engine tick: the per retrace updates and the mode update, then the frame timing and the frame
 * build when the next cartridge frame is due (Game_FrameDue). Runs from G_Tick.
 * @param session The game session record.
 * @param retraces Whole retraces the tick runs, 0 on a tick that does not reach the next retrace (Game_TickRetraces).
 * @return True when the tick built a cartridge frame, false while the frame up now still holds.
 */
extern bool Game_Tick(GameSession *session, uint32_t retraces);

/**
 * Gives the retraces the ticks added since the frame up now was built.
 * @return The retraces, 0 right after a build.
 */
extern uint32_t Game_RetracesSinceFrame(void);

/**
 * Gives the ticks the frame up now stays for, 0 before the first frame.
 * @return The ticks.
 */
extern uint32_t Game_FrameHoldTicks(void);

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
 * Reads the frame timing clock in the unit the original counter used, 46.875 million ticks a second.
 * @return Ticks since the clock was bound.
 */
extern uint64_t Game_ClockTicks(void);

#endif

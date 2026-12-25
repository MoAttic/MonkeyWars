/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pipeline under test: a MoTech engine with the real Input plugin and a GameMod whose
 * input callback is the game's own G_OnInput. The tick is the test's, so it runs at any rate and
 * needs no game data.
 */
#ifndef INPUT_TICK_PIPELINE_H
#define INPUT_TICK_PIPELINE_H

#include <stdbool.h>
#include <stdint.h>

#include "in_pad.h"
#include "in_test_support.h"

/** Runs on every fixed tick of the engine. */
typedef void (*Pipe_TickFn)(void *user);

/**
 * Builds the engine, registers both plugins and boots at a tick rate. Every failure ends the test.
 * @param hz Ticks each second.
 * @param tick Runs on every tick, or nullptr.
 * @param user Passed to tick.
 */
void Pipe_Start(uint64_t hz, Pipe_TickFn tick, void *user);

/** Shuts the Input plugin and the engine down. */
void Pipe_Stop(void);

/**
 * Drains the SDL queue into the plugin when SDL runs, then routes one input frame as the engine
 * loop does.
 * @return The number of events the engine drained.
 */
int Pipe_Poll(void);

/**
 * Runs one picture: an input frame, then the ticks that are due.
 * @param seconds Time the picture lasted.
 * @return The number of ticks run.
 */
int Pipe_Frame(double seconds);

/** @return The number of events the engine passed on to G_OnInput since Pipe_Start. */
int Pipe_Forwarded(void);

/** Reads one player for one tick and ends the test on a refusal. */
IN_PadFrame Pipe_Read(int player);

/** Sends a key through the SDL event path. */
void Pipe_Key(int scancode, bool down);

/** Sends a mouse button through the SDL event path. */
void Pipe_Button(int button, bool down);

/** Sends relative mouse motion through the SDL event path. */
void Pipe_Motion(float x, float y);

/** Sends a focus loss of the window. */
void Pipe_FocusLost(void);

/** Queues one gamepad event, as the plugin's own translation would. */
void Pipe_Pad(uint32_t type, int owner, int code, float value);

#endif

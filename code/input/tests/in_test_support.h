/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test support for the Input plugin: a MoTech engine over an in memory file system, and the two Sys_Main
 * accessors the plugin reads.
 */
#ifndef IN_TEST_SUPPORT_H
#define IN_TEST_SUPPORT_H

#include <stddef.h>
#include <stdint.h>

#include "motech/engine.h"

#define TEST_CHECK(condition) \
    do { \
        if (!(condition)) { \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #condition); \
            exit(EXIT_FAILURE); \
        } \
    } while (0)

/**
 * Creates the engine of the test on first use, with the factory binds, as the program does before config.cfg.
 * @return The engine, which owns an empty in memory file system, or nullptr when it or its binds are refused.
 */
MoTechEngine *InTest_Engine(void);

/**
 * Destroys the engine of the test.
 */
void InTest_Destroy(void);

/**
 * Gives a file of the in memory file system.
 * @param path Path as the plugin wrote it.
 * @param size Receives the size in bytes.
 * @return The bytes, or nullptr when no such file exists.
 */
const uint8_t *InTest_File(const char *path, size_t *size);

/**
 * Presses or releases a keyboard key through the SDL event path of the plugin.
 * @param scancode An SDL_Scancode value.
 * @param down True for a press.
 */
void InTest_Key(int scancode, bool down);

/**
 * Drains one polled frame of the Input plugin, as the engine loop does.
 * @return The number of events the plugin handed out.
 */
int InTest_Frame(void);

#endif

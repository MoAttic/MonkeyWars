/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file engine_seam.c
 * @brief The engine the option reads go through: no engine runs and every option the character page reads is off.
 */
#include "motech/status.h"

void *Sys_Engine(void);
void *motech_engine_cvars(void *engine);
int Sys_CvarInt(const void *registry, const char *name, int *value);

/**
 * Answers the running engine.
 * @return Always null.
 */
void *Sys_Engine(void) {
    return nullptr;
}

/**
 * Answers the option registry of an engine.
 * @param engine Ignored.
 * @return Always null.
 */
void *motech_engine_cvars(void *engine) {
    (void)engine;
    return nullptr;
}

/**
 * Reads an option.
 * @param registry Ignored.
 * @param name Ignored.
 * @param value Receives 0.
 * @return MOTECH_OK.
 */
int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
    return MOTECH_OK;
}

int motech_engine_reset_rng(void *engine);

/**
 * Restarts the random layers of an engine.
 * @param engine Ignored.
 * @return MOTECH_OK.
 */
int motech_engine_reset_rng(void *engine) {
    (void)engine;
    return MOTECH_OK;
}

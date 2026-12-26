/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file engine_seam.c
 * @brief The engine the option reads go through: no engine runs and every option the character page reads is off. No pack
 * brings an arena.
 */
#include "assets/pack_additive.h"
#include "motech/status.h"

size_t Pack_AdditiveCount(void) {
    return 0;
}

const Pack_Additive *Pack_AdditiveAt(size_t index) {
    (void)index;
    return nullptr;
}

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    (void)pack;
    (void)list;
    (void)id;
    (void)why;
}

const Pack_Arena *Pack_ArenaByLevel(uint32_t level) {
    (void)level;
    return nullptr;
}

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

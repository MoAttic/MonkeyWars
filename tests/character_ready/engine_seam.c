/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file engine_seam.c
 * @brief The engine the option reads go through: no engine runs and every option the character page reads is off. One pack
 * brings an arena while a test asks for it.
 */
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_pk3.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "ui/screens/headcount.h"

extern bool g_seam_pack;
bool g_seam_pack; /* true while the pack is there */

size_t Pack_AdditiveCount(void) {
    return g_seam_pack ? 1 : 0;
}

const Pack_Additive *Pack_AdditiveAt(size_t index) {
    static const Pack_Arena yard = {.level = PACK_LEVEL_FIRST, .title = "Yard",
                                    .modes = 1u << PACK_MODE_FRAG | 1u << PACK_MODE_TEAM | 1u << PACK_MODE_TAG};
    static const Pack_Additive pack = {.id = "fixture", .arenas = &yard, .arena_count = 1};
    return index < Pack_AdditiveCount() ? &pack : nullptr;
}

Pack_Pk3 *Pack_AdditiveArchive(size_t index) {
    (void)index;
    return nullptr;
}

int Pack_Pk3ListDir(const Pack_Pk3 *pk3, const char *rel_dir, MoTechFsNameFn fn, void *user) {
    (void)pk3;
    (void)rel_dir;
    (void)fn;
    (void)user;
    return MOTECH_ERR_NOT_FOUND;
}

int Pack_Pk3Read(const Pack_Pk3 *pk3, const char *rel_path, size_t max_bytes, void **data, size_t *size) {
    (void)pk3;
    (void)rel_path;
    (void)max_bytes;
    (void)data;
    (void)size;
    return MOTECH_ERR_NOT_FOUND;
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
 * @param name The option.
 * @param value Receives a warrior for every seat for the most warriors, and 0 for any other option.
 * @return MOTECH_OK.
 */
int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    *value = strcmp(name, HEADCOUNT_MOST_CVAR) == 0 ? COM_SEAT_MAX : 0;
    return MOTECH_OK;
}

void UI_SceneCrackle(int layer);

/**
 * Starts the static of a page, which no menu draws here.
 * @param layer Ignored.
 */
void UI_SceneCrackle(int layer) {
    (void)layer;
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

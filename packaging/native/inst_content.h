/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What this game gives the content installer of MoTech (motech/installer.h): the editions of Rage Wars and the packs made from
 * other games, how a ROM is read, and their extraction. Every edition adds to one pack. Rage Wars is games/<game_id>/<edition>.pk3 and
 * each other game packs/<id>/<id>.rompack, as the start of the game makes them too.
 *
 * An extraction runs on a thread of its own and writes below the stage of MoTech alone, so a game that plays keeps its frames and a
 * cancel leaves the packs as they were. A ROM is only read.
 */
#ifndef INST_CONTENT_H
#define INST_CONTENT_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/installer.h"
#include "packaging/native/inst.h"

/** The folder of the user folder that holds the records and the stages of MoTech. */
#define INST_CONTENT_WORK "config/installs"

/** What the installer is opened with. Everything outlives the content. */
typedef struct {
    const InstGame *game;
    const char *user;
    const MoTechInstallerPlace *places; /**< The folders a player can look in. */
    size_t place_count;
    bool in_match; /**< The new packs are mounted only after a match. */
} InstContentSetup;

/** The config of an installer with what it points into. */
typedef struct InstContent InstContent;

/**
 * Makes the config.
 * @param setup What to open it with.
 * @return The content, or nullptr without memory. inst_content_close frees it.
 */
InstContent *inst_content_open(const InstContentSetup *setup);

/**
 * Gives the config for motech_installer_create.
 * @param content The content.
 * @return The config, which lives as long as the content.
 */
const MoTechInstallerConfig *inst_content_config(const InstContent *content);

/**
 * Starts to bake the light of the levels for the pack of Rage Wars that plays, after an install. Light that is right is kept. The step
 * and the end of the host of the config go on with it, as with an extraction.
 * @param content The content, which outlives the work.
 * @param work Receives the work.
 * @return MOTECH_OK or why it did not start, and then there is no work.
 */
[[nodiscard]] int inst_content_light(InstContent *content, void **work);

/**
 * Frees the content. Its installer and its work have ended.
 * @param content The content, or nullptr.
 */
void inst_content_close(InstContent *content);

/**
 * Finishes the installs that an earlier run left. Call it before the packs are looked at.
 * @param user The user folder.
 * @return MOTECH_OK, also while an install still waits for a file that is open, or the status of the disk.
 */
int inst_content_recover(const char *user);

/**
 * Records every installed pack that has no record yet, such as one from before the installer or one the start made. Without it the pack
 * would show as new. One of an older recipe is recorded as such, so that an install of its ROM updates it. Call it once the start has
 * made its packs.
 * @param game The game.
 * @param user The user folder.
 * @return How many packs were recorded.
 */
size_t inst_content_adopt(const InstGame *game, const char *user);

#endif

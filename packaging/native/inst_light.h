/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_H
#define INST_LIGHT_H
/**
 * @module Makes the pack ragewars-light from the tracked light files and the imported cartridge of the player. The files hold the light of
 * every texel without a loss (inst_light_tiles.h), and the walls come from the cartridge. The result is the image form that the game reads
 * (code/assets/pack_light.h), so a mod or an override of a level wins over it.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** The tracked files of one level: code/assets/light/NNNN.tiles, NNNN.air and NNNN.json, the light profile. */
typedef struct {
    const uint8_t *tiles, *air, *profile;
    size_t tiles_size, air_size, profile_size;
} InstLightFiles;

/** The files of each level from 0 on. The game links them, and any other program links none (cmake/install.cmake). */
extern const InstLightFiles inst_light_files[];
extern const size_t inst_light_file_count;
/** Names the files as a whole. A light pack that names others is made again. */
extern const char inst_light_files_digest[];

/** Receives the share of the work that is done, from 0 to 1, and what is done now. It is called on the thread that asked for the work. */
typedef void (*InstLightProgressFn)(float fraction, const char *stage, void *ctx);

/**
 * Writes the light of every level.
 * @param pack_path The imported pack of an edition.
 * @param edition Its name, such as us-rev1, which the light pack then holds.
 * @param out_path The pack to write.
 * @param progress Told after each level. nullptr for none.
 * @param progress_ctx Handed to progress.
 * @param err Receives the reason of a failure.
 * @param capacity Size of err.
 * @return 0, or -1. Nothing is left at out_path then.
 */
int inst_light_build(const char *pack_path, const char *edition, const char *out_path, InstLightProgressFn progress, void *progress_ctx,
                     char *err, size_t capacity);

/**
 * Tells whether a light pack was made of the files that this program holds, for an edition.
 * @param path The light pack.
 * @param edition The name of the edition.
 * @return False also when there is none.
 */
bool inst_light_current(const char *path, const char *edition);
#endif

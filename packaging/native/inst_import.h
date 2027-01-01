/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ROM importer: converts cartridge assets directly into an uncompressed STORE-mode .pk3 archive
 * using the clean MoTech internal layout:
 *   pack.json              pack identity, format version, dump SHA-256 (ZERO rom.z64!)
 *   fonts/                 menu, prompt and HUD font atlases, with data/ui_*_font*.bin metrics
 *   textures/ui/           menu skins, boot art, whoosh sweep, steel caps, and cartridge UI textures
 *   textures/world/        world textures by frame and palette key, with index.txt
 *   textures/sprites/NNNN/ the frames of each sprite bundle
 *   models/NNNN.glb        exported 3D models
 *   levels/NNNN/           level.json and native converted sections
 *   audio/sfx/XXXXXXXX.wav mono 16-bit WAV samples
 *   audio/music/KKKK.mid   standard MIDI songs
 *   data/                  cues.json, sound_bank.json, song metadata, font widths, steel atlas json, world root sections
 *   data/text/             the menu text and game messages of each language, and the HUD font's character table
 *   data/ui/pages/         the menu page layouts
 *   data/catalog.json      one row for each entry of each cartridge table (inst_catalog.h)
 */
#ifndef INST_IMPORT_H
#define INST_IMPORT_H

#include <stddef.h>

#include "packaging/native/inst.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Progress callback during ROM-to-.pk3 extraction: fraction in [0.0, 1.0] and the exact work of the moment in words, such as
 * the pack file being written. It is called for every file, thousands of times a second, so a receiver that draws must
 * choose its own pace.
 */
typedef void (*InstImportProgressFn)(float fraction, const char *stage, void *ctx);

/** What an import wrote. */
typedef struct {
    size_t sounds;       /**< WAV files below audio/sfx */
    size_t songs;        /**< MIDI files below audio/music, each with a JSON file below data/music */
    size_t images;       /**< PNG files below textures/ui */
    size_t world_images; /**< PNG files below textures/world */
    size_t sprites;      /**< PNG files below textures/sprites */
    size_t models;       /**< GLB files below models */
    size_t levels;       /**< folders below levels */
    size_t problems;     /**< files the validator refused, 0 after a successful import */
} InstImportCounts;

/** What pack.json says of a new pack, and the pack it stands beside. */
typedef struct {
    const char *text;        /**< pack.json, nullptr to leave it out */
    size_t size;             /**< its length */
    const char *beside_path; /**< an installed whole pack, nullptr for a new whole one */
    const atomic_int *cancel; /**< not 0 stops the import with ECANCELED at the next file, nullptr for never */
} InstImportManifest;

/**
 * Classifies a pack-relative path under the clean MoTech .pk3 layout.
 * Accepts pack.json, fonts/ PNGs, textures/ui/ and textures/world/ PNGs and index.txt,
 * models/ GLBs, levels/ data, audio/sfx/ WAVs, audio/music/ MIDIs, and data/ files.
 * @param path Pack-relative path.
 * @return Asset kind (MOTECH_ASSET_UNKNOWN if invalid or disallowed, e.g. rom.z64).
 */
int inst_import_classify_path(const char *path);

/**
 * Validates every entry of an uncompressed STORE-mode .pk3 archive:
 * ZIP structure, IEEE CRC-32 checksums, clean path rules, zero rom.z64, valid asset headers,
 * and native converted cartridge data (zero RNC streams left).
 * @param pk3_path Path to the .pk3 file.
 * @param progress Optional live progress callback, called for every entry with the fraction of the entries read.
 * @param progress_ctx Opaque callback context.
 * @param counts Optional counts receiving problems count.
 * @param err Optional error buffer.
 * @param err_cap Capacity of err.
 * @return 0 on full verification, -1 on failure (errno set).
 */
int inst_import_validate_pk3(const char *pk3_path, InstImportProgressFn progress, void *progress_ctx,
                             InstImportCounts *counts, char *err, size_t err_cap);

/**
 * Streams all converted cartridge assets plus pack.json directly into a new uncompressed STORE-mode .pk3 file,
 * without writing loose asset files to disk, and validates the completed archive.
 * An entry of a cartridge table that has no file in the pack fails the import (inst_catalog.h).
 * A pack that stands beside a whole one takes only its text, pictures and models, and of those only the files the other
 * pack lacks or holds with other bytes. The game reads its sounds, levels and catalog from the other pack.
 * @param rom Verified big-endian cartridge image (normalized if needed), whose dump names the cartridge.
 * @param cart The image as it was dumped, rom->size bytes, which holds the resident text tables.
 * @param slices Cartridge slice layout ("audio", "graphics", "world").
 * @param count Slice count.
 * @param manifest The pack.json and the pack to stand beside.
 * @param pk3_path Output .pk3 path (typically a temporary .pk3.tmp renamed atomically by caller).
 * @param progress Optional live progress callback.
 * @param progress_ctx Opaque callback context.
 * @param counts Optional output counts.
 * @param err Optional error buffer.
 * @param err_cap Capacity of err.
 * @return 0 on success, -1 on failure (partial pk3 removed, errno set).
 */
int inst_import_media_pk3(const InstRom *rom, const uint8_t *cart, const InstPackSlice *slices, size_t count,
                          const InstImportManifest *manifest, const char *pk3_path, InstImportProgressFn progress,
                          void *progress_ctx, InstImportCounts *counts, char *err, size_t err_cap);

/**
 * Imports only the cartridge's sounds and songs: audio/sfx, audio/music and data/music.
 */
int inst_import_audio(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts);

#ifdef __cplusplus
}
#endif

#endif

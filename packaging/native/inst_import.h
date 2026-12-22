/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ROM importer: the cartridge's audio and menu pictures as plain editable pack files.
 *
 * The importer writes the canonical MoTech pack layout below one directory:
 *   audio/sfx/XXXXXXXX.wav one mono 16 bit WAV for each ADPCM sample, named by its offset in the audio slice
 *   audio/music/KKKK.mid   one standard MIDI file for each song, named by the song's key in the sound bank
 *   data/music/KKKK.json   the header words of the song of the same key
 *   images/ui/NNNN.png     one PNG for each menu texture of the cartridge's graphics archive
 *   data/audio/cues.json   the cue table: every sound id of the sound bank mapped to the WAV of its sample and
 *                          every song key to its MIDI file, with the ids the game itself passes to its sound player
 *   images/world/          the world textures by frame and palette key, with index.txt
 *   models/NNNN.glb        the model of each object of the world's root group 0 that has one
 *   levels/NNNN/           level.json and one .bin for each of the 13 sections of a level
 *   data/world/            the 24 root groups of the world slice whole, one .bin each
 * and then validates the whole directory with motech_vfs_validate. A file that does not convert, a file the
 * validator refuses and an import that produced no file of a kind are errors. Nothing is skipped quietly.
 */
#ifndef INST_IMPORT_H
#define INST_IMPORT_H

#include <stddef.h>

#include "packaging/native/inst.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What an import wrote. */
typedef struct {
    size_t sounds;   /**< WAV files below audio/sfx */
    size_t songs;    /**< MIDI files below audio/music, each with a JSON file below data/music */
    size_t images;   /**< PNG files below images/ui */
    size_t world_images; /**< PNG files below images/world */
    size_t models;   /**< GLB files below models */
    size_t levels;   /**< folders below levels */
    size_t problems; /**< files motech_vfs_validate refused, 0 after a successful import */
} InstImportCounts;

/**
 * Imports the audio and graphics slices of a verified cartridge into a pack directory.
 * @param rom The verified big-endian cartridge image.
 * @param slices The slices of the cartridge's layout. Only the ones named "audio", "graphics" and "world" are read.
 * @param count How many slices.
 * @param dir An existing directory that holds no pack files yet. The pack files are written below it.
 * @param counts Receives what was written, may be nullptr.
 * @return 0 on success. -1 on failure with errno set: EINVAL for a bad argument or a layout without an audio or
 * graphics slice, EILSEQ for a sample, song or texture that does not convert, a sound bank that does not read or
 * names a sample or song with no file, or an import that wrote no file of a kind, EBADMSG when the validator refused a file, and the errno of a failed write.
 */
int inst_import_media(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts);

/**
 * Imports only the cartridge's sounds and songs: audio/sfx, audio/music and data/music.
 * @param rom The verified big-endian cartridge image.
 * @param slices The slices of the cartridge's layout. Only the one named "audio" is read.
 * @param count How many slices.
 * @param dir An existing directory that holds no pack files yet.
 * @param counts Receives what was written (sounds and songs), may be nullptr.
 * @return 0 on success, -1 with errno set as inst_import_media does. An import with no sound or no song is EILSEQ.
 */
int inst_import_audio(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts);

#ifdef __cplusplus
}
#endif

#endif

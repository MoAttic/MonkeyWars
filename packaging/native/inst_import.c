/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The ROM importer. It reads the payload tables of the cartridge's audio and graphics slices, converts each
 * payload with the WAV, MIDI and PNG writers of this module and stores the result through the MoTech file
 * seam, then asks the MoTech virtual file system to validate what it wrote.
 */
#include "packaging/native/inst_import.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_wav.h"

/**
 * Finds a slice by name.
 * @param slices The layout.
 * @param count Its length.
 * @param name The slice name.
 * @return The slice, nullptr when the layout has none of that name.
 */
static const InstPackSlice *find_slice(const InstPackSlice *slices, size_t count, const char *name)
{
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(slices[i].name, name)) return &slices[i];
    return nullptr;
}

/**
 * Stores one file below the pack directory and frees its buffer.
 * @param dir The pack directory.
 * @param rel The pack path of the file.
 * @param bytes The file, a malloc'd buffer that this call frees.
 * @param size Its length.
 * @return 0 on success, -1 with errno set from the status of the write.
 */
static int store(const char *dir, const char *rel, void *bytes, size_t size)
{
    const int status = motech_fs_write_file(motech_fs_posix(), dir, rel, bytes, size);
    free(bytes);
    if (status == MOTECH_OK) return 0;
    errno = status == MOTECH_ERR_NOMEM ? ENOMEM : EIO;
    return -1;
}

/**
 * Writes the WAV of every ADPCM sample of the audio slice and the MIDI and JSON of every song.
 * @param rom The cartridge.
 * @param slice The audio slice.
 * @param dir The pack directory.
 * @param counts Receives the sample and song counts.
 * @return 0 on success, -1 with errno set.
 */
static int import_audio(const InstRom *rom, const InstPackSlice *slice, const char *dir, InstImportCounts *counts)
{
    const uint8_t *src = rom->bytes + slice->offset;
    size_t count = 0;
    InstPayload *list = inst_payloads(slice, src, slice->size, &count);
    if (!list) {
        errno = EILSEQ;
        return -1;
    }
    int result = -1;
    for (size_t i = 0; i < count; ++i) {
        const InstPayload *payload = &list[i];
        char rel[64];
        if (!strcmp(payload->kind, "adpcm")) {
            int16_t book[INST_WAV_BOOK_HALVES];
            int np;
            uint8_t *wav = nullptr;
            size_t wav_size = 0;
            if (inst_payload_book(src, slice->size, payload, book, &np) ||
                inst_wav_write(src + payload->start, payload->size / INST_WAV_FRAME_BYTES, book, np, &wav, &wav_size)) {
                errno = EILSEQ;
                goto done;
            }
            snprintf(rel, sizeof rel, "audio/%04zu.wav", counts->sounds);
            if (store(dir, rel, wav, wav_size)) goto done;
            counts->sounds++;
        } else if (!strcmp(payload->kind, "sequence")) {
            const uint8_t *song = src + payload->start;
            uint8_t *mid = nullptr;
            char *json = nullptr;
            size_t mid_size = 0, json_size = 0;
            if (payload->size < INST_SONG_HEADER_BYTES ||
                inst_midi_write(song + INST_SONG_HEADER_BYTES, payload->size - INST_SONG_HEADER_BYTES, true, &mid,
                                &mid_size) ||
                inst_song_json_write(song, &json, &json_size)) {
                free(mid);
                errno = EILSEQ;
                goto done;
            }
            snprintf(rel, sizeof rel, "music/%04zu.mid", counts->songs);
            if (store(dir, rel, mid, mid_size)) {
                free(json);
                goto done;
            }
            snprintf(rel, sizeof rel, "data/music/%04zu.json", counts->songs);
            if (store(dir, rel, json, json_size)) goto done;
            counts->songs++;
        }
    }
    result = 0;
done:
    free(list);
    return result;
}

/**
 * Writes the PNG of every menu texture of the graphics slice.
 * @param rom The cartridge.
 * @param slice The graphics slice.
 * @param dir The pack directory.
 * @param counts Receives the image count.
 * @return 0 on success, -1 with errno set.
 */
static int import_images(const InstRom *rom, const InstPackSlice *slice, const char *dir, InstImportCounts *counts)
{
    const uint8_t *src = rom->bytes + slice->offset;
    size_t count = 0;
    InstPayload *list = inst_payloads(slice, src, slice->size, &count);
    if (!list) {
        errno = EILSEQ;
        return -1;
    }
    int result = -1;
    for (size_t i = 0; i < count; ++i) {
        const InstPayload *image = &list[i];
        if (strcmp(image->kind, "image")) continue;
        uint8_t *png = nullptr;
        size_t png_size = 0;
        const uint8_t *palette = image->colors ? src + list[image->partner].start : nullptr;
        if (inst_texture_encode(image->bits, image->width, image->height, image->colors, src + image->start, palette,
                                &png, &png_size)) {
            errno = EILSEQ;
            goto done;
        }
        char rel[64];
        snprintf(rel, sizeof rel, "images/ui/%04zu.png", counts->images);
        if (store(dir, rel, png, png_size)) goto done;
        counts->images++;
    }
    result = 0;
done:
    free(list);
    return result;
}

/**
 * Receives one refused file of the validation and prints it.
 * @param user The InstImportCounts.
 * @param path The refused pack path.
 * @param layer The layer that holds it.
 * @param status The MoTechStatus of the refusal.
 */
static void report(void *user, const char *path, size_t layer, int status)
{
    (void)layer;
    InstImportCounts *counts = user;
    counts->problems++;
    fprintf(stderr, "import: %s refused by the pack validator: %s\n", path, motech_status_name(status));
}

/**
 * Validates every file below the pack directory.
 * @param dir The pack directory.
 * @param counts Receives the problem count.
 * @return 0 when every file is valid, -1 with errno EBADMSG or the cause of a failed walk.
 */
static int validate(const char *dir, InstImportCounts *counts)
{
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs) {
        errno = ENOMEM;
        return -1;
    }
    size_t problems = 0;
    int status = motech_vfs_add_layer(vfs, "import", dir);
    if (status == MOTECH_OK) status = motech_vfs_validate(vfs, report, counts, &problems);
    motech_vfs_destroy(vfs);
    if (status != MOTECH_OK) {
        errno = EIO;
        return -1;
    }
    if (problems) {
        errno = EBADMSG;
        return -1;
    }
    return 0;
}

int inst_import_media(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts)
{
    InstImportCounts local = {0};
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    const InstPackSlice *audio = rom && slices && dir ? find_slice(slices, count, "audio") : nullptr;
    const InstPackSlice *graphics = audio ? find_slice(slices, count, "graphics") : nullptr;
    if (!graphics || !rom->bytes || audio->offset > rom->size || audio->size > rom->size - audio->offset ||
        graphics->offset > rom->size || graphics->size > rom->size - graphics->offset) {
        errno = EINVAL;
        return -1;
    }
    if (import_audio(rom, audio, dir, counts) || import_images(rom, graphics, dir, counts)) return -1;
    if (!counts->sounds || !counts->songs || !counts->images) {
        errno = EILSEQ;
        return -1;
    }
    return validate(dir, counts);
}

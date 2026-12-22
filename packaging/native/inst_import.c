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
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_export.h"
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
 * Writes one new file by its full path, the writer the world exports take.
 * @param path The file path, which must not exist.
 * @param bytes The content.
 * @param size Its length.
 * @return 0 on success, -1 with errno set.
 */
static int write_plain(const char *path, const uint8_t *bytes, size_t size)
{
    FILE *file = fopen(path, "wbx");
    if (!file) return -1;
    const int bad = (size && fwrite(bytes, 1, size, file) != size) || fflush(file);
    const int saved = errno;
    if (fclose(file) || bad) {
        if (bad) errno = saved;
        return -1;
    }
    return 0;
}

/**
 * Writes the WAV of every ADPCM sample of the audio slice and the MIDI and JSON of every song.
 * @param rom The cartridge.
 * @param slice The audio slice.
 * @param dir The pack directory.
 * @param counts Receives the sample and song counts.
 * @param cues Receives one row for each sound id of the cartridge's sound bank.
 * @param tracks Receives one row for each song key of the cartridge's sound bank.
 * @return 0 on success, -1 with errno set.
 */
static int import_audio(const InstRom *rom, const InstPackSlice *slice, const char *dir, InstImportCounts *counts,
                        InstCueList *cues, InstCueList *tracks)
{
    const uint8_t *src = rom->bytes + slice->offset;
    size_t count = 0;
    InstPayload *list = inst_payloads(slice, src, slice->size, &count);
    if (!list) {
        errno = EILSEQ;
        return -1;
    }
    int result = -1;
    /* the sound ids and song keys come from the cartridge's sound bank before any file is named */
    if (inst_cues_decode(slice, src, list, count, cues, tracks)) goto done;
    for (size_t i = 0; i < count; ++i) {
        const InstPayload *payload = &list[i];
        char rel[96];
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
            if (inst_cues_sample_path(rel, sizeof rel, payload->start)) {
                free(wav);
                goto done;
            }
            if (store(dir, rel, wav, wav_size)) goto done;
            counts->sounds++;
        } else if (!strcmp(payload->kind, "sequence")) {
            const uint8_t *song = src + payload->start;
            uint8_t *mid = nullptr;
            char *json = nullptr;
            size_t mid_size = 0, json_size = 0;
            const InstCue *track = nullptr;
            for (size_t t = 0; t < tracks->count && !track; ++t)
                if (tracks->rows[t].source == payload->start) track = &tracks->rows[t];
            if (!track) {
                errno = EILSEQ; /* a song the sound bank holds no key for */
                goto done;
            }
            if (payload->size < INST_SONG_HEADER_BYTES ||
                inst_midi_write(song + INST_SONG_HEADER_BYTES, payload->size - INST_SONG_HEADER_BYTES, true, &mid,
                                &mid_size) ||
                inst_song_json_write(song, &json, &json_size)) {
                free(mid);
                errno = EILSEQ;
                goto done;
            }
            if (store(dir, track->path, mid, mid_size)) {
                free(json);
                goto done;
            }
            if (inst_cues_track_meta_path(rel, sizeof rel, track->id)) {
                free(json);
                goto done;
            }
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

int inst_import_audio(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts)
{
    InstImportCounts local = {0};
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    const InstPackSlice *audio = rom && slices && dir ? find_slice(slices, count, "audio") : nullptr;
    if (!audio || !rom->bytes || audio->offset > rom->size || audio->size > rom->size - audio->offset) {
        errno = EINVAL;
        return -1;
    }
    InstCueList cues = {0}, tracks = {0};
    int result = import_audio(rom, audio, dir, counts, &cues, &tracks);
    if (!result && (!counts->sounds || !counts->songs)) {
        errno = EILSEQ;
        result = -1;
    }
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

int inst_import_media(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts)
{
    InstImportCounts local = {0};
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    const InstPackSlice *audio = rom && slices && dir ? find_slice(slices, count, "audio") : nullptr;
    const InstPackSlice *graphics = audio ? find_slice(slices, count, "graphics") : nullptr;
    const InstPackSlice *world = graphics ? find_slice(slices, count, "world") : nullptr;
    if (!world || !rom->bytes || audio->offset > rom->size || audio->size > rom->size - audio->offset ||
        graphics->offset > rom->size || graphics->size > rom->size - graphics->offset || world->offset > rom->size ||
        world->size > rom->size - world->offset) {
        errno = EINVAL;
        return -1;
    }
    InstCueList cues = {0}, tracks = {0};
    InstExportCounts exported = {0};
    int result = -1;
    if (import_audio(rom, audio, dir, counts, &cues, &tracks) || import_images(rom, graphics, dir, counts)) goto done;
    if (!counts->sounds || !counts->songs || !counts->images) {
        errno = EILSEQ;
        goto done;
    }
    if (inst_cues_write(dir, &cues, &tracks, write_plain) ||
        inst_export_world(dir, rom->bytes + world->offset, world->size, write_plain, &exported))
        goto done;
    counts->world_images = exported.images;
    counts->models = exported.models;
    counts->levels = exported.levels;
    result = validate(dir, counts);
done:
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

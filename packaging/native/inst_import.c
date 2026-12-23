/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The ROM importer: converts cartridge audio, UI textures, boot art, fonts, world textures, models,
 * and native levels directly into an uncompressed STORE-mode .pk3 archive (or a directory for unit tests),
 * then validates every entry's checksum, header, and native binary format.
 */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_import.h"

#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets/pack_pk3.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_export.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_wav.h"
#include "packaging/native/inst_zip.h"

/* ---- Path classification for clean MoTech .pk3 layout ---- */

static bool ends_with(const char *s, const char *suffix)
{
    const size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

static bool starts_with(const char *s, const char *prefix)
{
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

int inst_import_classify_path(const char *path)
{
    if (!path || !motech_pack_path_valid(path)) return MOTECH_ASSET_UNKNOWN;
    if (strcmp(path, INST_PACK_FILE) == 0) return MOTECH_ASSET_DATA;
    if (starts_with(path, "fonts/") && ends_with(path, ".png")) return MOTECH_ASSET_IMAGE;
    if (starts_with(path, "fonts/") && ends_with(path, ".bin")) return MOTECH_ASSET_BINARY;
    if (starts_with(path, "textures/") && ends_with(path, ".png")) return MOTECH_ASSET_IMAGE;
    if (starts_with(path, "textures/") && ends_with(path, ".txt")) return MOTECH_ASSET_TEXT;
    if (starts_with(path, "images/") && ends_with(path, ".png")) return MOTECH_ASSET_IMAGE;
    if (starts_with(path, "images/") && ends_with(path, ".txt")) return MOTECH_ASSET_TEXT;
    if (starts_with(path, "audio/") && ends_with(path, ".wav")) return MOTECH_ASSET_SOUND;
    if ((starts_with(path, "audio/") || starts_with(path, "music/")) && ends_with(path, ".mid"))
        return MOTECH_ASSET_MUSIC;
    if ((starts_with(path, "data/") || starts_with(path, "levels/")) && ends_with(path, ".json"))
        return MOTECH_ASSET_DATA;
    if (starts_with(path, "data/") && ends_with(path, ".txt")) return MOTECH_ASSET_TEXT;
    if ((starts_with(path, "data/") || starts_with(path, "levels/")) && ends_with(path, ".bin"))
        return MOTECH_ASSET_BINARY;
    if ((starts_with(path, "models/") || starts_with(path, "levels/")) && ends_with(path, ".glb"))
        return MOTECH_ASSET_MODEL;
    return MOTECH_ASSET_UNKNOWN;
}

/* ---- Helpers ---- */

static const InstPackSlice *find_slice(const InstPackSlice *slices, size_t count, const char *name)
{
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(slices[i].name, name)) return &slices[i];
    return nullptr;
}

static void emit_progress(InstImportProgressFn fn, void *ctx, float frac, const char *stage)
{
    if (!fn) return;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    fn(frac, stage, ctx);
}

/* ---- Pluggable sink (directory vs streaming .pk3 writer) ---- */

typedef struct {
    InstZipWriter *zip;     /* non-null when streaming to .pk3 */
    const char *stage_root; /* prefix stripped from full paths handed to InstWriteFile */
    size_t stage_len;
    InstImportProgressFn progress;
    void *progress_ctx;
    size_t world_files_written;
    float prog_base;
    float prog_span;
    size_t prog_est;
    const char *prog_stage;
} ImportSink;

static ImportSink *g_active_sink;

static int sink_write_rel(ImportSink *sink, const char *rel, const uint8_t *bytes, size_t size)
{
    if (sink->zip) {
        if (inst_zip_writer_add(sink->zip, rel, bytes, size) != 0) return -1;
        if (sink->progress && sink->prog_est > 0) {
            ++sink->world_files_written;
            if ((sink->world_files_written & 63u) == 0u) {
                float t = (float)sink->world_files_written / (float)sink->prog_est;
                if (t > 1.0f) t = 1.0f;
                emit_progress(sink->progress, sink->progress_ctx, sink->prog_base + t * sink->prog_span,
                              sink->prog_stage);
            }
        }
        return 0;
    }
    const int status = motech_fs_write_file(motech_fs_posix(), sink->stage_root, rel, bytes, size);
    if (status == MOTECH_OK) return 0;
    errno = status == MOTECH_ERR_NOMEM ? ENOMEM : EIO;
    return -1;
}

static int sink_store_owned(ImportSink *sink, const char *rel, void *bytes, size_t size)
{
    const int rc = sink_write_rel(sink, rel, (const uint8_t *)bytes, size);
    free(bytes);
    return rc;
}

/* InstWriteFile adapter for inst_cues_write, inst_images_export_boot, inst_export_world. */
static int sink_write_full(const char *path, const uint8_t *bytes, size_t size)
{
    ImportSink *sink = g_active_sink;
    if (!sink || !path) {
        errno = EINVAL;
        return -1;
    }
    if (!sink->zip) {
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
    if (strncmp(path, sink->stage_root, sink->stage_len) != 0 || path[sink->stage_len] != '/') {
        errno = EINVAL;
        return -1;
    }
    const char *rel = path + sink->stage_len + 1;
    return sink_write_rel(sink, rel, bytes, size);
}

static int import_audio_into(const InstRom *rom, const InstPackSlice *slice, ImportSink *sink,
                             InstImportCounts *counts, InstCueList *cues, InstCueList *tracks)
{
    const uint8_t *src = rom->bytes + slice->offset;
    size_t count = 0;
    InstPayload *list = inst_payloads(slice, src, slice->size, &count);
    if (!list) {
        errno = EILSEQ;
        return -1;
    }
    int result = -1;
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
            if (sink_store_owned(sink, rel, wav, wav_size)) goto done;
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
                errno = EILSEQ;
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
            if (sink_store_owned(sink, track->path, mid, mid_size)) {
                free(json);
                goto done;
            }
            if (inst_cues_track_meta_path(rel, sizeof rel, track->id)) {
                free(json);
                goto done;
            }
            if (sink_store_owned(sink, rel, json, json_size)) goto done;
            counts->songs++;
        }
        if (sink->progress && count > 0 && (i & 31u) == 0u) {
            emit_progress(sink->progress, sink->progress_ctx, 0.05f + 0.20f * ((float)i / (float)count),
                          "Importing audio...");
        }
    }
    /* the music instruments: the keymaps, root keys, envelopes and loops of the bank the sequencer plays */
    uint8_t *bank = nullptr;
    size_t bank_size = 0;
    if (inst_music_bank(slice, src, slice->size, &bank, &bank_size)) {
        errno = EILSEQ;
        goto done;
    }
    if (sink_store_owned(sink, "data/music/bank.bin", bank, bank_size)) goto done;
    result = 0;
done:
    free(list);
    return result;
}

static int import_images_into(const InstRom *rom, const InstPackSlice *slice, ImportSink *sink, InstImportCounts *counts)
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
        snprintf(rel, sizeof rel, INST_IMAGES_UI_DIR "/%04zu.png", counts->images);
        if (sink_store_owned(sink, rel, png, png_size)) goto done;
        counts->images++;
        if (sink->progress && count > 0 && (i & 15u) == 0u) {
            emit_progress(sink->progress, sink->progress_ctx, 0.25f + 0.10f * ((float)i / (float)count),
                          "Importing UI textures...");
        }
    }
    result = 0;
done:
    free(list);
    return result;
}

/* ---- Native cart binary verification ---- */

static size_t cart_index(const char *path, const char *(*names)(size_t), size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        const char *name = names(i);
        const size_t length = name ? strlen(name) : 0;
        if (name && !strncmp(path, name, length) && !strcmp(path + length, ".bin")) return i;
    }
    return count;
}

static bool verify_cart_binary(const char *path, const void *bytes, size_t size)
{
    const InstCartLayout *layout = nullptr;
    InstCartTypeId type = INST_CART_RAW;
    const size_t length = strlen(path);
    if (length < 5 || strcmp(path + length - 4, ".bin")) return true;
    if (!strncmp(path, "data/world/", 11)) {
        const size_t group = cart_index(path + 11, inst_level_root_name, INST_CART_ROOT_GROUPS);
        layout = group < INST_CART_ROOT_GROUPS ? inst_cart_root_layout((uint32_t)group) : nullptr;
        if (!layout) {
            fprintf(stderr, "import: %s is no live root group of the world\n", path);
            return false;
        }
        type = layout->root;
    } else if (!strncmp(path, "levels/", 7) && length > 12 && path[11] == '/') {
        const size_t section = cart_index(path + 12, inst_level_section_name, INST_CART_LEVEL_SECTIONS);
        if (section >= INST_CART_LEVEL_SECTIONS) {
            fprintf(stderr, "import: %s is no section of a level\n", path);
            return false;
        }
        layout = inst_cart_level_layout();
        type = inst_cart_level_section_type((uint32_t)section);
    } else {
        return true;
    }
    const bool packed_left = inst_cart_rnc_magic_count(bytes, size) != 0;
    const bool bad = packed_left || (size && type != INST_CART_RAW && inst_cart_verify(layout, type, bytes, size, nullptr));
    if (bad) {
        fprintf(stderr, "import: %s is not native pack data: %s\n", path,
                packed_left ? "an RNC stream is left in it" : inst_cart_error());
        return false;
    }
    return true;
}

/* ---- .pk3 archive validator ---- */

int inst_import_validate_pk3(const char *pk3_path, InstImportCounts *counts, char *err, size_t err_cap)
{
    char reason[256] = "";
    Pack_Pk3 *pk3 = Pack_Pk3Open(pk3_path, reason, sizeof reason);
    if (!pk3) {
        if (err && err_cap) snprintf(err, err_cap, "cannot open pk3: %s", reason);
        errno = EBADMSG;
        return -1;
    }
    if (Pack_Pk3Verify(pk3, reason, sizeof reason) != MOTECH_OK) {
        Pack_Pk3Close(pk3);
        if (err && err_cap) snprintf(err, err_cap, "pk3 verification failed: %s", reason);
        errno = EBADMSG;
        return -1;
    }
    if (Pack_Pk3Exists(pk3, "rom.z64")) {
        Pack_Pk3Close(pk3);
        if (err && err_cap) snprintf(err, err_cap, "pk3 must not retain rom.z64");
        errno = EBADMSG;
        return -1;
    }
    size_t problems = 0;
    const size_t n = Pack_Pk3Count(pk3);
    for (size_t i = 0; i < n; ++i) {
        const char *path = Pack_Pk3Name(pk3, i);
        const MoTechAssetKind kind = (MoTechAssetKind)inst_import_classify_path(path);
        if (kind == MOTECH_ASSET_UNKNOWN) {
            fprintf(stderr, "import: %s refused by the pack validator: unknown asset path\n", path);
            ++problems;
            continue;
        }
        void *bytes = nullptr;
        size_t size = 0;
        if (Pack_Pk3Read(pk3, path, 256u << 20, &bytes, &size) != MOTECH_OK) {
            fprintf(stderr, "import: %s cannot be read back from pk3\n", path);
            ++problems;
            continue;
        }
        if (motech_pack_validate_data(kind, bytes, size) != MOTECH_OK || !verify_cart_binary(path, bytes, size)) {
            fprintf(stderr, "import: %s failed content validation\n", path);
            ++problems;
        }
        free(bytes);
    }
    Pack_Pk3Close(pk3);
    if (counts) counts->problems += problems;
    if (problems) {
        if (err && err_cap) snprintf(err, err_cap, "%zu pack entries failed validation", problems);
        errno = EBADMSG;
        return -1;
    }
    return 0;
}

/* ---- Directory validator (for legacy direct-directory tests) ---- */

typedef struct {
    const MoTechVfs *vfs;
    InstImportCounts *counts;
    size_t problems;
} DirCheck;

static void check_dir_entry(void *user, const char *path, size_t layer)
{
    (void)layer;
    DirCheck *check = user;
    const MoTechAssetKind kind = (MoTechAssetKind)inst_import_classify_path(path);
    if (kind == MOTECH_ASSET_UNKNOWN) {
        fprintf(stderr, "import: %s refused by the pack validator: invalid path\n", path);
        ++check->problems;
        ++check->counts->problems;
        return;
    }
    void *bytes = nullptr;
    size_t size = 0;
    if (motech_vfs_read(check->vfs, path, &bytes, &size) != MOTECH_OK) {
        fprintf(stderr, "import: %s cannot be read back\n", path);
        ++check->problems;
        ++check->counts->problems;
        return;
    }
    if (motech_pack_validate_data(kind, bytes, size) != MOTECH_OK || !verify_cart_binary(path, bytes, size)) {
        ++check->problems;
        ++check->counts->problems;
    }
    motech_vfs_free(bytes);
}

static int validate_dir(const char *dir, InstImportCounts *counts)
{
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs) {
        errno = ENOMEM;
        return -1;
    }
    DirCheck check = {vfs, counts, 0};
    int status = motech_vfs_add_layer(vfs, "import", dir);
    if (status == MOTECH_OK) status = motech_vfs_list(vfs, nullptr, check_dir_entry, &check);
    motech_vfs_destroy(vfs);
    if (status != MOTECH_OK) {
        errno = EIO;
        return -1;
    }
    if (check.problems) {
        errno = EBADMSG;
        return -1;
    }
    return 0;
}

static int remove_scratch_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st;
    (void)flag;
    (void)ftw;
    return remove(path);
}

static void remove_scratch_tree(const char *path)
{
    if (path && *path) (void)nftw(path, remove_scratch_entry, 16, FTW_DEPTH | FTW_PHYS);
}

/* ---- Public entry points ---- */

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
    ImportSink sink = {.stage_root = dir, .stage_len = strlen(dir)};
    InstCueList cues = {0}, tracks = {0};
    int result = import_audio_into(rom, audio, &sink, counts, &cues, &tracks);
    if (!result && (!counts->sounds || !counts->songs)) {
        errno = EILSEQ;
        result = -1;
    }
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

static InstImportFontFn font_hook;
static void *font_hook_ctx;

void inst_import_set_font_hook(InstImportFontFn fn, void *ctx)
{
    font_hook = fn;
    font_hook_ctx = ctx;
}

/* Builds the prompt font from the ROM and hands it to the hook. A ROM with no font is refused: the screen has no other. */
static int announce_prompt_font(const InstRom *rom, char *err, size_t err_cap)
{
    if (!font_hook) return 0;
    InstFontCapture font;
    if (inst_images_prompt_font_build(rom->bytes, rom->size, &font)) {
        const int saved = errno;
        if (err && err_cap) snprintf(err, err_cap, "the ROM has no prompt font: %s", strerror(saved));
        errno = saved;
        return -1;
    }
    font_hook(font.rgba, font.width, font.height, font.metrics, font_hook_ctx);
    free(font.rgba);
    return 0;
}

int inst_import_media_pk3(const InstRom *rom, const InstPackSlice *slices, size_t count,
                          const char *manifest_text, size_t manifest_size, const char *pk3_path,
                          InstImportProgressFn progress, void *progress_ctx, InstImportCounts *counts,
                          char *err, size_t err_cap)
{
    InstImportCounts local = {0};
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    const InstPackSlice *audio = rom && slices && pk3_path ? find_slice(slices, count, "audio") : nullptr;
    const InstPackSlice *graphics = audio ? find_slice(slices, count, "graphics") : nullptr;
    const InstPackSlice *world = graphics ? find_slice(slices, count, "world") : nullptr;
    if (!world || !rom->bytes || audio->offset > rom->size || audio->size > rom->size - audio->offset ||
        graphics->offset > rom->size || graphics->size > rom->size - graphics->offset || world->offset > rom->size ||
        world->size > rom->size - world->offset) {
        if (err && err_cap) snprintf(err, err_cap, "invalid ROM slices");
        errno = EINVAL;
        return -1;
    }
    if (announce_prompt_font(rom, err, err_cap)) return -1;

    /* Tiny empty scratch dir next to pk3_path for mkdir calls inside exporters (zero asset files hit disk). */
    char scratch[INST_PATH];
    const int sn = snprintf(scratch, sizeof scratch, "%s.dirs", pk3_path);
    if (sn < 0 || (size_t)sn >= sizeof scratch) {
        if (err && err_cap) snprintf(err, err_cap, "pk3 path too long");
        errno = ENAMETOOLONG;
        return -1;
    }
    remove_scratch_tree(scratch);
    if (mkdir(scratch, 0755) != 0) {
        if (err && err_cap) snprintf(err, err_cap, "cannot create scratch dir: %s", strerror(errno));
        return -1;
    }

    char zerr[256] = "";
    InstZipWriter *writer = inst_zip_writer_create(pk3_path, zerr, sizeof zerr);
    if (!writer) {
        const int saved = errno;
        remove_scratch_tree(scratch);
        if (err && err_cap) snprintf(err, err_cap, "cannot create pk3: %s", zerr);
        errno = saved;
        return -1;
    }

    ImportSink sink = {
        .zip = writer,
        .stage_root = scratch,
        .stage_len = strlen(scratch),
        .progress = progress,
        .progress_ctx = progress_ctx,
        .prog_base = 0.40f,
        .prog_span = 0.45f,
        .prog_est = 21500u,
        .prog_stage = "Exporting world textures, models & levels...",
    };
    g_active_sink = &sink;

    InstCueList cues = {0}, tracks = {0};
    InstExportCounts exported = {0};
    int result = -1;

    emit_progress(progress, progress_ctx, 0.05f, "Importing audio...");
    if (import_audio_into(rom, audio, &sink, counts, &cues, &tracks)) goto fail;
    emit_progress(progress, progress_ctx, 0.25f, "Importing UI textures...");
    if (import_images_into(rom, graphics, &sink, counts)) goto fail;
    if (!counts->sounds || !counts->songs || !counts->images) {
        errno = EILSEQ;
        goto fail;
    }
    emit_progress(progress, progress_ctx, 0.35f, "Writing audio cues & boot art...");
    if (inst_cues_write(scratch, &cues, &tracks, sink_write_full)) goto fail;
    if (inst_images_export_boot(scratch, rom->bytes, rom->size, sink_write_full)) goto fail;
    emit_progress(progress, progress_ctx, 0.40f, "Exporting world textures, models & levels...");
    if (inst_export_world(scratch, rom->bytes + world->offset, world->size, sink_write_full, &exported)) goto fail;
    counts->world_images = exported.images;
    counts->models = exported.models;
    counts->levels = exported.levels;

    if (manifest_text && manifest_size) {
        emit_progress(progress, progress_ctx, 0.86f, "Writing pack.json...");
        if (inst_zip_writer_add(writer, INST_PACK_FILE, manifest_text, manifest_size) != 0) goto fail;
    }

    g_active_sink = nullptr;
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    remove_scratch_tree(scratch);

    emit_progress(progress, progress_ctx, 0.88f, "Finalizing .pk3 archive...");
    if (inst_zip_writer_finish(writer, zerr, sizeof zerr) != 0) {
        if (err && err_cap) snprintf(err, err_cap, "cannot finalize pk3: %s", zerr);
        return -1;
    }
    writer = nullptr;

    emit_progress(progress, progress_ctx, 0.92f, "Verifying .pk3 checksums...");
    if (inst_import_validate_pk3(pk3_path, counts, err, err_cap) != 0) {
        const int saved = errno;
        (void)remove(pk3_path);
        errno = saved;
        return -1;
    }
    emit_progress(progress, progress_ctx, 1.0f, "Pack verified.");
    return 0;

fail: {
    const int saved = errno ? errno : EIO;
    g_active_sink = nullptr;
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    inst_zip_writer_abort(writer);
    remove_scratch_tree(scratch);
    if (err && err_cap && !err[0]) snprintf(err, err_cap, "ROM extraction failed: %s", strerror(saved));
    errno = saved;
    return result;
}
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
    ImportSink sink = {.stage_root = dir, .stage_len = strlen(dir)};
    g_active_sink = &sink;
    InstCueList cues = {0}, tracks = {0};
    InstExportCounts exported = {0};
    int result = -1;
    if (import_audio_into(rom, audio, &sink, counts, &cues, &tracks) ||
        import_images_into(rom, graphics, &sink, counts))
        goto done;
    if (!counts->sounds || !counts->songs || !counts->images) {
        errno = EILSEQ;
        goto done;
    }
    if (inst_cues_write(dir, &cues, &tracks, sink_write_full) ||
        inst_export_world(dir, rom->bytes + world->offset, world->size, sink_write_full, &exported))
        goto done;
    counts->world_images = exported.images;
    counts->models = exported.models;
    counts->levels = exported.levels;
    result = validate_dir(dir, counts);
done:
    g_active_sink = nullptr;
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

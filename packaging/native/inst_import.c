/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The ROM importer: converts cartridge audio, UI textures, boot art, fonts, world textures, models,
 * native levels, text and menu layouts directly into an uncompressed STORE-mode .pk3 archive, catalogs every entry of
 * every cartridge table, then validates every entry's checksum, header, and native binary format.
 */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_import.h"

#include <errno.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "motech/pack_archive.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_catalog.h"
#include "packaging/native/inst_catalog_cart.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_export.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_step.h"
#include "packaging/native/inst_text.h"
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
    static const struct {
        const char *folder, *suffix;
        int kind;
    } kinds[] = {
        {"fonts/", ".png", MOTECH_ASSET_IMAGE},     {"fonts/", ".bin", MOTECH_ASSET_BINARY},
        {"textures/", ".png", MOTECH_ASSET_IMAGE},  {"textures/", ".txt", MOTECH_ASSET_TEXT},
        {"images/", ".png", MOTECH_ASSET_IMAGE},    {"images/", ".txt", MOTECH_ASSET_TEXT},
        {"audio/", ".wav", MOTECH_ASSET_SOUND},     {"audio/", ".mid", MOTECH_ASSET_MUSIC},
        {"music/", ".mid", MOTECH_ASSET_MUSIC},     {"data/", ".json", MOTECH_ASSET_DATA},
        {"levels/", ".json", MOTECH_ASSET_DATA},    {"data/", ".txt", MOTECH_ASSET_TEXT},
        {"data/", ".bin", MOTECH_ASSET_BINARY},     {"levels/", ".bin", MOTECH_ASSET_BINARY},
        {"models/", ".glb", MOTECH_ASSET_MODEL},    {"levels/", ".glb", MOTECH_ASSET_MODEL},
    };
    if (!path || !motech_pack_path_valid(path)) return MOTECH_ASSET_UNKNOWN;
    if (strcmp(path, INST_PACK_FILE) == 0) return MOTECH_ASSET_DATA;
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i)
        if (starts_with(path, kinds[i].folder) && ends_with(path, kinds[i].suffix)) return kinds[i].kind;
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
    InstCatalog *catalog;   /* learns every file streamed to a whole .pk3, nullptr for a pack beside another */
    const MoTechArchive *beside; /* the pack whose files are left out where they are the same, nullptr for a whole pack */
    const char *stage_root; /* prefix stripped from full paths handed to InstWriteFile */
    size_t stage_len;
    InstImportProgressFn progress;
    void *progress_ctx;
    size_t files; /* streamed or left out so far */
    size_t bytes; /* streamed so far */
    double began; /* when the first file was asked for, in seconds */
    const atomic_int *cancel; /* not 0 stops the import, nullptr for never */
} ImportSink;

/* Tells whether the caller stopped the import, and leaves the reason in errno. */
static bool is_cancelled(const atomic_int *cancel)
{
    if (!cancel || !atomic_load(cancel)) return false;
    errno = ECANCELED;
    return true;
}

/* The parts of the cartridge an import reads, as its steps count them. */
enum { PARTS = 5 };

static double seconds_now(void)
{
    struct timespec now = {0};
    (void)clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + 1e-9 * (double)now.tv_nsec;
}

/* The packs of the supported ROMs hold 23112 to 23315 files. */
static constexpr float PACK_FILES = 23315.0f;
/* The part of the import that writes files. Reading the finished pack back takes the rest. */
static constexpr float WRITE_SPAN = 0.85f;

static ImportSink *g_active_sink;

/* Tells the receiver the step the import is at (inst_step.h), at the place its file count has reached. */
static void sink_tell(const ImportSink *sink, const char *text)
{
    const float written = (float)sink->files / PACK_FILES;
    emit_progress(sink->progress, sink->progress_ctx, WRITE_SPAN * (written < 1.0f ? written : 1.0f), text);
}

/* Tells that part `part` of PARTS of the cartridge is read now. */
static void sink_read(const ImportSink *sink, const char *what, size_t part)
{
    if (!sink->progress) return;
    char text[INST_STEP_TEXT_CAP];
    inst_step_counted(text, INST_STEP_READING, what, part, PARTS);
    sink_tell(sink, text);
}

/* The MB a second the pack has taken its files at. */
static double sink_rate(const ImportSink *sink)
{
    const double passed = seconds_now() - sink->began;
    return passed > 0.0 ? (double)sink->bytes / 1e6 / passed : 0.0;
}

/* Tells that a file was written. */
static void sink_wrote(const ImportSink *sink, const char *rel)
{
    if (!sink->progress) return;
    char text[INST_STEP_TEXT_CAP];
    inst_step_written(text, rel, sink_rate(sink));
    sink_tell(sink, text);
}

/* Tells whether the pack that this one stands beside holds the same file. */
static bool held_beside(const MoTechArchive *beside, const char *rel, const uint8_t *bytes, size_t size)
{
    void *held = nullptr;
    size_t held_size = 0;
    if (!beside || motech_archive_read_unchecked(beside, rel, size, &held, &held_size) != MOTECH_OK) return false;
    const bool same = held_size == size && memcmp(held, bytes, size) == 0;
    free(held);
    return same;
}

/* Streams one file to the .pk3, or leaves it out where the pack beside it holds the same one. */
static int sink_stream(ImportSink *sink, const char *rel, const uint8_t *bytes, size_t size)
{
    if (is_cancelled(sink->cancel)) return -1;
    const bool held = held_beside(sink->beside, rel, bytes, size);
    if (!held && inst_zip_writer_add(sink->zip, rel, bytes, size) != 0) return -1;
    if (sink->catalog && inst_catalog_file(sink->catalog, rel, bytes, size)) return -1;
    ++sink->files;
    if (!held) {
        sink->bytes += size;
        sink_wrote(sink, rel);
    } else if (sink->progress) {
        char text[INST_STEP_TEXT_CAP];
        inst_step_counted(text, INST_STEP_CHECKING, rel, sink->files, (size_t)PACK_FILES);
        sink_tell(sink, text);
    }
    return 0;
}

static int sink_write_rel(ImportSink *sink, const char *rel, const uint8_t *bytes, size_t size)
{
    if (sink->zip) return sink_stream(sink, rel, bytes, size);
    const int status = motech_fs_write_file(motech_fs_host(), sink->stage_root, rel, bytes, size);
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

/* InstWriteFile adapter for the exporters, which hand over a path below the scratch folder. */
static int sink_write_full(const char *path, const uint8_t *bytes, size_t size)
{
    ImportSink *sink = g_active_sink;
    if (!sink || !sink->zip || !path) {
        errno = EINVAL;
        return -1;
    }
    if (strncmp(path, sink->stage_root, sink->stage_len) != 0 || path[sink->stage_len] != '/') {
        errno = EINVAL;
        return -1;
    }
    const char *rel = path + sink->stage_len + 1;
    return sink_write_rel(sink, rel, bytes, size);
}

/* Stores one ADPCM sample as a WAV file. */
static int import_sample(const uint8_t *src, const InstPackSlice *slice, const InstPayload *payload, ImportSink *sink,
                         InstImportCounts *counts)
{
    char rel[96];
    int16_t book[INST_WAV_BOOK_HALVES];
    int np;
    uint8_t *wav = nullptr;
    size_t wav_size = 0;
    if (inst_payload_book(src, slice->size, payload, book, &np) ||
        inst_wav_write(src + payload->start, payload->size / INST_WAV_FRAME_BYTES, book, np, &wav, &wav_size)) {
        errno = EILSEQ;
        return -1;
    }
    if (inst_cues_sample_path(rel, sizeof rel, payload->start)) {
        free(wav);
        return -1;
    }
    if (sink_store_owned(sink, rel, wav, wav_size)) return -1;
    counts->sounds++;
    return 0;
}

/* The cue of the track that plays the song at a place, or NULL. */
static const InstCue *find_track(const InstCueList *tracks, size_t source)
{
    for (size_t t = 0; t < tracks->count; ++t)
        if (tracks->rows[t].source == source) return &tracks->rows[t];
    return nullptr;
}

/* Stores one song as a MIDI file and its JSON. */
static int import_song(const uint8_t *src, const InstPayload *payload, const InstCueList *tracks, ImportSink *sink,
                       InstImportCounts *counts)
{
    char rel[96];
    const uint8_t *song = src + payload->start;
    uint8_t *mid = nullptr;
    char *json = nullptr;
    size_t mid_size = 0, json_size = 0;
    const InstCue *track = find_track(tracks, payload->start);
    if (!track) {
        errno = EILSEQ;
        return -1;
    }
    if (payload->size < INST_SONG_HEADER_BYTES ||
        inst_midi_write(song + INST_SONG_HEADER_BYTES, payload->size - INST_SONG_HEADER_BYTES, true, &mid, &mid_size) ||
        inst_song_json_write(song, &json, &json_size)) {
        free(mid);
        errno = EILSEQ;
        return -1;
    }
    if (sink_store_owned(sink, track->path, mid, mid_size)) {
        free(json);
        return -1;
    }
    if (inst_cues_track_meta_path(rel, sizeof rel, track->id)) {
        free(json);
        return -1;
    }
    if (sink_store_owned(sink, rel, json, json_size)) return -1;
    counts->songs++;
    return 0;
}

/* Stores the music instruments, the keymaps, root keys, envelopes and loops of the bank the sequencer plays, and for a
 * .pk3 the sound bank of the cues. */
static int import_banks(const uint8_t *src, const InstPackSlice *slice, const InstPayload *list, size_t count,
                        ImportSink *sink)
{
    uint8_t *bank = nullptr;
    size_t bank_size = 0;
    if (inst_music_bank(slice, src, slice->size, &bank, &bank_size)) {
        errno = EILSEQ;
        return -1;
    }
    if (sink_store_owned(sink, "data/music/bank.bin", bank, bank_size)) return -1;
    if (!sink->zip) return 0;
    char *variants = nullptr;
    size_t variants_size = 0;
    if (inst_cues_bank_build(slice, src, list, count, &variants, &variants_size)) return -1;
    return sink_store_owned(sink, INST_CUES_BANK_FILE, variants, variants_size) ? -1 : 0;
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
        if (!strcmp(payload->kind, "adpcm")) {
            if (import_sample(src, slice, payload, sink, counts)) goto done;
        } else if (!strcmp(payload->kind, "sequence")) {
            if (import_song(src, payload, tracks, sink, counts)) goto done;
        } else if (sink->zip) { /* a staged pack folder keeps any other kind as its raw payload file */
            fprintf(stderr, "import: audio entry %zu is of the kind %s, which has no pack file\n", i, payload->kind);
            errno = EILSEQ;
            goto done;
        }
    }
    if (import_banks(src, slice, list, count, sink)) goto done;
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
        if (!strcmp(image->kind, "image_palette")) continue; /* its bytes are in its image's file */
        if (strcmp(image->kind, "image")) {
            fprintf(stderr, "import: menu texture data %zu is of the kind %s, which has no pack file\n", i, image->kind);
            errno = EILSEQ;
            goto done;
        }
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
    bool bad = packed_left;
    if (!bad && size && type != INST_CART_RAW)
        bad = inst_cart_verify(layout, type, bytes, size, nullptr);
    if (bad) {
        fprintf(stderr, "import: %s is not native pack data: %s\n", path,
                packed_left ? "an RNC stream is left in it" : inst_cart_error());
        return false;
    }
    return true;
}

/* ---- .pk3 archive validator ---- */

/* Checks the checksums of a pack and that it keeps no cartridge image. */
static bool pack_sealed(const MoTechArchive *pk3, char *err, size_t err_cap)
{
    const char *bad = nullptr;
    const int proof = motech_archive_verify(pk3, &bad);
    if (proof != MOTECH_OK) {
        if (err && err_cap) snprintf(err, err_cap, "pk3 verification failed: %s %s", motech_status_name(proof), bad ? bad : "");
        return false;
    }
    if (motech_archive_holds(pk3, "rom.z64")) {
        if (err && err_cap) snprintf(err, err_cap, "pk3 must not retain rom.z64");
        return false;
    }
    return true;
}

/* Checks one entry of a pack by the kind of its path. */
static bool entry_valid(const MoTechArchive *pk3, const char *path)
{
    const MoTechAssetKind kind = (MoTechAssetKind)(inst_import_classify_path(path));
    if (kind == MOTECH_ASSET_UNKNOWN) {
        fprintf(stderr, "import: %s refused by the pack validator: unknown asset path\n", path);
        return false;
    }
    void *bytes = nullptr;
    size_t size = 0;
    if (motech_archive_read_unchecked(pk3, path, 256u << 20, &bytes, &size) != MOTECH_OK) {
        fprintf(stderr, "import: %s cannot be read back from pk3\n", path);
        return false;
    }
    const bool valid = motech_pack_validate_data(kind, bytes, size) == MOTECH_OK && verify_cart_binary(path, bytes, size);
    if (!valid)
        fprintf(stderr, "import: %s failed content validation\n", path);
    free(bytes);
    return valid;
}

/* Fails with a text, when the caller has room for one, and a reason. */
static int fail_validation(char *err, size_t err_cap, const char *text, int reason)
{
    if (err && err_cap) snprintf(err, err_cap, "%s", text);
    errno = reason;
    return -1;
}

/* Validates a pack as inst_import_validate_pk3 does, until the caller stops it. */
static int validate_pack(const char *pk3_path, InstImportProgressFn progress, void *progress_ctx, const atomic_int *cancel,
                         InstImportCounts *counts, char *err, size_t err_cap)
{
    MoTechArchive *pk3 = nullptr;
    const int opened = motech_archive_open_file(pk3_path, true, &pk3);
    if (opened != MOTECH_OK) {
        if (err && err_cap) snprintf(err, err_cap, "cannot open pk3: %s", motech_status_name(opened));
        errno = EBADMSG;
        return -1;
    }
    char step[INST_STEP_TEXT_CAP];
    inst_step_counted(step, INST_STEP_CHECKING, "checksums", 0, 1);
    emit_progress(progress, progress_ctx, 0.0f, step);
    if (!pack_sealed(pk3, err, err_cap)) {
        motech_archive_close(pk3);
        errno = EBADMSG;
        return -1;
    }
    size_t problems = 0;
    const size_t n = motech_archive_count(pk3);
    bool stopped = false;
    for (size_t i = 0; i < n && !stopped; ++i) {
        const char *path = motech_archive_name(pk3, i);
        if (progress) {
            inst_step_counted(step, INST_STEP_CHECKING, path, i + 1, n);
            emit_progress(progress, progress_ctx, (float)i / (float)n, step);
        }
        if (!entry_valid(pk3, path))
            ++problems;
        stopped = is_cancelled(cancel);
    }
    motech_archive_close(pk3);
    if (stopped) return fail_validation(err, err_cap, "the import was stopped", ECANCELED);
    if (counts) counts->problems += problems;
    if (!problems) return 0;
    char text[64];
    snprintf(text, sizeof text, "%zu pack entries failed validation", problems);
    return fail_validation(err, err_cap, text, EBADMSG);
}

int inst_import_validate_pk3(const char *pk3_path, InstImportProgressFn progress, void *progress_ctx,
                             InstImportCounts *counts, char *err, size_t err_cap)
{
    return validate_pack(pk3_path, progress, progress_ctx, nullptr, counts, err, err_cap);
}

/* ---- Scratch folder ---- */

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

static bool slice_fits(const InstPackSlice *slice, const InstRom *rom)
{
    return slice->offset <= rom->size && slice->size <= rom->size - slice->offset;
}

int inst_import_audio(const InstRom *rom, const InstPackSlice *slices, size_t count, const char *dir,
                      InstImportCounts *counts)
{
    InstImportCounts local = {0};
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    const InstPackSlice *audio = rom && slices && dir ? find_slice(slices, count, "audio") : nullptr;
    if (!audio || !rom->bytes || !slice_fits(audio, rom)) {
        errno = EINVAL;
        return -1;
    }
    ImportSink sink = {.stage_root = dir, .stage_len = strlen(dir)};
    InstCueList cues = {0}, tracks = {0};
    int result = import_audio_into(rom, audio, &sink, counts, &cues, &tracks);
    const bool silent = !counts->sounds || !counts->songs;
    if (!result && silent) {
        errno = EILSEQ;
        result = -1;
    }
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

/* Places the reading of the finished pack behind the writing of it. */
typedef struct {
    InstImportProgressFn outer;
    void *outer_ctx;
} ReadBack;

static void read_back_progress(float fraction, const char *stage, void *ctx)
{
    const ReadBack *read = (const ReadBack *)ctx;
    emit_progress(read->outer, read->outer_ctx, WRITE_SPAN + (1.0f - WRITE_SPAN) * fraction, stage);
}

/* The parts of a cartridge that an import reads. */
typedef struct {
    const InstRom *rom;
    const uint8_t *cart;
    const InstPackSlice *audio, *graphics, *world;
    const InstTextFacts *facts;
} ImportSource;

/* Finds the parts of a cartridge. False when one is missing or reaches past its end. */
static bool find_source(ImportSource *source, const InstRom *rom, const uint8_t *cart, const InstPackSlice *slices,
                        size_t count)
{
    const bool loaded = rom && rom->bytes;
    if (!loaded || !cart || !slices) return false;
    *source = (ImportSource){
        .rom = rom,
        .cart = cart,
        .audio = find_slice(slices, count, "audio"),
        .graphics = find_slice(slices, count, "graphics"),
        .world = find_slice(slices, count, "world"),
        .facts = rom->dump ? inst_text_facts(rom->dump->id) : nullptr,
    };
    const InstPackSlice *const parts[] = {source->audio, source->graphics, source->world};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; ++i)
        if (!parts[i] || !slice_fits(parts[i], rom)) return false;
    return source->facts != nullptr;
}

/* The sounds, the songs and the cues that name them. */
static int import_sounds(const ImportSource *source, const char *scratch, ImportSink *sink, InstImportCounts *counts)
{
    InstCueList cues = {0}, tracks = {0};
    sink_read(sink, "the sounds and songs", 1);
    int result = import_audio_into(source->rom, source->audio, sink, counts, &cues, &tracks);
    const bool silent = !counts->sounds || !counts->songs;
    if (!result && silent) {
        errno = EILSEQ;
        result = -1;
    }
    if (!result) result = inst_cues_write(scratch, &cues, &tracks, sink_write_full);
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    return result;
}

/* The text, the pictures and the models: all in which an edition differs from another to the eye. */
static int import_looks(const ImportSource *source, const char *scratch, ImportSink *sink, InstImportCounts *counts)
{
    const InstRom *rom = source->rom;
    const uint8_t *graphics = rom->bytes + source->graphics->offset, *world = rom->bytes + source->world->offset;
    InstExportCounts exported = {0};
    sink_read(sink, "the menu textures", 2);
    if (import_images_into(rom, source->graphics, sink, counts)) return -1;
    if (!counts->images) {
        errno = EILSEQ;
        return -1;
    }
    sink_read(sink, "the boot art and text", 3);
    if (inst_images_export_boot(scratch, rom->bytes, rom->size, sink_write_full)) return -1;
    if (inst_text_export(scratch, source->facts, source->cart, rom->size, graphics, source->graphics->size, sink_write_full))
        return -1;
    sink_read(sink, "the world textures", 4);
    if (inst_export_world(scratch, world, source->world->size, sink_write_full, &exported)) return -1;
    counts->world_images = exported.images;
    counts->models = exported.models;
    return inst_images_export_sprites(scratch, world, source->world->size, sink_write_full, &counts->sprites);
}

/* The levels, and then the catalog. It walks the cartridge tables on its own and refuses a pack that lacks any entry of
 * them. */
static int import_levels(const ImportSource *source, const char *scratch, ImportSink *sink, InstImportCounts *counts,
                         char *err, size_t err_cap)
{
    const InstRom *rom = source->rom;
    sink_read(sink, "the levels", PARTS);
    if (inst_export_levels(scratch, rom->bytes + source->world->offset, source->world->size, sink_write_full, &counts->levels))
        return -1;
    const InstCatalogSource tables = {.rom = rom->bytes, .cart = source->cart, .size = rom->size, .audio = source->audio,
                                      .graphics = source->graphics, .world = source->world, .facts = source->facts};
    if (sink->progress) {
        char step[INST_STEP_TEXT_CAP];
        inst_step_counted(step, INST_STEP_CHECKING, "every cartridge table", 1, 1);
        sink_tell(sink, step);
    }
    char *text = nullptr;
    size_t size = 0;
    if (inst_catalog_cart(sink->catalog, &tables, err, err_cap) ||
        inst_catalog_finish(sink->catalog, &text, &size, err, err_cap))
        return -1;
    const int result = inst_zip_writer_add(sink->zip, INST_CATALOG_FILE, text, size);
    free(text);
    return result;
}

/* Streams the files of the pack and pack.json last. A pack beside another takes no sound and no level: the game reads
 * those from the other one alone. */
static int import_files(const ImportSource *source, const char *scratch, ImportSink *sink, const InstImportManifest *manifest,
                        InstImportCounts *counts, char *err, size_t err_cap)
{
    const bool whole = !sink->beside;
    if (whole && import_sounds(source, scratch, sink, counts)) return -1;
    if (import_looks(source, scratch, sink, counts)) return -1;
    if (whole && import_levels(source, scratch, sink, counts, err, err_cap)) return -1;
    if (!manifest->text || !manifest->size) return 0;
    sink_wrote(sink, INST_PACK_FILE);
    return inst_zip_writer_add(sink->zip, INST_PACK_FILE, manifest->text, manifest->size);
}

/* Writes the pack through a new writer, which is finished or gone afterwards. */
static int write_pack(const ImportSource *source, const char *scratch, ImportSink *sink, const InstImportManifest *manifest,
                      const char *pk3_path, InstImportCounts *counts, char *err, size_t err_cap)
{
    char why[256] = "";
    sink->zip = inst_zip_writer_create(pk3_path, why, sizeof why);
    if (!sink->zip) {
        if (err && err_cap) snprintf(err, err_cap, "cannot create pk3: %s", why);
        return -1;
    }
    if (err && err_cap) err[0] = '\0';
    g_active_sink = sink;
    const int result = import_files(source, scratch, sink, manifest, counts, err, err_cap);
    g_active_sink = nullptr;
    if (result) {
        const int saved = errno ? errno : EIO;
        inst_zip_writer_abort(sink->zip);
        if (err && err_cap && !err[0]) snprintf(err, err_cap, "ROM extraction failed: %s", strerror(saved));
        errno = saved;
        return -1;
    }
    char flushing[INST_STEP_TEXT_CAP];
    inst_step_written(flushing, "the pack to the disk", sink_rate(sink));
    emit_progress(sink->progress, sink->progress_ctx, WRITE_SPAN, flushing);
    if (inst_zip_writer_finish(sink->zip, why, sizeof why) == 0) return 0;
    if (err && err_cap) snprintf(err, err_cap, "cannot finalize pk3: %s", why);
    return -1;
}

/* Opens what the sink needs, the pack beside this one or else the catalog of a whole one, and writes the pack. */
static int write_into(const ImportSource *source, const char *scratch, ImportSink *sink, const InstImportManifest *manifest,
                      const char *pk3_path, InstImportCounts *counts, char *err, size_t err_cap)
{
    MoTechArchive *beside = nullptr;
    const int opened = manifest->beside_path ? motech_archive_open_file(manifest->beside_path, true, &beside) : MOTECH_OK;
    if (opened != MOTECH_OK) {
        if (err && err_cap) snprintf(err, err_cap, "cannot open %s: %s", manifest->beside_path, motech_status_name(opened));
        errno = EBADMSG;
        return -1;
    }
    sink->beside = beside;
    sink->catalog = beside ? nullptr : inst_catalog_new(source->rom->dump->id);
    int result = -1;
    if (beside || sink->catalog)
        result = write_pack(source, scratch, sink, manifest, pk3_path, counts, err, err_cap);
    else if (err && err_cap)
        snprintf(err, err_cap, "ROM extraction failed: %s", strerror(ENOMEM));
    const int saved = errno;
    inst_catalog_free(sink->catalog);
    if (beside) motech_archive_close(beside);
    errno = saved;
    return result;
}

/* Reads the finished pack back, and deletes it when it does not pass. */
static int read_back_pack(const char *pk3_path, InstImportProgressFn progress, void *progress_ctx, const atomic_int *cancel,
                          InstImportCounts *counts, char *err, size_t err_cap)
{
    ReadBack read = {.outer = progress, .outer_ctx = progress_ctx};
    if (validate_pack(pk3_path, read_back_progress, &read, cancel, counts, err, err_cap) != 0) {
        const int saved = errno;
        if (remove(pk3_path))
            fprintf(stderr, "import: cannot delete %s: %s\n", pk3_path, strerror(errno));
        errno = saved;
        return -1;
    }
    char verified[INST_STEP_TEXT_CAP];
    inst_step_counted(verified, INST_STEP_CHECKING, "pack", 1, 1);
    emit_progress(progress, progress_ctx, 1.0f, verified);
    return 0;
}

int inst_import_media_pk3(const InstRom *rom, const uint8_t *cart, const InstPackSlice *slices, size_t count,
                          const InstImportManifest *manifest, const char *pk3_path, InstImportProgressFn progress,
                          void *progress_ctx, InstImportCounts *counts, char *err, size_t err_cap)
{
    InstImportCounts local = {0};
    ImportSource source;
    if (!counts) counts = &local;
    *counts = (InstImportCounts){0};
    if (!manifest || !pk3_path || !find_source(&source, rom, cart, slices, count)) {
        if (err && err_cap) snprintf(err, err_cap, "invalid ROM slices");
        errno = EINVAL;
        return -1;
    }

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
    ImportSink sink = {.stage_root = scratch, .stage_len = strlen(scratch), .progress = progress, .progress_ctx = progress_ctx,
                       .began = seconds_now(), .cancel = manifest->cancel};
    const int written = write_into(&source, scratch, &sink, manifest, pk3_path, counts, err, err_cap);
    const int saved = errno;
    remove_scratch_tree(scratch);
    errno = saved;
    if (written) return -1;
    return read_back_pack(pk3_path, progress, progress_ctx, manifest->cancel, counts, err, err_cap);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The importer's run over mocked exporters, zip writer, catalog and pack reader.
 *
 * inst_import.c alone is linked. Each exporter is a mock that writes one marker file, so the test shows that the
 * importer runs every one of them, catalogs what they write, adds the catalog and pack.json, keeps no cartridge image
 * and accepts the finished pack. Any step that fails aborts the pack. usage: test_import_media WORK_DIR
 */
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../../../tests/test_check.h"
#include "motech/pack_archive.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_catalog.h"
#include "packaging/native/inst_catalog_cart.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_export.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_media.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_text.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_wav.h"
#include "packaging/native/inst_zip.h"

/** The steps that can be made to fail, one per run. */
typedef enum {
    FAIL_NONE, FAIL_AUDIO_LIST, FAIL_CUES_DECODE, FAIL_WAV, FAIL_MIDI, FAIL_MUSIC_BANK, FAIL_CUES_BANK, FAIL_IMAGE_LIST,
    FAIL_TEXTURE, FAIL_CUES_WRITE, FAIL_BOOT, FAIL_TEXT, FAIL_WORLD, FAIL_LEVELS, FAIL_SPRITES, FAIL_CATALOG_CART,
    FAIL_CATALOG_FINISH, FAIL_ZIP_FINISH, FAIL_COUNT
} Fail;

enum { NAMES = 64, NAME = 96 };

static Fail fail_at;
static char packed[NAMES][NAME], cataloged[NAMES][NAME];
static size_t packed_count, cataloged_count;
static bool finished, aborted;

static int writer_token, catalog_token, pk3_token, whole_token;

/* The installed pack that a new one stands beside. It holds the menu font as the exporter writes it, the text page with
 * other bytes and nothing else. */
static const char k_whole[] = "whole.pk3";

/* ---- the zip writer and the pack reader over one list of names ---- */

InstZipWriter *inst_zip_writer_create(const char *path, char *error, size_t capacity)
{
    (void)path, (void)error, (void)capacity;
    return (InstZipWriter *)&writer_token;
}

int inst_zip_writer_add(InstZipWriter *writer, const char *name, const void *data, size_t size)
{
    (void)writer, (void)data, (void)size;
    Test_Check(packed_count < NAMES, "room for a packed name");
    snprintf(packed[packed_count++], NAME, "%s", name);
    return 0;
}

int inst_zip_writer_finish(InstZipWriter *writer, char *error, size_t capacity)
{
    (void)writer, (void)error, (void)capacity;
    if (fail_at == FAIL_ZIP_FINISH) return -1;
    finished = true;
    return 0;
}

void inst_zip_writer_abort(InstZipWriter *writer)
{
    (void)writer;
    aborted = true;
}

int motech_archive_open_file(const char *path, bool map, MoTechArchive **out)
{
    (void)map;
    if (!strcmp(path, k_whole))
        *out = (MoTechArchive *)&whole_token;
    else if (finished)
        *out = (MoTechArchive *)&pk3_token;
    else
        return MOTECH_ERR_NOT_FOUND;
    return MOTECH_OK;
}

void motech_archive_close(MoTechArchive *pk3)
{
    (void)pk3;
}

int motech_archive_verify(const MoTechArchive *pk3, const char **bad)
{
    (void)pk3, (void)bad;
    return MOTECH_OK;
}

size_t motech_archive_count(const MoTechArchive *pk3)
{
    (void)pk3;
    return packed_count;
}

const char *motech_archive_name(const MoTechArchive *pk3, size_t index)
{
    (void)pk3;
    return packed[index];
}

static size_t times(char (*list)[NAME], size_t count, const char *name)
{
    size_t found = 0;
    for (size_t i = 0; i < count; ++i) found += !strcmp(list[i], name);
    return found;
}

/* How many of the told steps begin with `lead`, for one that ends in a count or a rate. */
static size_t times_led(char (*list)[NAME], size_t count, const char *lead)
{
    size_t found = 0;
    for (size_t i = 0; i < count; ++i) found += !strncmp(list[i], lead, strlen(lead));
    return found;
}

bool motech_archive_holds(const MoTechArchive *pk3, const char *rel_path)
{
    (void)pk3;
    return times(packed, packed_count, rel_path) != 0;
}

int motech_archive_read_unchecked(const MoTechArchive *pk3, const char *rel_path, size_t max_bytes, void **data, size_t *size)
{
    (void)max_bytes;
    const bool whole = pk3 == (const MoTechArchive *)&whole_token, page = !strcmp(rel_path, "data/ui/pages/01.bin");
    if (whole && !page && strcmp(rel_path, "fonts/menu_font.png") != 0) return MOTECH_ERR_NOT_FOUND;
    uint8_t *bytes = calloc(1, 1);
    if (!bytes) return MOTECH_ERR_NOMEM;
    bytes[0] = whole && page;
    *data = bytes;
    *size = 1;
    return MOTECH_OK;
}

bool motech_pack_path_valid(const char *path)
{
    return path && *path;
}

MoTechStatus motech_pack_validate_data(MoTechAssetKind kind, const void *data, size_t size)
{
    (void)kind, (void)data, (void)size;
    return MOTECH_OK;
}

/* ---- the catalog ---- */

InstCatalog *inst_catalog_new(const char *cart)
{
    (void)cart;
    return (InstCatalog *)&catalog_token;
}

void inst_catalog_free(InstCatalog *catalog)
{
    (void)catalog;
}

int inst_catalog_file(InstCatalog *catalog, const char *path, const uint8_t *bytes, size_t size)
{
    (void)catalog, (void)bytes, (void)size;
    Test_Check(cataloged_count < NAMES, "room for a cataloged name");
    snprintf(cataloged[cataloged_count++], NAME, "%s", path);
    return 0;
}

int inst_catalog_cart(InstCatalog *catalog, const InstCatalogSource *source, char *err, size_t err_cap)
{
    (void)catalog, (void)source, (void)err, (void)err_cap;
    if (fail_at != FAIL_CATALOG_CART) return 0;
    errno = EILSEQ;
    return -1;
}

int inst_catalog_finish(InstCatalog *catalog, char **json, size_t *size, char *err, size_t err_cap)
{
    (void)catalog, (void)err, (void)err_cap;
    if (fail_at == FAIL_CATALOG_FINISH) {
        errno = EILSEQ;
        return -1;
    }
    *json = calloc(1, 3);
    Test_Check(*json != nullptr, "empty catalog text");
    *size = 2;
    return 0;
}

/* ---- the disk, which an import into a pack never writes through ---- */

const MoTechFs *motech_fs_host(void)
{
    static const MoTechFs none;
    return &none;
}

int motech_fs_write_file(const MoTechFs *fs, const char *root, const char *rel, const void *data, size_t size)
{
    (void)fs, (void)root, (void)rel, (void)data, (void)size;
    return MOTECH_ERR_INVALID;
}

/* ---- the audio and picture payloads ---- */

InstPayload *inst_payloads(const InstPackSlice *slice, const uint8_t *data, size_t available, size_t *count)
{
    (void)data, (void)available;
    const bool audio = !strcmp(slice->name, "audio");
    if (fail_at == (audio ? FAIL_AUDIO_LIST : FAIL_IMAGE_LIST)) return nullptr;
    InstPayload *list = calloc(2, sizeof *list);
    Test_Check(list != nullptr, "payload list");
    if (audio) {
        list[0] = (InstPayload){.start = 0, .size = 18, .kind = "adpcm"};
        list[1] = (InstPayload){.start = 32, .size = 16, .kind = "sequence"};
    } else {
        list[0] = (InstPayload){.start = 0, .size = 32, .kind = "image_palette"};
        list[1] = (InstPayload){.start = 32, .size = 8, .kind = "image", .bits = 4, .width = 4, .height = 4, .colors = 16};
    }
    *count = 2;
    return list;
}

static InstCue track_row = {.id = 52, .path = "audio/music/0052.mid", .source = 32};

int inst_cues_decode(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                     InstCueList *cues, InstCueList *tracks)
{
    (void)slice, (void)audio, (void)payloads, (void)count, (void)cues;
    if (fail_at == FAIL_CUES_DECODE) return -1;
    *tracks = (InstCueList){.rows = &track_row, .count = 1};
    return 0;
}

void inst_cue_free(InstCueList *list)
{
    *list = (InstCueList){0};
}

int inst_payload_book(const uint8_t *data, size_t available, const InstPayload *payload, int16_t book[256], int *np)
{
    (void)data, (void)available, (void)payload;
    book[0] = 0;
    *np = 1;
    return 0;
}

static int bytes_out(Fail step, uint8_t **out, size_t *size)
{
    if (fail_at == step) return -1;
    *out = calloc(1, 1);
    *size = 1;
    return *out ? 0 : -1;
}

int inst_wav_write(const uint8_t *adpcm, size_t frames, const int16_t *book, int np, uint8_t **out, size_t *size)
{
    (void)adpcm, (void)frames, (void)book, (void)np;
    return bytes_out(FAIL_WAV, out, size);
}

int inst_midi_write(const uint8_t *seq, size_t size, bool keep, uint8_t **out, size_t *out_size)
{
    (void)seq, (void)size, (void)keep;
    return bytes_out(FAIL_MIDI, out, out_size);
}

int inst_song_json_write(const uint8_t header[INST_SONG_HEADER_BYTES], char **out, size_t *out_size)
{
    (void)header;
    return bytes_out(FAIL_COUNT, (uint8_t **)out, out_size);
}

int inst_cues_sample_path(char *out, size_t size, size_t start)
{
    snprintf(out, size, "audio/sfx/%04zu.wav", start);
    return 0;
}

int inst_cues_track_meta_path(char *out, size_t size, uint32_t id)
{
    snprintf(out, size, "data/music/%04u.json", (unsigned)id);
    return 0;
}

int inst_music_bank(const InstPackSlice *slice, const uint8_t *data, size_t available, uint8_t **out, size_t *size)
{
    (void)slice, (void)data, (void)available;
    return bytes_out(FAIL_MUSIC_BANK, out, size);
}

int inst_cues_bank_build(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                         char **out, size_t *size)
{
    (void)slice, (void)audio, (void)payloads, (void)count;
    return bytes_out(FAIL_CUES_BANK, (uint8_t **)out, size);
}

int inst_texture_encode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *pixels,
                        const uint8_t *palette, uint8_t **png, size_t *size)
{
    (void)bits, (void)width, (void)height, (void)colors, (void)pixels, (void)palette;
    return bytes_out(FAIL_TEXTURE, png, size);
}

/* ---- the exporters, one marker file each ---- */

static int marker(Fail step, const char *stage, const char *rel, InstWriteFile write)
{
    if (fail_at == step) {
        errno = EILSEQ;
        return -1;
    }
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", stage, rel);
    const uint8_t byte = 0;
    return write(path, &byte, 1);
}

int inst_cues_write(const char *stage, const InstCueList *cues, const InstCueList *tracks, InstWriteFile write)
{
    (void)cues, (void)tracks;
    return marker(FAIL_CUES_WRITE, stage, "data/audio/cues.json", write);
}

int inst_images_export_boot(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write)
{
    (void)rom, (void)size;
    return marker(FAIL_BOOT, stage, "fonts/menu_font.png", write);
}

const InstTextFacts *inst_text_facts(const char *cart)
{
    static InstTextFacts facts;
    return strcmp(cart, "us-rev1") ? nullptr : &facts;
}

int inst_text_export(const char *stage, const InstTextFacts *facts, const uint8_t *rom, size_t size,
                     const uint8_t *archive, size_t archive_size, InstWriteFile write)
{
    (void)facts, (void)rom, (void)size, (void)archive, (void)archive_size;
    return marker(FAIL_TEXT, stage, "data/ui/pages/01.bin", write);
}

int inst_export_world(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, InstExportCounts *counts)
{
    (void)world, (void)size;
    *counts = (InstExportCounts){.images = 3, .models = 2};
    return marker(FAIL_WORLD, stage, "models/0000.glb", write);
}

int inst_export_levels(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *levels)
{
    (void)world, (void)size;
    *levels = 1;
    return marker(FAIL_LEVELS, stage, "levels/0000/level.json", write);
}

int inst_images_export_sprites(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written)
{
    (void)world, (void)size;
    *written = 4;
    return marker(FAIL_SPRITES, stage, "textures/sprites/0000.png", write);
}

/* ---- the seams an import without a cartridge binary never reaches ---- */

const char *inst_level_root_name(size_t group)
{
    (void)group;
    return nullptr;
}

const char *inst_level_section_name(size_t index)
{
    (void)index;
    return nullptr;
}

const InstCartLayout *inst_cart_root_layout(uint32_t group)
{
    (void)group;
    return nullptr;
}

const InstCartLayout *inst_cart_level_layout(void)
{
    return nullptr;
}

InstCartTypeId inst_cart_level_section_type(uint32_t section)
{
    (void)section;
    return INST_CART_RAW;
}

int inst_cart_verify(const InstCartLayout *layout, InstCartTypeId type, const uint8_t *native, size_t size,
                     InstCartCensus *census)
{
    (void)layout, (void)type, (void)native, (void)size, (void)census;
    return 0;
}

size_t inst_cart_rnc_magic_count(const uint8_t *bytes, size_t size)
{
    (void)bytes, (void)size;
    return 0;
}

const char *inst_cart_error(void)
{
    return "";
}

/* ---- the runs ---- */

/* What the receiver of the live text was told. */
static char told[NAMES][NAME];
static size_t told_count;
static float told_last;

static void tell(float fraction, const char *stage, void *ctx)
{
    Test_Check(ctx == told, "the receiver gets its context");
    Test_Check(fraction >= told_last && fraction <= 1.0f, "the import never runs backwards");
    Test_Check(told_count < NAMES, "room for a live text");
    told_last = fraction;
    snprintf(told[told_count++], NAME, "%s", stage);
}

static atomic_int stop; /* what the caller of the import set */

static int import(const char *pk3, const char *beside, InstImportCounts *counts)
{
    told_count = 0;
    told_last = 0.0f;
    static uint8_t image[0x400];
    static const InstPackSlice slices[] = {{"audio", 0x100, 0x100}, {"graphics", 0x200, 0x100}, {"world", 0x300, 0x100}};
    static const InstDump dump = {.id = "us-rev1"};
    const InstRom rom = {.kind = INST_ROM_SUPPORTED, .dump = &dump, .bytes = image, .size = sizeof image};
    char err[512] = "";
    packed_count = cataloged_count = 0;
    finished = aborted = false;
    const InstImportManifest manifest = {.text = "{}", .size = 2, .beside_path = beside, .cancel = &stop};
    return inst_import_media_pk3(&rom, image, slices, 3, &manifest, pk3, tell, told, counts, err, sizeof err);
}

/** A whole import packs and catalogs every exporter's file, adds the catalog and pack.json and keeps no image. */
static void import_packs_every_export(const char *pk3, const char *scratch)
{
    static const char *const files[] = {
        "audio/sfx/0000.wav", "audio/music/0052.mid", "data/music/0052.json", "data/music/bank.bin", INST_CUES_BANK_FILE,
        "textures/ui/0000.png", "data/audio/cues.json", "fonts/menu_font.png", "data/ui/pages/01.bin",
        "models/0000.glb", "levels/0000/level.json", "textures/sprites/0000.png",
    };
    const size_t count = sizeof files / sizeof files[0];
    InstImportCounts counts;
    fail_at = FAIL_NONE;
    Test_Check(import(pk3, nullptr, &counts) == 0, "the import succeeds");
    for (size_t i = 0; i < count; ++i) {
        Test_Check(times(packed, packed_count, files[i]) == 1, files[i]);
        Test_Check(times(cataloged, cataloged_count, files[i]) == 1, files[i]);
        char text[NAME];
        snprintf(text, sizeof text, "Writing %s  ", files[i]);
        Test_Check(times_led(told, told_count, text) == 1, "every file is told as it is written");
    }
    Test_Check(times_led(told, told_count, "Writing pack.json  ") == 1 &&
                   times_led(told, told_count, "Checking pack.json  ") == 1 &&
                   !strcmp(told[told_count - 1], "Checking pack  (1 / 1)") && told_last == 1.0f,
               "the read back is told for every entry and the import ends full");
    Test_Check(times(told, told_count, "Checking checksums  (0 / 1)") == 1, "the checksums are told as they are read");
    Test_Check(times(packed, packed_count, INST_CATALOG_FILE) == 1, "the catalog is packed");
    Test_Check(times(packed, packed_count, INST_PACK_FILE) == 1, "pack.json is packed");
    Test_Check(packed_count == count + 2 && !times(packed, packed_count, "rom.z64"), "nothing else is packed");
    Test_Check(finished && !aborted && counts.sounds == 1 && counts.songs == 1 && counts.images == 1 &&
                   counts.world_images == 3 && counts.models == 2 && counts.levels == 1 && counts.sprites == 4 &&
                   !counts.problems,
               "the pack is finished and counted");
    Test_Check(access(scratch, F_OK) != 0, "no scratch folder is left");
}

/** A pack beside a whole one holds the text, the pictures and the models that differ, and no sound, level or catalog. */
static void import_beside_packs_what_differs(const char *pk3, const char *scratch)
{
    static const char *const files[] = {"textures/ui/0000.png", "data/ui/pages/01.bin", "models/0000.glb",
                                        "textures/sprites/0000.png", INST_PACK_FILE};
    const size_t count = sizeof files / sizeof files[0];
    InstImportCounts counts;
    fail_at = FAIL_NONE;
    Test_Check(import(pk3, k_whole, &counts) == 0, "the import beside a whole pack succeeds");
    for (size_t i = 0; i < count; ++i) Test_Check(times(packed, packed_count, files[i]) == 1, files[i]);
    Test_Check(packed_count == count && !cataloged_count, "nothing that the whole pack holds is packed again");
    Test_Check(times_led(told, told_count, "Checking fonts/menu_font.png  ") == 1, "a file that is left out is told too");
    Test_Check(times(told, told_count, "Checking checksums  (0 / 1)") == 1 && told_last == 1.0f, "the pack is verified once");
    Test_Check(finished && !aborted && !counts.sounds && !counts.levels && counts.models == 2, "the pack is counted");
    Test_Check(access(scratch, F_OK) != 0, "no scratch folder is left");
}

/** A caller that stops the import gets no pack, and learns that it was the stop. */
static void a_stop_ends_the_import(const char *pk3, const char *scratch)
{
    InstImportCounts counts;
    fail_at = FAIL_NONE;
    atomic_store(&stop, 1);
    Test_Check(import(pk3, nullptr, &counts) == -1 && errno == ECANCELED, "a stop is told as one");
    Test_Check(!finished && aborted && packed_count == 0, "and no file is packed after it");
    Test_Check(access(scratch, F_OK) != 0, "no scratch folder is left");
    atomic_store(&stop, 0);
}

/** Every step that fails refuses the import, leaves no finished pack and removes the scratch folder. */
static void failed_step_refuses_the_import(const char *pk3, const char *scratch)
{
    InstImportCounts counts;
    for (Fail step = FAIL_NONE + 1; step < FAIL_COUNT; ++step) {
        char label[64];
        snprintf(label, sizeof label, "a failed step %d refuses the import", (int)step);
        fail_at = step;
        Test_Check(import(pk3, nullptr, &counts) == -1, label);
        Test_Check(!finished && (aborted || step == FAIL_ZIP_FINISH), label);
        Test_Check(access(scratch, F_OK) != 0, label);
    }
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_import_media WORK_DIR");
    char pk3[4096], scratch[4200];
    snprintf(pk3, sizeof pk3, "%s/import-media.pk3", argv[1]);
    snprintf(scratch, sizeof scratch, "%s.dirs", pk3);
    import_packs_every_export(pk3, scratch);
    import_beside_packs_what_differs(pk3, scratch);
    a_stop_ends_the_import(pk3, scratch);
    failed_step_refuses_the_import(pk3, scratch);
    puts("import_media: ok");
    return 0;
}

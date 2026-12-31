/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ROM byte order and identity (inst.h) over made-up cartridge images. No byte of a real ROM is
 * used. */
#include "det.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_sha1.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SIZE 4096u

static uint8_t good[SIZE], later[SIZE];
static char good_sha256[65], good_sha1[41], later_sha256[65], later_sha1[41];
static InstDump dumps[2];
static InstGame game;

static void synthetic(uint8_t *image, const char *cart, unsigned revision) {
    static const uint8_t magic[4] = {0x80, 0x37, 0x12, 0x40};
    static const char title[20] = "SYNTHETIC TEST CART";
    for (size_t i = 0; i < SIZE; ++i)
        image[i] = (uint8_t)(i * 13u + (i >> 8u));
    memcpy(image, magic, sizeof magic);
    memcpy(image + 0x20, title, sizeof title);
    memcpy(image + 0x3B, cart, 4);
    image[0x3F] = (uint8_t)revision;
}

/* The image as a file of another byte order holds it. */
static void reorder(uint8_t *out, const uint8_t *in, size_t size, InstOrder order) {
    const size_t unit = order == INST_ORDER_V64 ? 2 : order == INST_ORDER_LE ? 4 : 1;
    for (size_t i = 0; i < size; ++i)
        out[i] = in[i - i % unit + (unit - 1 - i % unit)];
}

static uint8_t *copy_of(const uint8_t *image, size_t size, InstOrder order) {
    uint8_t *out = det_poisoned(size);
    reorder(out, image, size, order);
    return out;
}

static void note_rom(const InstRom *rom) {
    det_note_number("rom-kind", (unsigned long long)rom->kind);
    det_note_text("rom-message", rom->message);
    det_note_text("rom-sha256", rom->sha256);
    det_note("rom-bytes", rom->bytes, rom->bytes ? rom->size : 0);
}

/* Identifies bytes, which the result owns, and frees them. */
static void expect_identity(const InstGame *as, uint8_t *bytes, size_t size, InstRomClass want,
                            const char *phrase) {
    InstRom rom;
    memset(&rom, det_fill(), sizeof rom);
    det_poison_stack();
    CHECK(inst_rom_identify(&rom, as, bytes, size) == want && rom.kind == want);
    CHECK(!phrase || strstr(rom.message, phrase) != NULL);
    note_rom(&rom);
    inst_rom_free(&rom);
    CHECK(rom.bytes == NULL && rom.size == 0);
}

static void orders(void) {
    static const InstOrder all[] = {INST_ORDER_Z64, INST_ORDER_V64, INST_ORDER_LE};
    static const char *const names[] = {"z64", "v64", INST_ROM_NAME_LE};
    for (size_t i = 0; i < 3; ++i) {
        CHECK(strcmp(inst_order_name(all[i]), names[i]) == 0);
        uint8_t *bytes = copy_of(good, SIZE, all[i]);
        InstRom rom;
        memset(&rom, det_fill(), sizeof rom);
        CHECK(inst_rom_identify(&rom, &game, bytes, SIZE) == INST_ROM_SUPPORTED);
        CHECK(rom.order == all[i] && rom.dump == &dumps[0] && rom.size == SIZE);
        CHECK(memcmp(rom.bytes, good, SIZE) == 0 && strcmp(rom.sha256, good_sha256) == 0);
        note_rom(&rom);
        inst_rom_free(&rom);
    }
    uint8_t small[68] = {0};
    InstOrder order;
    CHECK(inst_normalise(NULL, SIZE, &order) == -1);
    reorder(small, good, 64, INST_ORDER_Z64);
    CHECK(inst_normalise(small, 63, &order) == -1);
    CHECK(inst_normalise(small, 64, &order) == 0 && order == INST_ORDER_Z64);
    reorder(small, good, 66, INST_ORDER_V64);
    CHECK(inst_normalise(small, 65, &order) == -2);
    reorder(small, good, 68, INST_ORDER_LE);
    CHECK(inst_normalise(small, 66, &order) == -2);
    memset(small, 0x11, sizeof small);
    CHECK(inst_normalise(small, sizeof small, &order) == -1);
    inst_rom_free(NULL);
}

static void identities(void) {
    expect_identity(&game, copy_of(later, SIZE, INST_ORDER_LE), SIZE, INST_ROM_UNSUPPORTED,
                    "currently supports only");
    InstDump only_later = dumps[1];
    InstGame nothing_runs = game;
    nothing_runs.dumps = &only_later;
    nothing_runs.dump_count = 1;
    expect_identity(&nothing_runs, copy_of(later, SIZE, INST_ORDER_Z64), SIZE, INST_ROM_UNSUPPORTED,
                    "cannot run it yet");

    uint8_t *flipped = copy_of(good, SIZE, INST_ORDER_Z64);
    flipped[SIZE - 1] ^= 1u;
    expect_identity(&game, flipped, SIZE, INST_ROM_BAD_DUMP, "It may be a bad dump");
    expect_identity(&game, copy_of(good, SIZE / 2, INST_ORDER_V64), SIZE / 2, INST_ROM_BAD_DUMP,
                    "truncated");
    uint8_t *other = copy_of(good, SIZE, INST_ORDER_Z64);
    memcpy(other + 0x3B, (const uint8_t[4]){'N', 'Q', 'Q', 'E'}, 4);
    expect_identity(&game, other, SIZE, INST_ROM_OTHER_GAME, "SYNTHETIC TEST CART");

    uint8_t *noise = det_poisoned(SIZE);
    memset(noise, 0x33, SIZE);
    expect_identity(&game, noise, SIZE, INST_ROM_NOT_ROM, "not a Nintendo 64 ROM");
    expect_identity(&game, copy_of(good, SIZE - 1, INST_ORDER_V64), SIZE - 1, INST_ROM_NOT_ROM,
                    "size does not fit");
    expect_identity(&game, NULL, 0, INST_ROM_NOT_ROM, "not a Nintendo 64 ROM");
    static const char *const archives[] = {"PK\3\4", "PK\5\6", "7z\xBC\xAF", "Rar!"};
    for (size_t i = 0; i < 4; ++i) {
        uint8_t *bytes = det_poisoned(64);
        memset(bytes, 0, 64);
        memcpy(bytes, archives[i], 4);
        expect_identity(&game, bytes, 64, INST_ROM_ARCHIVE, "compressed archive");
    }

    CHECK(inst_dump_by_id(&game, "syn-later") == &dumps[1] &&
          inst_dump_by_id(&game, "none") == NULL);
    CHECK(inst_dump_by_sha256(&game, good_sha256) == &dumps[0]);
    CHECK(inst_dump_by_sha256(&game, later_sha1) == NULL);
    CHECK(inst_dump_by_id(NULL, "syn-ok") == NULL && inst_dump_by_sha256(&game, NULL) == NULL);
}

static void expect_load(const char *path, InstRomClass want, const char *phrase) {
    InstRom rom;
    memset(&rom, det_fill(), sizeof rom);
    det_poison_stack();
    CHECK(inst_rom_load(&rom, &game, path) == want);
    CHECK(!phrase || strstr(rom.message, phrase) != NULL);
    CHECK(want != INST_ROM_SUPPORTED || memcmp(rom.bytes, good, SIZE) == 0);
    note_rom(&rom);
    inst_rom_free(&rom);
}

typedef struct {
    const char *name;
    const uint8_t *data;
    size_t size;
} Member;

static const char *zip_of(const char *leaf, const Member *members, size_t count) {
    const char *path = det_path(leaf);
    InstZipWriter *writer = inst_zip_writer_create(path, NULL, 0);
    CHECK(writer != NULL);
    for (size_t i = 0; i < count; ++i)
        CHECK(inst_zip_writer_add(writer, members[i].name, members[i].data, members[i].size) == 0);
    CHECK(inst_zip_writer_finish(writer, NULL, 0) == 0);
    return path;
}

static void files(void) {
    static const char *const leaves[] = {"cart.z64", "cart.v64", ("cart" INST_ROM_EXT_LE)};
    static uint8_t swapped[SIZE];
    for (size_t i = 0; i < 3; ++i) {
        reorder(swapped, good, SIZE, (InstOrder)i);
        det_write_file(det_path(leaves[i]), swapped, SIZE);
        expect_load(det_path(leaves[i]), INST_ROM_SUPPORTED, NULL);
    }
    reorder(swapped, good, SIZE, INST_ORDER_V64);
    const Member one[] = {{"__MACOSX/._cart", (const uint8_t *)"x", 1},
                          {"cart.v64", swapped, SIZE}};
    expect_load(zip_of("one.zip", one, 2), INST_ROM_SUPPORTED, NULL);
    const Member two[] = {{"a.z64", good, SIZE}, {"b.z64", later, SIZE}};
    expect_load(zip_of("two.zip", two, 2), INST_ROM_ARCHIVE, "holds 2 files");
    expect_load(zip_of("none.zip", NULL, 0), INST_ROM_ARCHIVE, "holds no files");
    const Member nested[] = {{"inner.zip", (const uint8_t *)"PK\3\4rest", 8}};
    expect_load(zip_of("nested.zip", nested, 1), INST_ROM_ARCHIVE, "another archive");
    det_write_file(det_path("damaged.zip"), "PK\3\4 and nothing else that a zip needs", 39);
    expect_load(det_path("damaged.zip"), INST_ROM_ARCHIVE, "damaged zip archive");

    det_write_file(det_path("short.z64"), good, SIZE / 2);
    expect_load(det_path("short.z64"), INST_ROM_BAD_DUMP, "Unknown ROM short.z64.");
    det_write_file(det_path("empty.z64"), NULL, 0);
    expect_load(det_path("empty.z64"), INST_ROM_NOT_ROM, "Unknown ROM empty.z64.");
    expect_load(det_path("absent.z64"), INST_ROM_IO, "Could not read");
    CHECK(mkdir(det_path("folder"), 0755) == 0);
    expect_load(det_path("folder"), INST_ROM_IO, "regular file");
    /* a sparse file one byte past the limit is refused before it is read */
    det_write_file(det_path("huge.z64"), NULL, 0);
    CHECK(truncate(det_path("huge.z64"), (off_t)INST_ROM_LIMIT + 1) == 0);
    expect_load(det_path("huge.z64"), INST_ROM_TOO_LARGE, "too large");
}

void det_rom_area(void) {
    synthetic(good, "NZZE", 1);
    synthetic(later, "NZZP", 0);
    inst_sha1(good, SIZE, good_sha1);
    inst_sha1(later, SIZE, later_sha1);
    Com_SHA256(good, SIZE, good_sha256);
    Com_SHA256(later, SIZE, later_sha256);
    dumps[0] = (InstDump){"syn-ok", "Synthetic One", "NZZE", 1, good_sha256, good_sha1, SIZE, true};
    dumps[1] =
        (InstDump){"syn-later", "Synthetic Two", "NZZP", 0, later_sha256, later_sha1, SIZE, false};
    game = (InstGame){.game = "syn",
                      .game_id = "syn",
                      .title = "Synthetic Game",
                      .product = "Synthetic Port",
                      .dumps = dumps,
                      .dump_count = 2};
    orders();
    identities();
    files();
}

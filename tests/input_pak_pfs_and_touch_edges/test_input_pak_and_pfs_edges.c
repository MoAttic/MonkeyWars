/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile Controller Pak files and file system data: wrong sizes, broken id and index
 * blocks, looping and stray page chains, a full card, awkward note names and reads and writes
 * outside a note.
 */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_cpak.h"
#include "in_players.h"
#include "in_pak.h"
#include "in_pak_seed.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "in_test_support.h"

enum { CO = 0x3531, DATA_PAGES = IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE };

static const uint32_t GAME = 0x4E525745u;

/**
 * Puts bytes in the card file and loads them into the first slot.
 * @param bytes The file content.
 * @param size Number of bytes.
 * @return The status of the reload.
 */
static int load(const void *bytes, size_t size) {
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, "edge.mpk", bytes, size) == MOTECH_OK);
    return IN_PakReload(0);
}

/**
 * Loads a card image into the first slot and initialises its file system.
 * @param image IN_CPAK_BYTES bytes.
 * @return The PFS status.
 */
static int32_t mount(const uint8_t *image) {
    TEST_CHECK(load(image, IN_CPAK_BYTES) == (IN_CpakOk(image) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND));
    return IN_PfsInit(0);
}

/**
 * Sets one entry of the live index table without sealing it.
 * @param page Entry number.
 * @param value Link value.
 */
static void link_page(unsigned page, unsigned value) {
    uint8_t *entry = IN_PakImage(0) + IN_CPAK_PAGE + (size_t)page * 2;
    entry[0] = (uint8_t)(value >> 8u);
    entry[1] = (uint8_t)value;
}

/**
 * Counts the free pages the file system reports.
 * @return The number of free pages.
 */
static int free_pages(void) {
    int32_t bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(0, &bytes) == 0 && bytes % (int32_t)IN_CPAK_PAGE == 0);
    return bytes / (int32_t)IN_CPAK_PAGE;
}

/**
 * Files of a wrong size leave the slot empty and stay as they were. A DexDrive container needs its
 * size and its magic.
 */
static void wrong_sizes_are_refused(void) {
    static uint8_t bytes[IN_CPAK_DEX_BYTES + 2];
    static const size_t sizes[] = {0,
                                   1,
                                   IN_CPAK_BYTES - 1,
                                   IN_CPAK_BYTES + 1,
                                   IN_CPAK_DEX_BYTES - 1,
                                   IN_CPAK_DEX_BYTES + 1,
                                   IN_CPAK_DEX_BYTES + 2};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        TEST_CHECK(load(bytes, sizes[i]) == MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(!IN_PakPresent(0) && !IN_PakImage(0) && IN_PfsInit(0) == PFS_ERR_NOPACK);
        TEST_CHECK(IN_PakCommit(0, 0, 32) == MOTECH_ERR_NOT_FOUND && IN_PakFlush(1) == MOTECH_OK);
        size_t size = SIZE_MAX;
        TEST_CHECK(InTest_File("edge.mpk", &size) && size == sizes[i]);
    }
    /* The size fits, the magic does not. */
    TEST_CHECK(load(bytes, IN_CPAK_DEX_BYTES) == MOTECH_ERR_NOT_FOUND);
    memcpy(bytes, IN_CPAK_DEX_MAGIC, sizeof IN_CPAK_DEX_MAGIC);
    IN_CpakFormat(bytes + IN_CPAK_DEX_HEADER);
    TEST_CHECK(load(bytes, IN_CPAK_DEX_BYTES) == MOTECH_OK && IN_PfsInit(0) == 0);
}

/**
 * Broken id and index blocks are named, one good id block is enough and the index copy repairs the
 * index.
 */
static void broken_blocks_are_named(void) {
    static uint8_t image[IN_CPAK_BYTES];
    TEST_CHECK(load(image, sizeof image) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_PfsStatus(0) == 0 && IN_PfsCheckId(0) == PFS_ERR_ID_FATAL &&
               IN_PfsInit(0) == PFS_ERR_ID_FATAL);
    TEST_CHECK(!IN_CpakIdOk(nullptr) && !IN_CpakIdOk(image));

    IN_CpakFormat(image);
    image[0x20] ^= 1u;
    image[0x60] ^= 1u;
    image[0x80] ^= 1u;
    TEST_CHECK(mount(image) == 0 && IN_PfsCheckId(0) == 0);
    image[0xC0] ^= 1u;
    TEST_CHECK(mount(image) == PFS_ERR_ID_FATAL);

    IN_CpakFormat(image);
    image[IN_CPAK_PAGE + 1] ^= 1u;
    TEST_CHECK(mount(image) == 0 && free_pages() == DATA_PAGES);
    TEST_CHECK(!memcmp(IN_PakImage(0) + IN_CPAK_PAGE, IN_PakImage(0) + (size_t)2 * IN_CPAK_PAGE,
                       IN_CPAK_PAGE));
    TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
    size_t size = 0;
    const uint8_t *file = InTest_File("edge.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES &&
               file[IN_CPAK_PAGE + 1] == file[2 * IN_CPAK_PAGE + 1]);

    image[2 * IN_CPAK_PAGE + 1] ^= 1u;
    TEST_CHECK(mount(image) == PFS_ERR_INCONSISTENT);
}

/**
 * Block numbers, commit ranges, players and file system pointers outside their ranges are refused.
 */
static void ranges_are_refused(void) {
    uint8_t block[32] = {0};
    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    TEST_CHECK(mount(image) == 0);
    TEST_CHECK(IN_PakRead(0, IN_PAK_BLOCKS - 1, block) == MOTECH_OK);
    TEST_CHECK(IN_PakRead(0, IN_PAK_BLOCKS, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakRead(0, UINT32_MAX, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakWrite(0, UINT32_MAX, block) == MOTECH_ERR_INVALID &&
               IN_PakWrite(0, 0, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakRead(INT_MIN, 0, block) == MOTECH_ERR_INVALID &&
               IN_PakWrite(INT_MAX, 0, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakReload(-1) == MOTECH_ERR_INVALID && IN_PakReload(IN_PAK_SLOTS) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, IN_CPAK_BYTES, 0) == MOTECH_OK);
    TEST_CHECK(IN_PakCommit(0, IN_CPAK_BYTES, 1) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, IN_CPAK_BYTES + 1, 0) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, UINT32_MAX, 2) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, 2, UINT32_MAX) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PfsStatus(-1) == PFS_ERR_NOPACK && IN_PfsStatus(IN_PLAYERS) == PFS_ERR_NOPACK);
    TEST_CHECK(IN_PfsFreeBytes(3, &(int32_t){0}) == PFS_ERR_INVALID); /* never initialised */
    TEST_CHECK(IN_PfsFreeBytes(0, nullptr) == PFS_ERR_INVALID);
    IN_PfsState state;
    TEST_CHECK(IN_PfsFileState(0, -1, &state) == PFS_ERR_INVALID &&
               IN_PfsFileState(0, 16, &state) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFileState(0, 0, &state) == PFS_ERR_INVALID); /* an empty note */
    TEST_CHECK(IN_PfsFindFile(0, CO, GAME, nullptr, nullptr, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsMotor(-1, 1) == PFS_ERR_INVALID && IN_PfsMotor(IN_PLAYERS, 0) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsMotorProbe(-1) == PFS_ERR_NOPACK && IN_PfsMotor(0, 1) == PFS_ERR_CONTRFAIL);
}

/**
 * Duplicate, empty, missing and unterminated names, and reads and writes that leave a note.
 */
static void names_and_offsets(void) {
    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    TEST_CHECK(mount(image) == 0);
    const uint8_t zero_name[16] = {0};
    const uint8_t zero_ext[4] = {0};
    uint8_t full_name[16];
    memset(full_name, 0xFF, sizeof full_name);
    int32_t empty = -1;
    int32_t full = -1;
    int32_t other = -1;
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, nullptr, nullptr, 32, &empty) == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, zero_name, zero_ext, 32, &other) == PFS_ERR_EXIST);
    TEST_CHECK(IN_PfsFindFile(0, CO, GAME, zero_name, zero_ext, &other) == 0 && other == empty);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, full_name, nullptr, 288, &full) == 0 &&
               full != empty);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, full_name, nullptr, 32, &other) == PFS_ERR_EXIST);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, full_name, (const uint8_t *)"A\0\0", 32, &other) ==
                   0 &&
               other != full);
    IN_PfsState state;
    TEST_CHECK(IN_PfsFileState(0, full, &state) == 0 && state.file_size == 2 * IN_CPAK_PAGE);
    TEST_CHECK(!memcmp(state.game_name, full_name, 16) && state.game_code == GAME &&
               state.company_code == CO);
    TEST_CHECK(IN_PfsDeleteFile(0, CO, GAME + 1, full_name, nullptr) == PFS_ERR_INVALID);

    static const int bad_sizes[] = {INT_MIN, -32, 0, 1, 31, 33};
    for (size_t i = 0; i < sizeof bad_sizes / sizeof *bad_sizes; ++i)
        TEST_CHECK(IN_PfsAllocateFile(0, CO, 1, nullptr, nullptr, bad_sizes[i], &other) ==
                   PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, 1, nullptr, nullptr, 32, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, 1, nullptr, nullptr, INT_MAX - 31, &other) ==
               PFS_ERR_DATA_FULL);

    uint8_t data[64] = {0};
    const int last = 2 * (int)IN_CPAK_PAGE - 32;
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 1, last, 32, data) == 0);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, last, 64, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 1, last + 32, 32, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, INT_MAX - 31, INT_MAX - 31, data) ==
               PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, -32, 32, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, 16, 32, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, 0, 0, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, 0, -32, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, 0, 16, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, full, 0, 0, 32, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, INT32_MIN, 0, 0, 32, data) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, 15, 0, 0, 32, data) == PFS_ERR_INVALID);
}

/**
 * A chain that loops or leaves the data area is damage for every reader, and the note can still be
 * deleted.
 */
static void damaged_chains(void) {
    static uint8_t image[IN_CPAK_BYTES];
    const unsigned first = IN_CPAK_FIRST_DATA_PAGE;
    static const unsigned stray[] = {0, 4, IN_CPAK_PAGES, 0x0105, 0xFFFF, IN_CPAK_INDEX_FREE};
    const unsigned loops[] = {first, first + 1};
    const size_t strays = sizeof stray / sizeof *stray;
    for (size_t i = 0; i < strays + 2; ++i) {
        IN_CpakFormat(image);
        TEST_CHECK(mount(image) == 0);
        int32_t note = -1;
        uint8_t data[32] = {0};
        TEST_CHECK(
            IN_PfsAllocateFile(0, CO, GAME, nullptr, nullptr, 3 * (int)IN_CPAK_PAGE, &note) == 0);
        link_page(first + 1, i < strays ? stray[i] : loops[i - strays]);
        IN_PfsState state;
        TEST_CHECK(IN_PfsFileState(0, note, &state) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(0, note, 0, 0, 32, data) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(0, note, 1, 0, 32, data) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsDeleteFile(0, CO, GAME, nullptr, nullptr) == 0);
        TEST_CHECK(IN_PfsFileState(0, note, &state) == PFS_ERR_INVALID);
    }
}

/**
 * The directory holds sixteen notes and the card 123 pages. A freed card takes one note of every
 * page, and a new note starts zeroed.
 */
static void exhaustion(void) {
    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    TEST_CHECK(mount(image) == 0);
    int32_t note = -1;
    for (uint32_t i = 0; i < IN_CPAK_NOTES; ++i)
        TEST_CHECK(IN_PfsAllocateFile(0, CO, i, nullptr, nullptr, (int)IN_CPAK_PAGE, &note) == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, IN_CPAK_NOTES, nullptr, nullptr, 32, &note) ==
               PFS_ERR_DIR_FULL);
    for (uint32_t i = 0; i < IN_CPAK_NOTES; ++i)
        TEST_CHECK(IN_PfsDeleteFile(0, CO, i, nullptr, nullptr) == 0);
    TEST_CHECK(free_pages() == DATA_PAGES);
    const int all = DATA_PAGES * (int)IN_CPAK_PAGE;
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, nullptr, nullptr, all + 32, &note) ==
               PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, nullptr, nullptr, all, &note) == 0 &&
               free_pages() == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, 1, nullptr, nullptr, 32, &note) == PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsFindFile(0, CO, 1, nullptr, nullptr, &note) ==
               PFS_ERR_INVALID); /* the refusal made no note */
    TEST_CHECK(IN_PfsFindFile(0, CO, GAME, nullptr, nullptr, &note) == 0);
    uint8_t data[32];
    memset(data, 0x5A, sizeof data);
    TEST_CHECK(IN_PfsReadWriteFile(0, note, 1, all - 32, 32, data) == 0);
    TEST_CHECK(IN_PfsDeleteFile(0, CO, GAME, nullptr, nullptr) == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, CO, GAME, nullptr, nullptr, all, &note) == 0);
    TEST_CHECK(IN_PfsReadWriteFile(0, note, 0, all - 32, 32, data) == 0 && data[0] == 0 &&
               data[31] == 0);
}

/**
 * A path the slot cannot hold leaves the slot empty.
 */
static void long_path_is_refused(void) {
    char path[600];
    memset(path, 'p', sizeof path - 1);
    path[sizeof path - 1] = '\0';
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(motech_cvar_set(cvars, "in_pak2", path) == MOTECH_OK);
    TEST_CHECK(!IN_PakPresent(1) && !IN_PakPresent(1) && IN_PakImage(1) == nullptr);
}

/**
 * The seeded card is the same for the same seed, and a note payload with one wrong bit is refused
 * untouched.
 */
static void seeded_card_and_checksums(void) {
    static uint8_t image[IN_CPAK_BYTES];
    static uint8_t again[IN_CPAK_BYTES];
    IN_PakSeedCard(nullptr, 1);
    IN_PakSeedCard(image, 7);
    IN_PakSeedCard(again, 7);
    TEST_CHECK(!memcmp(image, again, sizeof image) && mount(image) == 0);
    IN_PfsState state;
    TEST_CHECK(IN_PfsFileState(0, 0, &state) == 0 && state.file_size >= IN_PAKFMT_PLAYER_BYTES);

    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    uint8_t copy[IN_PAKFMT_PLAYER_BYTES];
    const uint8_t *note = image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE;
    static const size_t flips[] = {0, IN_PAKFMT_PLAYER_CRC_BYTES - 1, 0x644, 0x647};
    for (size_t i = 0; i < sizeof flips / sizeof *flips; ++i) {
        memcpy(packet, note, sizeof packet);
        packet[flips[i]] ^= 0x80u;
        memcpy(copy, packet, sizeof copy);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD &&
                   !memcmp(packet, copy, sizeof packet));
    }
    memcpy(packet, note, sizeof packet);
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);

    uint8_t record[IN_PAKFMT_CONTROL_BYTES] = {1, 2, 3, 4};
    in_pakfmt_control_encode(record);
    record[19] ^= 1u;
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD);
    record[19] ^= 1u;
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_CART && record[0] == 1 &&
               record[3] == 4);
    TEST_CHECK(in_pakfmt_players_decode(nullptr) == IN_PAKFMT_BAD &&
               in_pakfmt_control_decode(nullptr) == IN_PAKFMT_BAD);
}

/**
 * Runs the tests.
 * @return Zero when every check held.
 */
int main(void) {
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine != nullptr);
    TEST_CHECK(IN_PakInit(nullptr, motech_engine_fs(engine)) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(motech_engine_cvars(engine), nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(motech_engine_cvars(engine), motech_engine_fs(engine)) == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(engine), "in_pak1", "edge.mpk") == MOTECH_OK);
    wrong_sizes_are_refused();
    broken_blocks_are_named();
    ranges_are_refused();
    names_and_offsets();
    damaged_chains();
    exhaustion();
    long_path_is_refused();
    seeded_card_and_checksums();
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    InTest_Destroy();
    puts("input_pak_and_pfs_edges ok");
    return 0;
}

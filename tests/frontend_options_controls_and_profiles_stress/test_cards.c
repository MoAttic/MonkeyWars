/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile Controller Pak bytes against the note payload codec, the card store and the note
 * file system.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_cpak.h"
#include "in_pak.h"
#include "in_pak_seed.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "in_test_support.h"
#include "../test_text.h"

static const int hostile[] = {INT_MIN, INT_MIN + 1, -1000000, -33, -32, -1, INT_MAX - 31, INT_MAX};
enum { HOSTILE = sizeof hostile / sizeof hostile[0] };

enum { NOTE_AT = 3 * IN_CPAK_PAGE };

/**
 * A fixed pseudo random sequence, the same card every run.
 * @param state The running value.
 * @return The next byte.
 */
static uint8_t noise(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return (uint8_t)(*state >> 24u);
}

/**
 * Writes a file into the memory file system.
 * @param path File name.
 * @param bytes Content.
 * @param size Number of bytes.
 */
static void put_file(const char *path, const void *bytes, size_t size) {
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, path, bytes, size) == MOTECH_OK);
}

/**
 * Drops a file, since the memory file system holds only a few.
 * @param path File name.
 */
static void drop_file(const char *path) {
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->remove_all(fs->self, path) == MOTECH_OK);
}

/**
 * Puts a card file in the first slot.
 * @param path File name, empty for none.
 */
static void insert(const char *path) {
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "in_pak1", path) == MOTECH_OK);
}

/**
 * Player and controller payloads with extreme field values round trip, and one flipped bit anywhere
 * under the checksum is a damaged note whose bytes stay as they were.
 */
static void payloads_round_trip_and_reject_damage(void) {
    static const int32_t fields[] = {INT32_MIN, -1, 0, INT32_MAX};
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    uint8_t host[IN_PAKFMT_PLAYER_BYTES];
    for (size_t f = 0; f < sizeof fields / sizeof fields[0]; ++f) {
        for (size_t i = 0; i < sizeof packet; i += 4)
            memcpy(packet + i, &fields[f], 4);
        memcpy(host, packet, sizeof host);
        in_pakfmt_players_encode(packet);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
        TEST_CHECK(!memcmp(packet, host, IN_PAKFMT_PLAYER_CRC_BYTES + 4));
    }
    in_pakfmt_players_encode(packet);
    for (size_t at = 0; at < IN_PAKFMT_PLAYER_CRC_BYTES; at += 7) {
        packet[at] ^= (uint8_t)(1u << (at % 8u));
        memcpy(host, packet, sizeof host);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD &&
                   !memcmp(packet, host, sizeof host));
        packet[at] ^= (uint8_t)(1u << (at % 8u));
    }
    TEST_CHECK(in_pakfmt_players_decode(nullptr) == IN_PAKFMT_BAD &&
               in_pakfmt_control_decode(nullptr) == IN_PAKFMT_BAD);

    uint8_t record[IN_PAKFMT_CONTROL_BYTES];
    memset(record, 0xFF, sizeof record);
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD && record[0] == 0xFF);
    in_pakfmt_control_encode(record);
    for (size_t at = 0; at < sizeof record; ++at) {
        record[at] ^= 0x80u;
        TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD);
        record[at] ^= 0x80u;
    }
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_CART && record[0] == 0xFF &&
               record[19] == 0xFF);
}

/**
 * Blank, saturated and noisy id blocks are refused.
 */
static void id_blocks_refuse_noise(void) {
    uint8_t block[32];
    memset(block, 0, sizeof block);
    TEST_CHECK(!IN_CpakIdOk(block) && !IN_CpakIdOk(nullptr));
    memset(block, 0xFF, sizeof block);
    TEST_CHECK(!IN_CpakIdOk(block));
    uint32_t state = 37;
    for (int round = 0; round < 2000; ++round) {
        for (size_t i = 0; i < sizeof block; ++i)
            block[i] = noise(&state);
        TEST_CHECK(!IN_CpakIdOk(block));
    }
}

/**
 * Files of the wrong length or a DexDrive file that lost its magic leave the slot empty and stay as
 * they are.
 */
static void wrong_sized_files_leave_the_slot_empty(void) {
    static uint8_t bytes[IN_CPAK_DEX_BYTES + 64];
    static const size_t sizes[] = {0,
                                   1,
                                   IN_CPAK_DEX_MAGIC_BYTES,
                                   IN_CPAK_BYTES - 1,
                                   IN_CPAK_BYTES + 1,
                                   IN_CPAK_DEX_BYTES - 1,
                                   IN_CPAK_DEX_BYTES + 1,
                                   IN_CPAK_DEX_BYTES + 64};
    uint8_t block[32];
    memcpy(bytes, IN_CPAK_DEX_MAGIC, sizeof IN_CPAK_DEX_MAGIC);
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        char path[32];
        Test_Text(path, sizeof path, "short%zu.mpk", i);
        put_file(path, bytes, sizes[i]);
        insert(path);
        TEST_CHECK(!IN_PakPresent(0) && !IN_PakImage(0) &&
                   IN_PakRead(0, 0, block) == MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(IN_PakReload(0) == MOTECH_ERR_NOT_FOUND &&
                   IN_PakCommit(0, 0, 32) == MOTECH_ERR_NOT_FOUND);
        size_t size = 0;
        TEST_CHECK(InTest_File(path, &size) && size == sizes[i]);
        drop_file(path);
    }
    bytes[0] = '9';
    put_file("magic.n64", bytes, IN_CPAK_DEX_BYTES);
    insert("magic.n64");
    TEST_CHECK(!IN_PakPresent(0));
    drop_file("magic.n64");

    static char overlong[700];
    memset(overlong, 'p', sizeof overlong - 1);
    insert(overlong);
    TEST_CHECK(!IN_PakPresent(0) && IN_PfsStatus(0) == PFS_ERR_NOPACK);
    for (int i = 0; i < HOSTILE; ++i) {
        TEST_CHECK(!IN_PakPresent(hostile[i]) && IN_PakReload(hostile[i]) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_PakRead(hostile[i], 0, block) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_PakRead(0, (uint32_t)hostile[i] | (uint32_t)IN_PAK_BLOCKS, block) ==
                   MOTECH_ERR_INVALID);
        TEST_CHECK(IN_PakWrite(0, UINT32_MAX, block) == MOTECH_ERR_INVALID);
    }
}

/**
 * A changed card saves after thirty quiet flushes whatever rate the flushes come at, and a commit
 * outside the card is refused.
 */
static void flush_waits_for_quiet_at_any_rate(void) {
    static const int rates[] = {1, 37, 984};
    insert("quiet.mpk");
    TEST_CHECK(IN_PakPresent(0));
    TEST_CHECK(IN_PakCommit(0, IN_CPAK_BYTES + 1u, 0) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, 1, UINT32_MAX) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(0, UINT32_MAX, 1) == MOTECH_ERR_INVALID);
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        uint8_t block[32];
        memset(block, (int)r + 1, sizeof block);
        TEST_CHECK(IN_PakWrite(0, 512, block) == MOTECH_OK);
        int saved_at = 0;
        for (int tick = 1; tick <= rates[r] + 60 && !saved_at; ++tick) {
            TEST_CHECK(IN_PakFlush(0) == MOTECH_OK);
            size_t size = 0;
            const uint8_t *file = InTest_File("quiet.mpk", &size);
            if (!memcmp(file + (size_t)512 * 32, block, 32))
                saved_at = tick;
        }
        TEST_CHECK(saved_at == 30);
    }
}

/**
 * Exercises every call of the note file system on whatever card is in the slot.
 */
static void walk_the_card(void) {
    static uint8_t buffer[IN_CPAK_BYTES];
    for (int note = 0; note < (int)IN_CPAK_NOTES; ++note) {
        IN_PfsState state;
        if (IN_PfsFileState(0, note, &state) != 0)
            continue;
        TEST_CHECK(state.file_size > 0 &&
                   state.file_size <= (IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE) * IN_CPAK_PAGE);
        TEST_CHECK(state.file_size % IN_CPAK_PAGE == 0);
        TEST_CHECK(IN_PfsReadWriteFile(0, note, 0, 0, (int)state.file_size, buffer) == 0);
        TEST_CHECK(IN_PfsReadWriteFile(0, note, 0, (int)state.file_size, 32, buffer) ==
                   PFS_ERR_INVALID);
    }
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(0, &free_bytes) == 0);
    TEST_CHECK(free_bytes >= 0 &&
               free_bytes <= (int32_t)((IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE) * IN_CPAK_PAGE));
}

/**
 * Noise in the note table and in a sealed index table, loops and links out of the data area
 * included, never takes a file walk off the card.
 */
static void noisy_tables_stay_on_the_card(void) {
    insert("noise.mpk");
    TEST_CHECK(IN_PfsInit(0) == 0);
    uint8_t *image = IN_PakImage(0);
    uint32_t state = 984;
    for (int round = 0; round < 300; ++round) {
        for (size_t page = IN_CPAK_FIRST_DATA_PAGE; page < IN_CPAK_PAGES; ++page) {
            image[IN_CPAK_PAGE + page * 2] = 0;
            image[IN_CPAK_PAGE + page * 2 + 1] = (uint8_t)(noise(&state) % (round % 2 ? 128 : 8));
        }
        IN_CpakIndexSeal(image);
        for (size_t i = 0; i < (size_t)IN_CPAK_NOTES * IN_CPAK_NOTE_BYTES; ++i)
            image[NOTE_AT + i] = noise(&state);
        for (size_t note = 0; note < IN_CPAK_NOTES; ++note) {
            image[NOTE_AT + note * IN_CPAK_NOTE_BYTES + 6] = 0;
            image[NOTE_AT + note * IN_CPAK_NOTE_BYTES + 7] = noise(&state);
        }
        TEST_CHECK(IN_PfsInit(0) == 0);
        walk_the_card();
        const uint8_t *note = image + NOTE_AT;
        const uint32_t game = ((uint32_t)note[0] << 24u) | ((uint32_t)note[1] << 16u) |
                              ((uint32_t)note[2] << 8u) | note[3];
        const uint16_t company = (uint16_t)(((uint32_t)note[4] << 8u) | note[5]);
        (void)IN_PfsDeleteFile(0, company, game, note + 0x10, note + 0xC);
        walk_the_card();
    }
}

/**
 * A card with a damaged index repairs from the copy, and refuses when both are damaged or every id
 * block is.
 */
static void damaged_system_areas(void) {
    insert("system.mpk");
    TEST_CHECK(IN_PfsInit(0) == 0);
    uint8_t *image = IN_PakImage(0);
    const size_t first = IN_CPAK_PAGE;
    const size_t copy = (size_t)2 * IN_CPAK_PAGE;
    image[first + 1] ^= 0x55u;
    TEST_CHECK(IN_PfsInit(0) == 0);
    TEST_CHECK(!memcmp(image + first, image + copy, IN_CPAK_PAGE));
    image[first + 1] ^= 0x55u;
    image[copy + 1] ^= 0x55u;
    TEST_CHECK(IN_PfsInit(0) == PFS_ERR_INCONSISTENT);
    memset(image, 0, IN_CPAK_PAGE);
    TEST_CHECK(IN_PfsInit(0) == PFS_ERR_ID_FATAL && IN_PfsCheckId(0) == PFS_ERR_ID_FATAL);
}

/**
 * Hostile note numbers, offsets, sizes and null pointers are refused, and a full card and a full
 * directory say so.
 */
static void note_arguments_are_bounded(void) {
    insert("bounds.mpk");
    TEST_CHECK(IN_PfsInit(0) == 0);
    const uint8_t name[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                              '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    const uint8_t ext[4] = {'W', 'X', 'Y', 'Z'};
    static uint8_t data[64];
    int32_t file = -1;
    TEST_CHECK(IN_PfsAllocateFile(0, UINT16_MAX, UINT32_MAX, name, ext, 256, &file) == 0 &&
               file == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, UINT16_MAX, UINT32_MAX, name, ext, 256, &file) ==
               PFS_ERR_EXIST);
    for (int i = 0; i < HOSTILE; ++i) {
        const int value = hostile[i];
        IN_PfsState state;
        TEST_CHECK(IN_PfsFileState(0, value, &state) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(0, value, 0, 0, 32, data) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(0, file, 1, value, 32, data) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(0, file, 1, 0, value, data) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(0, file, 1, value, value, data) == PFS_ERR_INVALID);
        if (value <= 0 || value % 32)
            TEST_CHECK(IN_PfsAllocateFile(0, 1, 1, name, ext, value, &file) == PFS_ERR_INVALID);
        else
            TEST_CHECK(IN_PfsAllocateFile(0, 1, 1, name, ext, value, &file) == PFS_ERR_DATA_FULL);
    }
    TEST_CHECK(IN_PfsFileState(0, 0, nullptr) == PFS_ERR_INVALID &&
               IN_PfsFreeBytes(0, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFindFile(0, 1, 1, nullptr, nullptr, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 0, 32, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(0, 1, 1, name, ext, 32, nullptr) == PFS_ERR_INVALID);

    for (uint32_t game = 1; game < IN_CPAK_NOTES; ++game)
        TEST_CHECK(IN_PfsAllocateFile(0, 1, game, nullptr, nullptr, 32, &file) == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, 1, 500, nullptr, nullptr, 32, &file) == PFS_ERR_DIR_FULL);
    TEST_CHECK(IN_PfsFindFile(0, 1, 15, nullptr, nullptr, &file) == 0 && file == 15);
    TEST_CHECK(IN_PfsMotor(-1, 1) == PFS_ERR_INVALID && IN_PfsMotor(INT_MAX, 0) == PFS_ERR_INVALID);
}

/**
 * A seeded card with any seed holds a note whose profiles decode with terminated names, and a null
 * image is ignored.
 */
static void seeded_cards_decode(void) {
    static uint8_t image[IN_CPAK_BYTES];
    static const uint32_t seeds[] = {1, 37, 984, UINT32_MAX};
    IN_PakSeedCard(nullptr, 1);
    for (size_t s = 0; s < sizeof seeds / sizeof seeds[0]; ++s) {
        IN_PakSeedCard(image, seeds[s]);
        TEST_CHECK(IN_CpakIdOk(image + 0x20));
        uint8_t *packet = image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE;
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
        for (size_t p = 0; p < IN_PAKFMT_PROFILES; ++p)
            TEST_CHECK(memchr(packet + p * IN_PAKFMT_PROFILE_BYTES, '\0', 8));
    }
}

/**
 * Runs the card tests.
 * @return Zero when every check held.
 */
int main(void) {
    TEST_CHECK(IN_PakInit(nullptr, motech_engine_fs(InTest_Engine())) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(motech_engine_cvars(InTest_Engine()), nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(motech_engine_cvars(InTest_Engine()),
                          motech_engine_fs(InTest_Engine())) == MOTECH_OK);
    payloads_round_trip_and_reject_damage();
    id_blocks_refuse_noise();
    wrong_sized_files_leave_the_slot_empty();
    flush_waits_for_quiet_at_any_rate();
    noisy_tables_stay_on_the_card();
    damaged_system_areas();
    note_arguments_are_bounded();
    seeded_cards_decode();
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    InTest_Destroy();
    printf("fcps cards passed\n");
    return 0;
}

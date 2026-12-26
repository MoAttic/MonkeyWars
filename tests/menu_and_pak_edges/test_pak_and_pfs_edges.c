/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak note payloads and note file system against hostile bytes: zeroed, 0xFF filled and cut short
 * buffers, every kind of bad checksum, cyclic and cross linked page chains, a full note table, odd note names and slot,
 * note and page numbers out of range.
 */
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_cpak.h"
#include "in_life.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "../test_text.h"

enum { COMPANY = 0x3031, GAME = 0x4D574B59, GUARD = 0x5A };

static const size_t data_pages = IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE;
static const size_t id_at[4] = {0x20, 0x60, 0x80, 0xC0};

/**
 * Writes a card file for a player and makes the slot load it again.
 * @param player Zero based player.
 * @param bytes File content.
 * @param size Number of bytes.
 */
static void insert_card(int player, const void *bytes, size_t size)
{
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    char path[16];
    char name[16];
    Test_Text(path, sizeof path, "edge%d.mpk", player);
    Test_Text(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(fs->write(fs->self, path, bytes, size) == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
    (void)IN_PakReload(player);
}

/**
 * Sets one entry of the index table of a card image.
 * @param image The card image.
 * @param page Page whose entry changes.
 * @param next The entry.
 */
static void set_link(uint8_t *image, size_t page, unsigned next)
{
    image[IN_CPAK_PAGE + page * 2] = (uint8_t)(next >> 8u);
    image[IN_CPAK_PAGE + page * 2 + 1] = (uint8_t)next;
}

/**
 * Names note 0 of a card image with a first page.
 * @param image The card image.
 * @param first First page.
 */
static void set_first_page(uint8_t *image, unsigned first)
{
    uint8_t *note = image + (size_t)3 * IN_CPAK_PAGE;
    note[3] = 1;
    note[6] = (uint8_t)(first >> 8u);
    note[7] = (uint8_t)first;
}

/**
 * Gives the free bytes of a slot that must answer.
 * @param player Zero based player.
 * @return The free bytes.
 */
static int32_t free_bytes(int player)
{
    int32_t bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(player, &bytes) == 0);
    return bytes;
}

/**
 * The checksum is the standard reflected CRC-32, and an empty run gives its seed back.
 */
static void crc_is_standard(void)
{
    static const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    TEST_CHECK(in_pakfmt_crc32(digits, (uint32_t)sizeof digits, 0) == 0xCBF43926u);
    TEST_CHECK(in_pakfmt_crc32(digits, 0, 7) == 7u && in_pakfmt_crc32(digits, 0, 0xFFFFFFFFu) == 0xFFFFFFFFu);
    TEST_CHECK(in_pakfmt_crc32(digits, 9, 4) != in_pakfmt_crc32(digits, 9, 7));
}

/**
 * Zeroed, 0xFF filled and cut short payloads are damaged notes and keep their bytes.
 */
static void blank_and_cut_payloads_are_refused(void)
{
    static uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    static uint8_t before[IN_PAKFMT_PLAYER_BYTES];
    static const uint8_t fills[] = {0x00, 0xFF, GUARD};
    for (size_t f = 0; f < sizeof fills; ++f) {
        memset(packet, fills[f], sizeof packet);
        memcpy(before, packet, sizeof before);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD && !memcmp(packet, before, sizeof packet));
        uint8_t record[IN_PAKFMT_CONTROL_BYTES];
        memset(record, fills[f], sizeof record);
        TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD);
        TEST_CHECK(!memcmp(record, before, sizeof record));
    }
    /* A note whose tail never reached the card reads as zeros from the cut on. */
    static const size_t cuts[] = {0, 1, 400, 1599, 1604, 1607};
    for (size_t c = 0; c < sizeof cuts / sizeof *cuts; ++c) {
        for (size_t i = 0; i < sizeof packet; ++i)
            packet[i] = (uint8_t)(i * 7u + 1u);
        in_pakfmt_players_encode(packet);
        packet[1607] |= 1u; /* a cut of the last byte must change it */
        memset(packet + cuts[c], 0, sizeof packet - cuts[c]);
        memcpy(before, packet, sizeof before);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD && !memcmp(packet, before, sizeof packet));
    }
}

/**
 * A flipped bit anywhere under the checksum or in it is caught. The chosen profile word at 0x640 lies outside the
 * checksum, as the layout says, so it converts whatever it holds.
 */
static void flipped_bits_are_caught(void)
{
    static uint8_t card[IN_PAKFMT_PLAYER_BYTES];
    static uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    static uint8_t before[IN_PAKFMT_PLAYER_BYTES];
    memset(card, 0xFF, sizeof card);
    in_pakfmt_players_encode(card);
    for (size_t i = 0; i < sizeof card; i += i < IN_PAKFMT_PLAYER_CRC_BYTES - 16 ? 37 : 1) {
        if (i >= IN_PAKFMT_PLAYER_CRC_BYTES && i < IN_PAKFMT_PLAYER_CRC_BYTES + 4)
            continue;
        memcpy(packet, card, sizeof packet);
        packet[i] ^= (uint8_t)(1u << (i % 8u));
        memcpy(before, packet, sizeof before);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD && !memcmp(packet, before, sizeof packet));
    }
    memcpy(packet, card, sizeof packet);
    packet[IN_PAKFMT_PLAYER_CRC_BYTES] = 0x80;
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
    uint32_t chosen = 0;
    memcpy(&chosen, packet + IN_PAKFMT_PLAYER_CRC_BYTES, sizeof chosen);
    TEST_CHECK(chosen == 0x80FFFFFFu);
    for (size_t i = 0; i < IN_PAKFMT_PLAYER_CRC_BYTES; ++i)
        TEST_CHECK(packet[i] == 0xFF);

    uint8_t sealed[IN_PAKFMT_CONTROL_BYTES];
    memset(sealed, 0xFF, sizeof sealed);
    in_pakfmt_control_encode(sealed);
    for (size_t bit = 0; bit < (size_t)IN_PAKFMT_CONTROL_BYTES * 8; ++bit) {
        uint8_t record[IN_PAKFMT_CONTROL_BYTES];
        memcpy(record, sealed, sizeof record);
        record[bit / 8] ^= (uint8_t)(1u << (bit % 8u));
        TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD);
    }
    TEST_CHECK(in_pakfmt_control_decode(sealed) == IN_PAKFMT_CART);
}

/**
 * A blank profile overwrites all of its 400 bytes and nothing past them.
 */
static void blank_profile_stays_in_its_record(void)
{
    static uint8_t room[IN_PAKFMT_PROFILE_BYTES + 32];
    static uint8_t clean[IN_PAKFMT_PROFILE_BYTES];
    memset(room, GUARD, sizeof room);
    in_pakfmt_profile_blank(room);
    memset(clean, 0, sizeof clean);
    in_pakfmt_profile_blank(clean);
    TEST_CHECK(!memcmp(room, clean, sizeof clean) && clean[0] == 0 && clean[0x0D] == 0xFF);
    for (size_t i = IN_PAKFMT_PROFILE_BYTES; i < sizeof room; ++i)
        TEST_CHECK(room[i] == GUARD);
}

/**
 * Before a card was initialised, and for slot numbers out of range, every call answers a code.
 */
static void unready_slots_are_refused(void)
{
    static const int players[] = {INT_MIN, -1, 0, 3, IN_PLAYERS, INT_MAX};
    uint8_t block[32] = {0};
    int32_t number = 77;
    IN_PfsState state;
    for (size_t i = 0; i < sizeof players / sizeof *players; ++i) {
        const int p = players[i];
        TEST_CHECK(IN_PfsStatus(p) == PFS_ERR_NOPACK && IN_PfsInit(p) == PFS_ERR_NOPACK);
        TEST_CHECK(IN_PfsCheckId(p) == PFS_ERR_NOPACK);
        TEST_CHECK(IN_PfsFileState(p, 0, &state) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsFreeBytes(p, &number) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsFindFile(p, COMPANY, GAME, nullptr, nullptr, &number) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsDeleteFile(p, COMPANY, GAME, nullptr, nullptr) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsAllocateFile(p, COMPANY, GAME, nullptr, nullptr, 32, &number) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(p, 0, 0, 0, 32, block) == PFS_ERR_INVALID);
        TEST_CHECK(number == 77);
        TEST_CHECK(IN_PfsMotorProbe(p) == PFS_ERR_NOPACK);
        if (p < 0 || p >= IN_PLAYERS)
            TEST_CHECK(IN_PfsMotor(p, 1) == PFS_ERR_INVALID && IN_PfsMotor(p, 0) == PFS_ERR_INVALID);
    }
}

/**
 * A file that is not exactly a card image or a DexDrive container is no card.
 */
static void wrong_sized_files_are_no_card(void)
{
    static uint8_t file[IN_CPAK_DEX_BYTES + 1];
    static const size_t sizes[] = {0,
                                   1,
                                   IN_CPAK_PAGE,
                                   IN_CPAK_BYTES - 1,
                                   IN_CPAK_BYTES + 1,
                                   IN_CPAK_DEX_HEADER,
                                   IN_CPAK_DEX_BYTES - 1,
                                   IN_CPAK_DEX_BYTES, /* the right size without the magic */
                                   IN_CPAK_DEX_BYTES + 1};
    memset(file, 0xFF, sizeof file);
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        insert_card(0, file, sizes[i]);
        TEST_CHECK(!IN_PakPresent(0) && IN_PfsInit(0) == PFS_ERR_NOPACK && IN_PfsCheckId(0) == PFS_ERR_NOPACK);
    }
}

/**
 * A zeroed or 0xFF filled image of the right size has no id block, and one sound id block out of four is enough.
 */
static void id_blocks_decide_the_card(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const uint8_t fills[] = {0x00, 0xFF};
    for (size_t f = 0; f < sizeof fills; ++f) {
        memset(image, fills[f], sizeof image);
        insert_card(0, image, sizeof image);
        TEST_CHECK(IN_PfsStatus(0) == 0 && IN_PfsInit(0) == PFS_ERR_ID_FATAL && IN_PfsCheckId(0) == PFS_ERR_ID_FATAL);
        TEST_CHECK(IN_PfsFreeBytes(0, nullptr) == PFS_ERR_INVALID);
    }
    for (size_t keep = 0; keep <= 4; ++keep) { /* 4 keeps none */
        IN_CpakFormat(image);
        for (size_t b = 0; b < 4; ++b)
            if (b != keep)
                image[id_at[b] + 0x1C] ^= 0x01u;
        insert_card(0, image, sizeof image);
        TEST_CHECK(IN_PfsCheckId(0) == (keep < 4 ? 0 : PFS_ERR_ID_FATAL));
        TEST_CHECK(IN_PfsInit(0) == (keep < 4 ? 0 : PFS_ERR_ID_FATAL));
    }
}

/**
 * A first index table with a bad checksum is repaired from the copy and saved, two bad ones are inconsistent.
 */
static void index_tables_repair_or_fail(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const size_t damage[] = {0, 1, IN_CPAK_FIRST_DATA_PAGE * 2 + 1, IN_CPAK_PAGE - 1};
    for (size_t i = 0; i < sizeof damage / sizeof *damage; ++i) {
        IN_CpakFormat(image);
        image[IN_CPAK_PAGE + damage[i]] ^= 0x10u;
        insert_card(1, image, sizeof image);
        TEST_CHECK(IN_PfsInit(1) == 0);
        TEST_CHECK(!memcmp(IN_PakImage(1) + IN_CPAK_PAGE, IN_PakImage(1) + (size_t)2 * IN_CPAK_PAGE, IN_CPAK_PAGE));
        TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
        size_t size = 0;
        const uint8_t *saved = InTest_File("edge1.mpk", &size);
        TEST_CHECK(saved && size == IN_CPAK_BYTES && saved[IN_CPAK_PAGE + damage[i]] == saved[(size_t)2 * IN_CPAK_PAGE + damage[i]]);
        image[(size_t)2 * IN_CPAK_PAGE + damage[i]] ^= 0x10u;
        insert_card(1, image, sizeof image);
        TEST_CHECK(IN_PfsInit(1) == PFS_ERR_INCONSISTENT);
    }
    /* The checksum sums only the low bytes, so a high byte can lie. The page is then neither free nor in the data area. */
    IN_CpakFormat(image);
    image[IN_CPAK_PAGE + (size_t)IN_CPAK_FIRST_DATA_PAGE * 2] = 0xFF;
    insert_card(1, image, sizeof image);
    TEST_CHECK(IN_PfsInit(1) == 0 && free_bytes(1) == (int32_t)((data_pages - 1) * IN_CPAK_PAGE));
    /* An all zero table sums to zero: it is accepted and holds no free page. */
    IN_CpakFormat(image);
    memset(image + IN_CPAK_PAGE, 0, (size_t)2 * IN_CPAK_PAGE);
    insert_card(1, image, sizeof image);
    int32_t number = -1;
    TEST_CHECK(IN_PfsInit(1) == 0 && free_bytes(1) == 0);
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, nullptr, nullptr, 32, &number) == PFS_ERR_DATA_FULL && number == -1);
}

/**
 * A note whose first page is outside the data area holds no file.
 */
static void first_pages_out_of_range_hold_no_file(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const unsigned firsts[] = {0, 1, IN_CPAK_FIRST_DATA_PAGE - 1, IN_CPAK_PAGES, 0x0105, 0x8005, 0xFFFF};
    for (size_t i = 0; i < sizeof firsts / sizeof *firsts; ++i) {
        uint8_t block[32] = {0};
        int32_t number = -1;
        IN_PfsState state;
        IN_CpakFormat(image);
        set_first_page(image, firsts[i]);
        insert_card(2, image, sizeof image);
        TEST_CHECK(IN_PfsInit(2) == 0);
        TEST_CHECK(IN_PfsFileState(2, 0, &state) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(2, 0, 1, 0, 32, block) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsDeleteFile(2, 0, 1, nullptr, nullptr) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsFindFile(2, 0, 1, nullptr, nullptr, &number) == PFS_ERR_INVALID && number == -1);
    }
}

/** A damaged chain: the links of up to three pages from the first data page. */
typedef struct Chain {
    unsigned link[3];
} Chain;

/**
 * Chains that loop at any point or run off the card are not sized, read or written, and deleting them ends.
 */
static void cyclic_chains_end(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const Chain chains[] = {{{5, 0, 0}}, {{6, 5, 0}}, {{6, 7, 5}}, {{6, 7, 6}},
                                   {{6, 7, 7}}, {{6, 128, 0}}, {{127, 0, 0}}};
    for (size_t i = 0; i < sizeof chains / sizeof *chains; ++i) {
        uint8_t block[32];
        IN_PfsState state = {0};
        IN_CpakFormat(image);
        set_first_page(image, IN_CPAK_FIRST_DATA_PAGE);
        for (size_t p = 0; p < 3; ++p)
            if (chains[i].link[p])
                set_link(image, IN_CPAK_FIRST_DATA_PAGE + p, chains[i].link[p]);
        IN_CpakIndexSeal(image);
        insert_card(2, image, sizeof image);
        memset(block, GUARD, sizeof block);
        TEST_CHECK(IN_PfsInit(2) == 0);
        TEST_CHECK(IN_PfsFileState(2, 0, &state) == PFS_ERR_INCONSISTENT && state.file_size == 0);
        TEST_CHECK(IN_PfsReadWriteFile(2, 0, 0, 0, 32, block) == PFS_ERR_INCONSISTENT && block[0] == GUARD);
        TEST_CHECK(IN_PfsDeleteFile(2, 0, 1, nullptr, nullptr) == 0);
        TEST_CHECK(IN_PfsFileState(2, 0, &state) == PFS_ERR_INVALID);
    }
    /* Every data page in one ring. */
    IN_CpakFormat(image);
    set_first_page(image, IN_CPAK_FIRST_DATA_PAGE);
    for (size_t p = IN_CPAK_FIRST_DATA_PAGE; p < IN_CPAK_PAGES; ++p)
        set_link(image, p, p + 1 < IN_CPAK_PAGES ? (unsigned)p + 1u : IN_CPAK_FIRST_DATA_PAGE);
    IN_CpakIndexSeal(image);
    insert_card(2, image, sizeof image);
    IN_PfsState state;
    TEST_CHECK(IN_PfsInit(2) == 0 && IN_PfsFileState(2, 0, &state) == PFS_ERR_INCONSISTENT);
    TEST_CHECK(IN_PfsDeleteFile(2, 0, 1, nullptr, nullptr) == 0);
    TEST_CHECK(free_bytes(2) == (int32_t)(data_pages * IN_CPAK_PAGE));
}

/**
 * Sixteen notes fill the table. A seventeenth is refused, a freed place is used again, and note numbers out of range
 * are refused.
 */
static void note_table_fills(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t name[16] = {0};
    uint8_t ext[4] = {0};
    uint8_t block[32] = {0};
    int32_t number = -1;
    IN_PfsState state;
    IN_CpakFormat(image);
    insert_card(3, image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == 0);
    for (int i = 0; i < (int)IN_CPAK_NOTES; ++i) {
        name[0] = (uint8_t)(i + 1);
        TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, name, ext, 32, &number) == 0 && number == i);
    }
    const int32_t left = free_bytes(3);
    TEST_CHECK(left == (int32_t)((data_pages - IN_CPAK_NOTES) * IN_CPAK_PAGE));
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, name, ext, 32, &number) == PFS_ERR_EXIST);
    name[0] = 100;
    number = -1;
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, name, ext, 32, &number) == PFS_ERR_DIR_FULL && number == -1);
    TEST_CHECK(free_bytes(3) == left);
    static const int bad[] = {INT_MIN, -1, IN_CPAK_NOTES, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        TEST_CHECK(IN_PfsFileState(3, bad[i], &state) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(3, bad[i], 0, 0, 32, block) == PFS_ERR_INVALID);
    }
    name[0] = 8;
    TEST_CHECK(IN_PfsDeleteFile(3, COMPANY, GAME, name, ext) == 0);
    TEST_CHECK(IN_PfsDeleteFile(3, COMPANY, GAME, name, ext) == PFS_ERR_INVALID);
    name[0] = 100;
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, name, ext, 32, &number) == 0 && number == 7);
}

/**
 * The data area fills to its last page and no further, and block ranges outside a note are refused.
 */
static void data_area_fills(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t block[64] = {0};
    int32_t number = -1;
    IN_PfsState state;
    const int all = (int)(data_pages * IN_CPAK_PAGE);
    IN_CpakFormat(image);
    insert_card(3, image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == 0);
    static const int bad_sizes[] = {INT_MIN, -32, 0, 1, 31, 33};
    for (size_t i = 0; i < sizeof bad_sizes / sizeof *bad_sizes; ++i)
        TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, nullptr, nullptr, bad_sizes[i], &number) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, nullptr, nullptr, all + 32, &number) == PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, nullptr, nullptr, all, &number) == 0 && number == 0);
    TEST_CHECK(free_bytes(3) == 0 && IN_PfsFileState(3, 0, &state) == 0 && state.file_size == (uint32_t)all);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME + 1, nullptr, nullptr, 32, &number) == PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, all - 32, 32, block) == 0);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, all, 32, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 1, all - 32, 64, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, 16, 32, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, 0, 16, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, 0, 0, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(3, 0, 0, 0, INT_MIN, block) == PFS_ERR_INVALID);
}

/**
 * A note whose pages are apart reads and writes across the gap without touching the note between them.
 */
static void split_chain_reads_across_the_gap(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const uint8_t a[16] = {'A'};
    static const uint8_t b[16] = {'B'};
    static const uint8_t c[16] = {'C'};
    static const uint8_t d[16] = {'D'};
    uint8_t out[64];
    uint8_t in[64];
    int32_t number = -1;
    IN_CpakFormat(image);
    insert_card(3, image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, a, nullptr, 256, &number) == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, b, nullptr, 256, &number) == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, c, nullptr, 256, &number) == 0);
    TEST_CHECK(IN_PfsDeleteFile(3, COMPANY, GAME, b, nullptr) == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, d, nullptr, 512, &number) == 0 && number == 1);
    for (size_t i = 0; i < sizeof out; ++i)
        out[i] = (uint8_t)(i + 1);
    TEST_CHECK(IN_PfsReadWriteFile(3, 1, 1, 224, 64, out) == 0 && IN_PfsReadWriteFile(3, 1, 0, 224, 64, in) == 0);
    TEST_CHECK(!memcmp(in, out, sizeof in));
    const uint8_t *card = IN_PakImage(3);
    TEST_CHECK(card[(size_t)6 * IN_CPAK_PAGE + 224] == 1 && card[(size_t)8 * IN_CPAK_PAGE] == 33);
    for (size_t i = 0; i < IN_CPAK_PAGE; ++i)
        TEST_CHECK(card[(size_t)7 * IN_CPAK_PAGE + i] == 0);
}

/**
 * Empty, overlong and non ASCII names are bytes: 16 of the name and 4 of the extension count, no more and no less.
 */
static void names_are_bytes(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    static const uint8_t zero[16] = {0};
    static const uint8_t longer[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const uint8_t same_start[] = "ABCDEFGHIJKLMNOP-other-tail";
    static const uint8_t wide[16] = {0xFF, 0x80, 0xC3, 0x89, 0, 'z', 0xFE, 1, 2, 3, 4, 5, 6, 7, 8, 0x9F};
    static const uint8_t wide_ext[4] = {0xFF, 0, 0x80, 0x7F};
    int32_t number = -1;
    int32_t found = -1;
    IN_PfsState state;
    IN_CpakFormat(image);
    insert_card(3, image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, nullptr, nullptr, 32, &number) == 0 && number == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, zero, zero, 32, &number) == PFS_ERR_EXIST);
    TEST_CHECK(IN_PfsFindFile(3, COMPANY, GAME, zero, zero, &found) == 0 && found == 0);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, longer, nullptr, 32, &number) == 0 && number == 1);
    TEST_CHECK(IN_PfsAllocateFile(3, COMPANY, GAME, same_start, nullptr, 32, &number) == PFS_ERR_EXIST);
    TEST_CHECK(IN_PfsFileState(3, 1, &state) == 0 && !memcmp(state.game_name, "ABCDEFGHIJKLMNOP", 16));
    TEST_CHECK(IN_PfsAllocateFile(3, 0xFFFF, 0xFFFFFFFFu, wide, wide_ext, 32, &number) == 0 && number == 2);
    TEST_CHECK(IN_PfsFileState(3, 2, &state) == 0 && state.company_code == 0xFFFF && state.game_code == 0xFFFFFFFFu);
    TEST_CHECK(!memcmp(state.game_name, wide, 16) && !memcmp(state.ext_name, wide_ext, 4));
    TEST_CHECK(IN_PfsFindFile(3, 0xFFFF, 0xFFFFFFFFu, wide, wide_ext, &found) == 0 && found == 2);
    TEST_CHECK(IN_PfsFindFile(3, 0xFFFF, 0xFFFFFFFFu, wide, nullptr, &found) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFindFile(3, 0xFFFE, 0xFFFFFFFFu, wide, wide_ext, &found) == PFS_ERR_INVALID && found == 2);
}

/**
 * Runs the card tests.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(IN_Plugin().kind == MOTECH_PLUGIN_INPUT);
    crc_is_standard();
    blank_and_cut_payloads_are_refused();
    flipped_bits_are_caught();
    blank_profile_stays_in_its_record();
    unready_slots_are_refused();
    wrong_sized_files_are_no_card();
    id_blocks_decide_the_card();
    index_tables_repair_or_fail();
    first_pages_out_of_range_hold_no_file();
    cyclic_chains_end();
    note_table_fills();
    data_area_fills();
    split_chain_reads_across_the_gap();
    names_are_bytes();
    IN_Shutdown();
    InTest_Destroy();
    (void)puts("pak and pfs edges passed");
    return 0;
}

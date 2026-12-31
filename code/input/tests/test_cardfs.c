/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak codecs against damaged data: the two card checksums, note payloads whose bytes are wrong,
 * the seeded card, and the note file system on broken id blocks, index tables and page chains.
 */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_cpak.h"
#include "in_players.h"
#include "in_life.h"
#include "in_pak.h"
#include "in_pak_seed.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "qcommon/com_format.h"

enum { COMPANY = 0x3031, GAME = 0x4E525745 };

static const uint8_t note_name[16] = {1, 2, 3};
static const uint8_t note_ext[4] = {9};

/**
 * Gives a card file to a player and makes the slot load it.
 * @param player Zero based player.
 * @param path File name.
 * @param bytes File content.
 * @param size Number of bytes.
 */
static void insert_card(int player, const char *path, const void *bytes, size_t size)
{
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, path, bytes, size) == MOTECH_OK);
    char name[16];
    Com_Text(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
    (void)IN_PakReload(player);
}

/**
 * The two card checksums give the values the card protocol uses, and a null or damaged id block is not accepted.
 */
static void checksums_hold(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    TEST_CHECK(IN_CpakAddressCrc(0) == 0);
    TEST_CHECK(IN_CpakAddressCrc(0x8000u >> 5u) == 0x01u && IN_CpakAddressCrc(0xC000u >> 5u) == 0x1Bu);
    static const uint8_t zero[32];
    TEST_CHECK(IN_CpakDataCrc(zero) == 0);
    IN_CpakFormat(image);
    static const size_t id_at[] = {0x20, 0x60, 0x80, 0xC0};
    for (size_t i = 0; i < sizeof id_at / sizeof *id_at; ++i)
        TEST_CHECK(IN_CpakIdOk(image + id_at[i]));
    image[0x20 + 3] ^= 1u;
    TEST_CHECK(!IN_CpakIdOk(image + 0x20) && !IN_CpakIdOk(nullptr));
}

/**
 * A damaged note payload is refused and left as it was. A sound one returns to host order.
 */
static void payloads_refuse_damage(void)
{
    static uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    static uint8_t host[IN_PAKFMT_PLAYER_BYTES];
    static uint8_t card[IN_PAKFMT_PLAYER_BYTES];
    for (size_t i = 0; i < IN_PAKFMT_PLAYER_CRC_BYTES; ++i)
        packet[i] = (uint8_t)(i * 13u + 5u);
    memcpy(host, packet, sizeof host);
    in_pakfmt_players_encode(packet);
    memcpy(card, packet, sizeof card);
    packet[100] ^= 0x80u;
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD);
    packet[100] ^= 0x80u;
    TEST_CHECK(!memcmp(packet, card, sizeof card));
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
    TEST_CHECK(!memcmp(packet, host, IN_PAKFMT_PLAYER_CRC_BYTES));

    uint8_t record[IN_PAKFMT_CONTROL_BYTES] = {1, 2, 3, 4, 5, 6, 7, 8, 1};
    uint8_t original[IN_PAKFMT_CONTROL_BYTES];
    memcpy(original, record, sizeof original);
    in_pakfmt_control_encode(record);
    record[21] ^= 1u;
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD);
    record[21] ^= 1u;
    TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_CART && !memcmp(record, original, 20));
    TEST_CHECK(in_pakfmt_control_decode(nullptr) == IN_PAKFMT_BAD && in_pakfmt_players_decode(nullptr) == IN_PAKFMT_BAD);
}

/**
 * Equal seeds give equal cards, other seeds other cards, and the note of a seeded card reads through the file system.
 */
static void seeded_card_reads(void)
{
    static uint8_t first[IN_CPAK_BYTES];
    static uint8_t again[IN_CPAK_BYTES];
    static uint8_t other[IN_CPAK_BYTES];
    static uint8_t packet[IN_PAKFMT_PLAYER_BYTES + 184];
    IN_PakSeedCard(nullptr, 7);
    IN_PakSeedCard(first, 7);
    IN_PakSeedCard(again, 7);
    IN_PakSeedCard(other, 8);
    TEST_CHECK(!memcmp(first, again, sizeof first) && memcmp(first, other, sizeof first) != 0);
    insert_card(0, "seed.mpk", first, sizeof first);
    TEST_CHECK(IN_PfsInit(0) == 0);
    IN_PfsState state;
    TEST_CHECK(IN_PfsFileState(0, 0, &state) == 0 && state.file_size == 7u * IN_CPAK_PAGE && state.game_code == GAME);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 0, (int)sizeof packet, packet) == 0);
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART && !memcmp(packet, "PLAYER1", 8));
    TEST_CHECK(!memcmp(packet + (size_t)3 * IN_PAKFMT_PROFILE_BYTES, "PLAYER4", 8));
}

/**
 * Null outputs and sizes near the limits of int are refused without a write.
 */
static void bad_requests_are_refused(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t block[32] = {0};
    int32_t file_no = -1;
    IN_CpakFormat(image);
    insert_card(1, "requests.mpk", image, sizeof image);
    TEST_CHECK(IN_PfsInit(1) == 0);
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, note_name, note_ext, 256, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, note_name, note_ext, INT_MAX - 31, &file_no) == PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, note_name, note_ext, INT_MIN, &file_no) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, note_name, note_ext, 256, &file_no) == 0);
    TEST_CHECK(IN_PfsFileState(1, file_no, nullptr) == PFS_ERR_INVALID && IN_PfsFreeBytes(1, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFindFile(1, COMPANY, GAME, note_name, note_ext, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(1, file_no, 1, INT_MAX - 31, INT_MAX - 31, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(1, file_no, 1, -32, 32, block) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(1, file_no, 1, 0, 32, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFileState(IN_PLAYERS, 0, nullptr) == PFS_ERR_INVALID && IN_PfsMotor(-1, 1) == PFS_ERR_INVALID);
}

/**
 * A chain that loops, leaves the data area or ends on a free page is damage: the note is not sized, read or written, and
 * deleting it still ends.
 */
static void damaged_chains_are_named(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    const uint16_t links[] = {IN_CPAK_FIRST_DATA_PAGE, IN_CPAK_INDEX_FREE, 0, 2, IN_CPAK_PAGES, 0xFFFF};
    for (size_t i = 0; i < sizeof links / sizeof *links; ++i) {
        uint8_t block[32] = {0};
        IN_PfsState state;
        IN_CpakFormat(image);
        uint8_t *note = image + (size_t)3 * IN_CPAK_PAGE;
        note[3] = 1;
        note[7] = IN_CPAK_FIRST_DATA_PAGE;
        uint8_t *entry = image + IN_CPAK_PAGE + (size_t)IN_CPAK_FIRST_DATA_PAGE * 2;
        entry[0] = (uint8_t)((uint32_t)links[i] >> 8u);
        entry[1] = (uint8_t)links[i];
        IN_CpakIndexSeal(image);
        insert_card(2, "chain.mpk", image, sizeof image);
        TEST_CHECK(IN_PfsInit(2) == 0);
        TEST_CHECK(IN_PfsFileState(2, 0, &state) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(2, 0, 0, 0, 32, block) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(2, 0, 1, 0, 32, block) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsDeleteFile(2, 0, 1, nullptr, nullptr) == 0);
        TEST_CHECK(IN_PfsFileState(2, 0, &state) == PFS_ERR_INVALID);
    }
}

/**
 * A card with no sound id block is fatal, a broken first index repairs from the copy, two broken copies are inconsistent,
 * and a file of any other size is no card.
 */
static void broken_cards_are_named(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    image[IN_CPAK_PAGE + 1] ^= 1u;
    insert_card(3, "repair.mpk", image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == 0 && IN_PakImage(3)[IN_CPAK_PAGE + 1] == IN_PakImage(3)[2 * IN_CPAK_PAGE + 1]);
    image[2 * IN_CPAK_PAGE + 1] ^= 1u;
    insert_card(3, "repair.mpk", image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == PFS_ERR_INCONSISTENT);
    IN_CpakFormat(image);
    memset(image, 0xFF, IN_CPAK_PAGE);
    insert_card(3, "repair.mpk", image, sizeof image);
    TEST_CHECK(IN_PfsInit(3) == PFS_ERR_ID_FATAL && IN_PfsCheckId(3) == PFS_ERR_ID_FATAL);
    insert_card(3, "repair.mpk", image, sizeof image - 1);
    TEST_CHECK(!IN_PakPresent(3) && IN_PfsInit(3) == PFS_ERR_NOPACK);
    insert_card(3, "repair.mpk", IN_CPAK_DEX_MAGIC, IN_CPAK_DEX_MAGIC_BYTES);
    TEST_CHECK(!IN_PakPresent(3) && IN_PfsCheckId(3) == PFS_ERR_NOPACK);
}

/**
 * Runs the card tests.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(IN_Plugin().kind == MOTECH_PLUGIN_INPUT);
    checksums_hold();
    payloads_refuse_damage();
    seeded_card_reads();
    bad_requests_are_refused();
    damaged_chains_are_named();
    broken_cards_are_named();
    IN_Shutdown();
    InTest_Destroy();
    puts("card files passed");
    return 0;
}

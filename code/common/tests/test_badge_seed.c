/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Seeded badges: one seed gives one record per slot, only the award fields move, and the card built from it is a card the
 * game reads. */
#include <stdint.h>
#include <string.h>

#include "client/cl_capture.h"
#include "game/include/PORT/CAPTURE.H"
#include "input/in_pak_seed.h"
#include "input/in_pakfmt.h"
#include "qcommon/com_badge_seed.h"
#include "test_check.h"

enum { SEED = 7 };

/**
 * Reads one bit of a bank.
 *
 * @param bytes First byte of the bank.
 * @param bit Bit number.
 * @return 1 or 0.
 */
static int bit_of(const uint8_t *bytes, int bit) {
    return ((unsigned)bytes[bit / 8] >> (unsigned)(bit % 8) & 1U) != 0;
}

/**
 * Hashes bytes with FNV-1a.
 *
 * @param bytes The bytes.
 * @param size Their number.
 * @return The hash.
 */
static uint64_t hash(const uint8_t *bytes, size_t size) {
    uint64_t value = UINT64_C(0xCBF29CE484222325);
    for (size_t i = 0; i < size; ++i)
        value = (value ^ bytes[i]) * UINT64_C(0x100000001B3);
    return value;
}

/** Equal seeds repeat, other seeds and slots differ. */
static void repeats(void) {
    uint8_t one[COM_PROFILE_BYTES] = {0}, again[COM_PROFILE_BYTES], other[COM_PROFILE_BYTES] = {0};
    memset(again, 0xFF, sizeof again);
    Com_BadgeSeedApply(one, 0, SEED);
    /* A second seeding of a used record gives the same awards. */
    memcpy(again, one, sizeof again);
    again[COM_PROFILE_AWARDS] = (uint8_t)((unsigned)again[COM_PROFILE_AWARDS] ^ 0xFFU);
    again[COM_PROFILE_TOTALS] = (uint8_t)((unsigned)again[COM_PROFILE_TOTALS] ^ 0xFFU);
    Com_BadgeSeedApply(again, 0, SEED);
    Test_Check(memcmp(one, again, sizeof one) == 0, "a seed repeats over any earlier awards");
    Com_BadgeSeedApply(other, 1, SEED);
    Test_Check(memcmp(one, other, sizeof one) != 0, "each player draws its own awards");
    memset(other, 0, sizeof other);
    Com_BadgeSeedApply(other, 0, SEED + 1);
    Test_Check(memcmp(one, other, sizeof one) != 0, "another seed draws other awards");
}

/** The values are ones the game can hold. */
static void values(void) {
    for (uint32_t seed = 1; seed < 200; ++seed)
        for (int slot = 0; slot < 4; ++slot) {
            uint8_t record[COM_PROFILE_BYTES] = {0};
            int badges = 0;
            Com_BadgeSeedApply(record, slot, seed);
            for (int i = 0; i < COM_SEED_BADGES; ++i) {
                const int held = bit_of(record + COM_PROFILE_AWARDS, i);
                badges += held;
                Test_Check(held == (record[COM_PROFILE_PLAYS + i] >= 2), "a badge needs two matches of its character");
            }
            Test_Check(badges > 0, "every player holds a badge");
            Test_Check(bit_of(record + COM_PROFILE_CHARACTERS, 0) && bit_of(record + COM_PROFILE_CHARACTERS, 5) &&
                           bit_of(record + COM_PROFILE_CHARACTERS, 7) && record[COM_PROFILE_CHARACTERS + 2] < 8,
                       "the first characters stay open and no unknown one opens");
            Test_Check(((unsigned)record[COM_PROFILE_UNLOCKS] & 0x1DU) == 0x1DU && record[COM_PROFILE_UNLOCKS + 2] == 0,
                       "the first unlocks stay open and no unknown one opens");
            Test_Check(((unsigned)record[COM_PROFILE_AWARDS + 6] & 0xFCU) == 0 &&
                           ((unsigned)record[COM_PROFILE_TRIALS + 4] & 0xF0U) == 0,
                       "the bits past each bank stay clear");
            int32_t totals[COM_SEED_TOTALS];
            memcpy(totals, record + COM_PROFILE_TOTALS, sizeof totals);
            for (int i = 0; i < COM_SEED_TOTALS; ++i)
                Test_Check(totals[i] >= 1 && totals[i] <= 999, "the statistics are in range");
        }
}

/** Only the award fields move. */
static void leaves_the_rest(void) {
    uint8_t record[COM_PROFILE_BYTES];
    memset(record, 0x5A, sizeof record);
    Com_BadgeSeedApply(record, 2, SEED);
    for (int i = 0; i < COM_PROFILE_BYTES; ++i) {
        const bool award = (i >= COM_PROFILE_PLAYS && i < COM_PROFILE_TRIALS + 5) ||
                           (i >= COM_PROFILE_TOTALS && i < COM_PROFILE_TOTALS + 4 * COM_SEED_TOTALS) ||
                           (i >= COM_PROFILE_UNLOCKS && i < COM_PROFILE_UNLOCKS + 2);
        Test_Check(award || record[i] == 0x5A, "the name, the settings and the times stay");
    }
}

/** The game's call seeds only under g_badgeSeed. */
static void game_call(void) {
    char error[64];
    uint8_t record[COM_PROFILE_BYTES] = {0}, want[COM_PROFILE_BYTES] = {0};
    CL_CaptureSetup setup = {.flyover_ticks = "", .match_ticks = "", .badge_seed = 0};
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "a run with no seed opens");
    Capture_SeedProfile(3, record);
    Test_Check(memcmp(record, want, sizeof record) == 0, "no seed leaves the profile alone");
    setup.badge_seed = SEED;
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error) && !CL_CaptureLockstep(), "a seed alone is no tick capture");
    Capture_SeedProfile(3, record);
    Com_BadgeSeedApply(want, 3, SEED);
    Test_Check(memcmp(record, want, sizeof record) == 0, "the seed fills the profile of the slot");
    Test_Check(CL_CaptureClose(), "it closes clean");
}

/** The card reads back through the note format of the game with the same awards. */
static void card(void) {
    static uint8_t image[IN_CPAK_BYTES], again[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    IN_PakSeedCard(image, SEED);
    IN_PakSeedCard(again, SEED);
    Test_Check(memcmp(image, again, sizeof image) == 0, "a seed gives one card");
    IN_CpakIndexSeal(again);
    Test_Check(memcmp(image, again, sizeof image) == 0 && IN_CpakIdOk(image + 0x20), "the card is formatted and sealed");
    const uint8_t *note = image + (size_t)3 * IN_CPAK_PAGE;
    Test_Check(memcmp(note, "NRWE51\0\5", 8) == 0, "the note is the game's own");
    unsigned page = note[7], pages = 0;
    for (; page != IN_CPAK_INDEX_END && pages < IN_CPAK_PAGES; ++pages) {
        Test_Check(page == IN_CPAK_FIRST_DATA_PAGE + pages, "the pages follow each other");
        page = (unsigned)image[IN_CPAK_PAGE + page * 2] << 8U | (unsigned)image[IN_CPAK_PAGE + page * 2 + 1];
    }
    Test_Check(pages == 7, "the note is seven pages");
    memcpy(packet, image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE, sizeof packet);
    Test_Check(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART, "the checksum fits");
    for (int slot = 0; slot < 4; ++slot) {
        const uint8_t *record = packet + (size_t)slot * COM_PROFILE_BYTES;
        uint8_t want[COM_PROFILE_BYTES];
        Test_Check(memcmp(record, "PLAYER", 6) == 0 && record[6] == '1' + slot && record[7] == 0, "the players are named");
        memcpy(want, record, sizeof want);
        Com_BadgeSeedApply(want, slot, SEED);
        Test_Check(memcmp(record, want, sizeof want) == 0, "the card holds the awards the console seed gives");
    }
    /* The card holds card order bytes only, so its hash is one number on every platform. */
    (void)fprintf(stderr, "card of seed %d: %016llx\n", SEED, (unsigned long long)hash(image, sizeof image));
}

/**
 * Runs every check.
 *
 * @return 0 when all pass. A failed check ends the program.
 */
int main(void) {
    repeats();
    values();
    leaves_the_rest();
    game_call();
    card();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Controller Pak and note file system determinism: format, notes, a full card, broken id blocks,
 * index tables and chains, DexDrive files and the delayed save, with the card image digested over
 * poisoned fresh processes and odd tick rates. */
#include <string.h>

#include "det_support.h"
#include "in_cpak.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "motech/engine.h"

enum {
    COMPANY = 0x3031,
    NOTE_BYTES = 512,
    CARD_PAGES = IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE,
    CARD_FREE = CARD_PAGES * IN_CPAK_PAGE,
    NOTES_AT = 3 * IN_CPAK_PAGE,
    SAVE_QUIET_FRAMES = 30,
    DURATION_MS = 2000
};

static const uint32_t game = 0x4E525745u;

/**
 * Writes a file of the in memory file system.
 * @param path Path.
 * @param data Bytes.
 * @param size Number of bytes.
 */
static void put_file(const char *path, const void *data, size_t size) {
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, path, data, size) == MOTECH_OK);
}

/**
 * Digests a file of the in memory file system.
 * @param hash The digest.
 * @param path Path.
 */
static void digest_file(DetHash *hash, const char *path) {
    size_t size = 0;
    const uint8_t *file = InTest_File(path, &size);
    TEST_CHECK(file != nullptr);
    Det_U64(hash, size);
    Det_Bytes(hash, file, size);
}

/**
 * Names a note. The number is the first byte, the rest is fixed.
 * @param name Receives 16 bytes.
 * @param number The number.
 */
static void note_name(uint8_t name[16], int number) {
    memset(name, 0, 16);
    name[0] = (uint8_t)(number + 1);
}

/**
 * Creates, reads, writes and deletes notes, and reuses their pages cleared.
 * @param hash The digest.
 * @param run The run.
 */
static void notes(DetHash *hash, const DetRun *run) {
    uint8_t name[16];
    const uint8_t ext[4] = {9, 0, 0, 0};
    uint8_t data[NOTE_BYTES];
    uint8_t back[NOTE_BYTES];
    int32_t file = -1;
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsInit(0) == 0 && IN_PfsCheckId(0) == 0);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_bytes) == 0 && free_bytes == CARD_FREE);
    for (int i = 0; i < NOTE_BYTES; ++i)
        data[i] = (uint8_t)(i * 7 + (int)run->variant);
    note_name(name, 0);
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, ext, NOTE_BYTES, &file) == 0 &&
               file == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, ext, NOTE_BYTES, &file) == PFS_ERR_EXIST);
    memset(back, run->poison, sizeof back);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 0, NOTE_BYTES, back) == 0);
    for (int i = 0; i < NOTE_BYTES; ++i)
        TEST_CHECK(back[i] == 0);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 1, 0, NOTE_BYTES, data) == 0);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 0, NOTE_BYTES, back) == 0 &&
               !memcmp(data, back, sizeof data));
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, NOTE_BYTES - 32, 64, back) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 1, 32, back) == PFS_ERR_INVALID);
    IN_PfsState state;
    memset(&state, run->poison, sizeof state);
    TEST_CHECK(IN_PfsFileState(0, 0, &state) == 0 && state.file_size == NOTE_BYTES);
    Det_U64(hash, state.file_size);
    Det_U64(hash, state.game_code);
    Det_U64(hash, state.company_code);
    Det_Bytes(hash, state.ext_name, sizeof state.ext_name);
    Det_Bytes(hash, state.game_name, sizeof state.game_name);
    Det_Bytes(hash, IN_PakImage(0), IN_CPAK_BYTES);
    TEST_CHECK(IN_PfsDeleteFile(0, COMPANY, game, name, ext) == 0);
    TEST_CHECK(IN_PfsDeleteFile(0, COMPANY, game, name, ext) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFindFile(0, COMPANY, game, name, ext, &file) == PFS_ERR_INVALID);
    /* The next note takes the same pages and shows none of the old bytes. */
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, ext, NOTE_BYTES, &file) == 0);
    memset(back, run->poison, sizeof back);
    TEST_CHECK(IN_PfsReadWriteFile(0, file, 0, 0, NOTE_BYTES, back) == 0);
    for (int i = 0; i < NOTE_BYTES; ++i)
        TEST_CHECK(back[i] == 0);
    TEST_CHECK(IN_PfsDeleteFile(0, COMPANY, game, name, ext) == 0);
}

/**
 * A full note table and a full data area refuse the next note and change nothing.
 * @param hash The digest.
 */
static void full_card(DetHash *hash) {
    static uint8_t before[IN_CPAK_BYTES];
    uint8_t name[16];
    int32_t file = -1;
    for (int i = 0; i < (int)IN_CPAK_NOTES; ++i) {
        note_name(name, i);
        TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, nullptr, 256, &file) == 0 &&
                   file == i);
    }
    memcpy(before, IN_PakImage(0), sizeof before);
    note_name(name, IN_CPAK_NOTES);
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, nullptr, 256, &file) == PFS_ERR_DIR_FULL);
    TEST_CHECK(!memcmp(before, IN_PakImage(0), sizeof before));
    Det_Bytes(hash, before, sizeof before);
    for (int i = 0; i < (int)IN_CPAK_NOTES; ++i) {
        note_name(name, i);
        TEST_CHECK(IN_PfsDeleteFile(0, COMPANY, game, name, nullptr) == 0);
    }
    note_name(name, 0);
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, nullptr, CARD_FREE, &file) == 0);
    memcpy(before, IN_PakImage(0), sizeof before);
    note_name(name, 1);
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, nullptr, 32, &file) == PFS_ERR_DATA_FULL);
    TEST_CHECK(!memcmp(before, IN_PakImage(0), sizeof before));
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(0, &free_bytes) == 0 && free_bytes == 0);
    Det_Bytes(hash, before, sizeof before);
    note_name(name, 0);
    TEST_CHECK(IN_PfsDeleteFile(0, COMPANY, game, name, nullptr) == 0);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_bytes) == 0 && free_bytes == CARD_FREE);
}

/**
 * Puts a card file in slot 2 in place of the one there.
 * @param image The card image.
 */
static void swap_card(const uint8_t *image) {
    put_file("broken.mpk", image, IN_CPAK_BYTES);
    TEST_CHECK(IN_PakReload(1) == MOTECH_OK);
}

/**
 * Broken id blocks, index tables, chains and file sizes are refused or repaired.
 * @param hash The digest.
 */
static void broken_cards(DetHash *hash) {
    static uint8_t good[IN_CPAK_BYTES];
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t block[32];
    IN_CpakFormat(good);
    put_file("broken.mpk", good, sizeof good);
    Det_Cvar("in_pak2", "broken.mpk");

    memcpy(image, good, sizeof image);
    static const unsigned id_at[4] = {0x20, 0x60, 0x80, 0xC0};
    for (int i = 0; i < 4; ++i)
        image[id_at[i] + 0x1C] ^= 0xFFu;
    swap_card(image);
    TEST_CHECK(IN_PfsInit(1) == PFS_ERR_ID_FATAL && IN_PfsCheckId(1) == PFS_ERR_ID_FATAL);
    int32_t file = -1;
    TEST_CHECK(IN_PfsAllocateFile(1, COMPANY, game, nullptr, nullptr, 32, &file) ==
               PFS_ERR_INVALID);
    TEST_CHECK(!memcmp(IN_PakImage(1), image, sizeof image));

    /* One good id block of the four is enough. */
    memcpy(image + 0xC0, good + 0xC0, 32);
    swap_card(image);
    TEST_CHECK(IN_PfsCheckId(1) == 0);

    memcpy(image, good, sizeof image);
    image[IN_CPAK_PAGE + 1] ^= 0x5Au;
    image[2 * IN_CPAK_PAGE + 1] ^= 0x5Au;
    swap_card(image);
    TEST_CHECK(IN_PfsInit(1) == PFS_ERR_INCONSISTENT);
    TEST_CHECK(!memcmp(IN_PakImage(1), image, sizeof image));

    /* The second index table repairs the first one. */
    const size_t copy_at = (size_t)2 * IN_CPAK_PAGE;
    memcpy(image + copy_at, good + copy_at, IN_CPAK_PAGE);
    swap_card(image);
    TEST_CHECK(IN_PfsInit(1) == 0 && !memcmp(IN_PakImage(1), good, sizeof good));

    /* A note whose chain loops, leaves the data area or runs into a free page. */
    static const unsigned links[] = {IN_CPAK_FIRST_DATA_PAGE, 200, IN_CPAK_INDEX_FREE};
    for (size_t i = 0; i < sizeof links / sizeof links[0]; ++i) {
        memcpy(image, good, sizeof image);
        image[NOTES_AT + 7] = IN_CPAK_FIRST_DATA_PAGE;
        image[IN_CPAK_PAGE + IN_CPAK_FIRST_DATA_PAGE * 2 + 1] = (uint8_t)links[i];
        IN_CpakIndexSeal(image);
        swap_card(image);
        TEST_CHECK(IN_PfsInit(1) == 0);
        IN_PfsState state = {0};
        TEST_CHECK(IN_PfsFileState(1, 0, &state) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(1, 0, 0, 0, 32, block) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsDeleteFile(1, 0, 0, nullptr, nullptr) == 0);
        Det_Bytes(hash, IN_PakImage(1), IN_CPAK_BYTES);
    }

    put_file("short.mpk", good, 100);
    Det_Cvar("in_pak3", "short.mpk");
    TEST_CHECK(!IN_PakPresent(2) && IN_PfsStatus(2) == PFS_ERR_NOPACK &&
               IN_PfsInit(2) == PFS_ERR_NOPACK);
    size_t size = 0;
    TEST_CHECK(InTest_File("short.mpk", &size) != nullptr && size == 100);
}

/**
 * A DexDrive file keeps its header, and the card inside it digests like a plain one.
 * @param hash The digest.
 * @param run The run.
 */
static void dexdrive(DetHash *hash, const DetRun *run) {
    static uint8_t file[IN_CPAK_DEX_BYTES];
    uint8_t block[32];
    memset(block, 0x40 + (int)run->variant, sizeof block);
    memcpy(file, IN_CPAK_DEX_MAGIC, sizeof IN_CPAK_DEX_MAGIC);
    file[IN_CPAK_DEX_MAGIC_BYTES + 3] = 0x77;
    IN_CpakFormat(file + IN_CPAK_DEX_HEADER);
    put_file("dex.mpk", file, sizeof file);
    Det_Cvar("in_pak4", "dex.mpk");
    TEST_CHECK(IN_PfsInit(3) == 0 && IN_PakWrite(3, 200, block) == MOTECH_OK &&
               IN_PakFlush(1) == MOTECH_OK);
    digest_file(hash, "dex.mpk");
}

/**
 * The player and controller records of a note start from the same bytes in any memory.
 * @param hash The digest.
 * @param run The run.
 */
static void records(DetHash *hash, const DetRun *run) {
    static uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
    memset(packet, run->poison, sizeof packet);
    for (size_t i = 0; i < IN_PAKFMT_PROFILES; ++i)
        in_pakfmt_profile_blank(packet + i * IN_PAKFMT_PROFILE_BYTES);
    memset(packet + IN_PAKFMT_PLAYER_CRC_BYTES, 0,
           IN_PAKFMT_PLAYER_BYTES - IN_PAKFMT_PLAYER_CRC_BYTES);
    packet[0] = (uint8_t)run->variant;
    in_pakfmt_players_encode(packet);
    Det_Bytes(hash, packet, sizeof packet);
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
    packet[1] ^= 1u;
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD);
}

/**
 * Note writes spread over time. Each is on file 30 frames after the last write, whatever a frame
 * lasts.
 * @param hash The digest.
 * @param run The run.
 */
static void delayed_save(DetHash *hash, const DetRun *run) {
    /* The writes are far enough apart that the slowest rate saves between them. */
    const DetStep steps[] = {{0, 0, 0, 0x11}, {900, 0, 1, 0x22}};
    uint8_t name[16];
    note_name(name, 0);
    int32_t file = -1;
    TEST_CHECK(IN_PfsAllocateFile(0, COMPANY, game, name, nullptr, NOTE_BYTES, &file) == 0);
    TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
    size_t next = 0;
    unsigned written_at = 0;
    unsigned saves = 0;
    static uint8_t last[IN_CPAK_BYTES];
    size_t size = 0;
    const uint8_t *card = InTest_File("card.mpk", &size);
    TEST_CHECK(card && size == sizeof last);
    memcpy(last, card, sizeof last);
    for (unsigned frame = 0; frame < Det_Frames(run->hz, DURATION_MS); ++frame) {
        const DetStep *step;
        while ((step = Det_Due(steps, sizeof steps / sizeof steps[0], &next, run->hz, frame)) !=
               nullptr) {
            uint8_t data[32];
            memset(data, step->b + (int)run->variant, sizeof data);
            TEST_CHECK(IN_PfsReadWriteFile(0, file, 1, step->a * 32, 32, data) == 0);
            written_at = frame;
        }
        (void)Det_Frame(hash);
        card = InTest_File("card.mpk", &size);
        TEST_CHECK(card && size == sizeof last);
        if (memcmp(last, card, sizeof last) != 0) {
            TEST_CHECK(frame - written_at == SAVE_QUIET_FRAMES - 1);
            Det_U64(hash, frame);
            digest_file(hash, "card.mpk");
            memcpy(last, card, sizeof last);
            ++saves;
        }
    }
    TEST_CHECK(saves == 2);
}

/**
 * One fresh run.
 * @param run The run.
 * @return Its digests.
 */
static DetResult scenario(const DetRun *run) {
    DetHash trace = Det_Start();
    DetHash state = Det_Start();
    Det_PluginStart();
    Det_Cvar("in_pak1", "card.mpk");
    TEST_CHECK(IN_PakPresent(0));
    size_t size = 0;
    const uint8_t *fresh = InTest_File("card.mpk", &size);
    static uint8_t formatted[IN_CPAK_BYTES];
    memset(formatted, run->poison, sizeof formatted);
    IN_CpakFormat(formatted);
    TEST_CHECK(fresh && size == IN_CPAK_BYTES && !memcmp(fresh, formatted, size));
    digest_file(&trace, "card.mpk");
    notes(&trace, run);
    full_card(&trace);
    broken_cards(&trace);
    dexdrive(&trace, run);
    records(&trace, run);
    delayed_save(&trace, run);
    TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
    digest_file(&state, "card.mpk");
    digest_file(&state, "broken.mpk");
    digest_file(&state, "dex.mpk");
    Det_PluginStop();
    return (DetResult){trace.value, state.value};
}

int main(void) {
    Det_Matrix(scenario, 2);
    (void)puts("controller pak determinism ok");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak: IN_PakRead and IN_PakWrite round trip through the file seam, a new card is formatted, a
 * DexDrive container keeps its header, a damaged file leaves the slot empty, and the note file system works on it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_cpak.h"
#include "in_pak.h"
#include "in_life.h"
#include "in_pfs.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "qcommon/com_format.h"

/**
 * Points a player at a card file.
 * @param player Zero based player.
 * @param path File name, empty for none.
 */
static void set_card(int player, const char *path)
{
    char name[16];
    Com_Text(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
}

/**
 * A card file that does not exist is a new formatted card, saved at once. Blocks round trip and survive a reload.
 */
static void new_card_round_trips(void)
{
    uint8_t block[32];
    uint8_t other[32];
    for (int i = 0; i < 32; ++i)
        block[i] = (uint8_t)(i * 7 + 1);
    set_card(0, "card.mpk");
    TEST_CHECK(IN_PakRead(0, 0, other) == MOTECH_OK);
    size_t size = 0;
    const uint8_t *file = InTest_File("card.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && IN_CpakIdOk(file + 0x20));
    TEST_CHECK(IN_PakRead(0, 1, other) == MOTECH_OK && IN_CpakIdOk(other));
    TEST_CHECK(IN_PakWrite(0, 40, block) == MOTECH_OK);
    TEST_CHECK(IN_PakRead(0, 40, other) == MOTECH_OK && !memcmp(block, other, 32));
    TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
    file = InTest_File("card.mpk", &size);
    TEST_CHECK(file && !memcmp(file + (size_t)40 * 32, block, 32));
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    memset(other, 0, sizeof other);
    TEST_CHECK(IN_PakRead(0, 40, other) == MOTECH_OK && !memcmp(block, other, 32));
}

/**
 * The calls refuse a bad player, a bad page, a missing card and a damaged file.
 */
static void refusals_are_named(void)
{
    uint8_t block[32] = {0};
    TEST_CHECK(IN_PakRead(-1, 0, block) == MOTECH_ERR_INVALID && IN_PakRead(IN_PAK_SLOTS, 0, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakRead(0, IN_PAK_BLOCKS, block) == MOTECH_ERR_INVALID && IN_PakRead(0, 0, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakWrite(0, IN_PAK_BLOCKS, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakRead(1, 0, block) == MOTECH_ERR_NOT_FOUND && IN_PakWrite(1, 0, block) == MOTECH_ERR_NOT_FOUND);
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, "bad.mpk", block, sizeof block) == MOTECH_OK);
    set_card(2, "bad.mpk");
    TEST_CHECK(IN_PakRead(2, 0, block) == MOTECH_ERR_NOT_FOUND && !IN_PakPresent(2));
    TEST_CHECK(IN_PfsStatus(2) == PFS_ERR_NOPACK && IN_PfsInit(2) == PFS_ERR_NOPACK);
}

/**
 * The note file system allocates, writes, finds and deletes a note, and the pages come back.
 */
static void notes_round_trip(void)
{
    uint8_t name[16] = {1, 2, 3};
    uint8_t ext[4] = {9, 0, 0, 0};
    uint8_t data[64];
    uint8_t back[64];
    int32_t file_no = -1;
    int32_t free_before = 0;
    int32_t free_after = 0;
    IN_PfsState state;
    for (int i = 0; i < 64; ++i)
        data[i] = (uint8_t)(255 - i);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_before) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsInit(0) == 0);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_before) == 0 && free_before == (int32_t)((IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE) * IN_CPAK_PAGE));
    TEST_CHECK(IN_PfsAllocateFile(0, 0x3031, 0x4E525745, name, ext, 512, &file_no) == 0 && file_no == 0);
    TEST_CHECK(IN_PfsAllocateFile(0, 0x3031, 0x4E525745, name, ext, 512, &file_no) == PFS_ERR_EXIST);
    TEST_CHECK(IN_PfsAllocateFile(0, 0x3031, 0x4E525745, name, ext, 100, &file_no) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_after) == 0 && free_after == free_before - 512);
    TEST_CHECK(IN_PfsFileState(0, 0, &state) == 0 && state.file_size == 512 && state.game_code == 0x4E525745u &&
               state.company_code == 0x3031 && !memcmp(state.game_name, name, 16));
    TEST_CHECK(IN_PfsFileState(0, 1, &state) == PFS_ERR_INVALID && IN_PfsFileState(0, 16, &state) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 1, 32, 64, data) == 0 && IN_PfsReadWriteFile(0, 0, 0, 32, 64, back) == 0 &&
               !memcmp(data, back, 64));
    TEST_CHECK(IN_PfsReadWriteFile(0, 0, 0, 33, 64, back) == PFS_ERR_INVALID && IN_PfsReadWriteFile(0, 0, 0, 480, 64, back) == PFS_ERR_INVALID);
    int32_t found = -1;
    TEST_CHECK(IN_PfsFindFile(0, 0x3031, 0x4E525745, name, ext, &found) == 0 && found == 0);
    TEST_CHECK(IN_PfsFindFile(0, 0x3031, 0x4E525745, name, nullptr, &found) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(0, 1, 2, name, ext, 0x7F00 * 2, &file_no) == PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsDeleteFile(0, 0x3031, 0x4E525745, name, ext) == 0);
    TEST_CHECK(IN_PfsFreeBytes(0, &free_after) == 0 && free_after == free_before);
    TEST_CHECK(IN_PfsDeleteFile(0, 0x3031, 0x4E525745, name, ext) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsCheckId(0) == 0 && IN_PfsMotorProbe(0) == PFS_ERR_NOPACK);
}

/**
 * A DexDrive container loads with its header kept in front of the card on every save.
 */
static void dexdrive_keeps_its_header(void)
{
    static uint8_t image[IN_CPAK_DEX_BYTES];
    uint8_t block[32] = {0x5A};
    static_assert(sizeof IN_CPAK_DEX_MAGIC == IN_CPAK_DEX_MAGIC_BYTES + 1u);
    memcpy(image, IN_CPAK_DEX_MAGIC, sizeof IN_CPAK_DEX_MAGIC);
    image[IN_CPAK_DEX_MAGIC_BYTES + 5] = 0x77;
    IN_CpakFormat(image + IN_CPAK_DEX_HEADER);
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, "dex.mpk", image, sizeof image) == MOTECH_OK);
    set_card(1, "dex.mpk");
    TEST_CHECK(IN_PfsInit(1) == 0);
    TEST_CHECK(IN_PakWrite(1, 90, block) == MOTECH_OK && IN_PakFlush(1) == MOTECH_OK);
    size_t size = 0;
    const uint8_t *file = InTest_File("dex.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_DEX_BYTES && file[IN_CPAK_DEX_MAGIC_BYTES + 5] == 0x77);
    TEST_CHECK(file[IN_CPAK_DEX_HEADER + 90 * 32] == 0x5A);
}

/**
 * Live reload picks up a newly replaced card file at the exact same path with zero restart.
 */
static void live_reload_replaces_in_place(void)
{
    static uint8_t card_a[IN_CPAK_BYTES];
    static uint8_t card_b[IN_CPAK_BYTES];
    uint8_t got[32] = {0};
    IN_CpakFormat(card_a);
    IN_CpakFormat(card_b);
    memset(card_a + (size_t)50 * 32, 0x33, 32);
    memset(card_b + (size_t)50 * 32, 0xCC, 32);

    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, "hot.mpk", card_a, sizeof card_a) == MOTECH_OK);
    set_card(0, "hot.mpk");
    TEST_CHECK(IN_PakRead(0, 50, got) == MOTECH_OK && got[0] == 0x33);

    /* Replace the exact same file path on disk and live-reload without changing in_pak1 or restarting. */
    TEST_CHECK(fs->write(fs->self, "hot.mpk", card_b, sizeof card_b) == MOTECH_OK);
    TEST_CHECK(IN_PakReload(0) == MOTECH_OK);
    TEST_CHECK(IN_PakRead(0, 50, got) == MOTECH_OK && got[0] == 0xCC);
    TEST_CHECK(IN_PakReload(-1) == MOTECH_ERR_INVALID);
}

static MoTechFs folder_fs;
static const MoTechFs *file_fs;
static int folder_reads;

/** Names one path a folder, over the memory file system, which holds none. */
static MoTechFsKind kind_with_folder(void *self, const char *path)
{
    return !strcmp(path, "folder") ? MOTECH_FS_DIR : file_fs->kind(self, path);
}

/** Counts the reads of the folder and passes every other one on. */
static int read_with_folder(void *self, const char *path, size_t max, void **data, size_t *size)
{
    folder_reads += !strcmp(path, "folder");
    return file_fs->read(self, path, max, data, size);
}

/**
 * One check tells an empty slot, a sound card, and a folder or a file that is no card apart. A folder is never read or written.
 */
static void health_names_what_a_slot_holds(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t block[32];
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    file_fs = motech_engine_fs(InTest_Engine());
    folder_fs = *file_fs;
    folder_fs.kind = kind_with_folder;
    folder_fs.read = read_with_folder;
    TEST_CHECK(IN_PakInit(cvars, &folder_fs) == MOTECH_OK);
    set_card(0, "folder");
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_UNUSABLE && !IN_PakPresent(0) && IN_PakReload(0) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_PakRead(0, 0, block) == MOTECH_ERR_NOT_FOUND && folder_reads == 0 && !InTest_File("folder", &(size_t){0}));
    set_card(0, "");
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_ABSENT && IN_PakCheck(-1) == IN_PAK_ABSENT && IN_PakCheck(IN_PAK_SLOTS) == IN_PAK_ABSENT);

    /* One id block and one index table are enough. A card that lost every one of either kind is there but not usable. */
    IN_CpakFormat(image);
    memset(image + 0x20, 0, 32);
    image[IN_CPAK_PAGE + 1] ^= 1u;
    TEST_CHECK(IN_CpakOk(image) && IN_CpakIdFind(image) == 0x60);
    image[2 * IN_CPAK_PAGE + 1] ^= 1u;
    TEST_CHECK(!IN_CpakOk(image) && !IN_CpakOk(nullptr) && !IN_CpakIndexOk(nullptr) && IN_CpakIdFind(nullptr) == -1);
    TEST_CHECK(file_fs->write(file_fs->self, "hot.mpk", image, sizeof image) == MOTECH_OK);
    set_card(0, "hot.mpk");
    TEST_CHECK(IN_PakReload(0) == MOTECH_ERR_NOT_FOUND && IN_PakCheck(0) == IN_PAK_UNUSABLE && IN_PakPresent(0));
    IN_CpakFormat(image);
    TEST_CHECK(file_fs->write(file_fs->self, "hot.mpk", image, sizeof image) == MOTECH_OK);
    TEST_CHECK(IN_PakReload(0) == MOTECH_OK && IN_PakCheck(0) == IN_PAK_READY);
    TEST_CHECK(IN_PakInit(cvars, file_fs) == MOTECH_OK);
}

/**
 * Runs the pak tests in order, since each builds on the cards the one before made.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT);
    new_card_round_trips();
    refusals_are_named();
    notes_round_trip();
    dexdrive_keeps_its_header();
    live_reload_replaces_in_place();
    health_names_what_a_slot_holds();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak passed\n");
    return 0;
}

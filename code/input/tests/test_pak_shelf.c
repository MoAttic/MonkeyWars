/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks over an in memory file system: a slot that was never given a pak
 * shares the one of the first player, players on one pak share one card, an unplugged player writes nothing, and a pak that
 * cannot be used leaves the one that was in.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_life.h"
#include "in_pak.h"
#include "in_pak_shelf.h"
#include "in_plugin.h"
#include "in_test_support.h"

/**
 * Gives the path in the slot of a player.
 * @param player Zero based player.
 * @return The value of its cvar.
 */
static const char *path_of_slot(int player)
{
    char name[16];
    TEST_CHECK(snprintf(name, sizeof name, "in_pak%d", player + 1) > 0);
    const MoTechCvar *held = motech_cvar_find(motech_engine_cvars(InTest_Engine()), name);
    TEST_CHECK(held && held->string);
    return held->string;
}

/** Nothing works on a shelf that is not open, and a shelf needs all it is given. */
static void closed_shelf_refuses(void)
{
    IN_PakShelfFile files[1];
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(IN_PakShelfList(files, 1) == MOTECH_ERR_INVALID && !IN_PakShelfPath(0)[0]);
    TEST_CHECK(IN_PakShelfPlug(0, "a.mpk") == MOTECH_ERR_INVALID && IN_PakShelfUnplug(0) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(nullptr, motech_engine_fs(engine), "saves") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), nullptr, "saves") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "") == MOTECH_ERR_INVALID);
}

/** A slot that was never given a pak shares the one of the first player. One that names a pak or is unplugged stays. */
static void empty_slots_share_the_first_pak(void)
{
    MoTechEngine *engine = InTest_Engine();
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    TEST_CHECK(motech_cvar_set(cvars, "in_pak2", "saves/own.mpk") == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(cvars, "in_pak3", IN_PAK_UNPLUGGED) == MOTECH_OK);
    TEST_CHECK(IN_PakShelfOpen(cvars, motech_engine_fs(engine), "saves") == MOTECH_OK);
    TEST_CHECK(!strcmp(path_of_slot(0), "saves/controller-pak-1.mpk") && !strcmp(path_of_slot(1), "saves/own.mpk"));
    TEST_CHECK(!strcmp(path_of_slot(2), IN_PAK_UNPLUGGED) && !IN_PakShelfPath(2)[0] && !IN_PakShelfPath(-1)[0]);
    TEST_CHECK(IN_PakCheck(2) == IN_PAK_ABSENT && IN_PakCheck(1) == IN_PAK_READY && !IN_PakShared(0, 1) && !IN_PakShared(2, 2));
    for (int player = 3; player < IN_PAK_SLOTS; ++player)
        TEST_CHECK(IN_PakCheck(player) == IN_PAK_READY && IN_PakShared(0, player));
}

/** The listing holds the paks of the folder in order and nothing else. */
static void shelf_lists_its_paks(void)
{
    static const uint8_t noise[16] = {0};
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    IN_PakShelfFile files[IN_PAK_SHELF_FILES];
    TEST_CHECK(fs->write(fs->self, "saves/note.txt", noise, sizeof noise) == MOTECH_OK);
    TEST_CHECK(fs->write(fs->self, "saves/A.MPK", noise, sizeof noise) == MOTECH_OK);
    TEST_CHECK(IN_PakShelfList(files, IN_PAK_SHELF_FILES) == 3);
    TEST_CHECK(!strcmp(files[0].path, "saves/A.MPK") && !strcmp(files[2].path, "saves/own.mpk"));
    TEST_CHECK(IN_PakShelfList(files, 2) == 2 && IN_PakShelfList(files, 0) == MOTECH_ERR_INVALID);
}

/** Players on one pak read what any of them writes, and a save of one never takes back the write of another. */
static void shared_pak_is_one_card(void)
{
    uint8_t block[IN_PAK_BLOCK_BYTES], other[IN_PAK_BLOCK_BYTES], read[IN_PAK_BLOCK_BYTES];
    size_t size = 0;
    memset(block, 0x3C, sizeof block);
    memset(other, 0x4D, sizeof other);
    TEST_CHECK(IN_PakWrite(0, 900, block) == MOTECH_OK && IN_PakWrite(7, 901, other) == MOTECH_OK);
    TEST_CHECK(IN_PakRead(4, 900, read) == MOTECH_OK && !memcmp(read, block, sizeof read));
    TEST_CHECK(IN_PakFlush(1) == MOTECH_OK);
    const uint8_t *file = InTest_File("saves/controller-pak-1.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && !memcmp(file + (size_t)900 * IN_PAK_BLOCK_BYTES, block, sizeof block) &&
               !memcmp(file + (size_t)901 * IN_PAK_BLOCK_BYTES, other, sizeof other));
    /* One who leaves with a change still in memory leaves it to the others. */
    TEST_CHECK(IN_PakWrite(5, 902, other) == MOTECH_OK && IN_PakShelfUnplug(5) == MOTECH_OK && IN_PakCheck(5) == IN_PAK_ABSENT);
    TEST_CHECK(IN_PakRead(0, 902, read) == MOTECH_OK && !memcmp(read, other, sizeof read));
    TEST_CHECK(IN_PakWrite(5, 902, block) == MOTECH_ERR_NOT_FOUND && IN_PakPresent(6) && !IN_PakPresent(5));
    TEST_CHECK(IN_PakShelfPlug(5, "saves/controller-pak-1.mpk") == MOTECH_OK && IN_PakShared(5, 0));
}

/** A refused pak leaves the one that was in, and a change of the pak that leaves is saved first. */
static void refused_pak_leaves_the_old_one(void)
{
    uint8_t block[IN_PAK_BLOCK_BYTES];
    size_t size = 0;
    memset(block, 0x3C, sizeof block);
    TEST_CHECK(IN_PakShelfPlug(0, "saves/A.MPK") == MOTECH_ERR_FORMAT && !strcmp(path_of_slot(0), "saves/controller-pak-1.mpk"));
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_READY && IN_PakShared(0, 7));
    TEST_CHECK(IN_PakShelfPlug(IN_PAK_SLOTS, "a.mpk") == MOTECH_ERR_INVALID && IN_PakShelfPlug(0, "") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfUnplug(-1) == MOTECH_ERR_INVALID && IN_PakShelfUnplug(IN_PAK_SLOTS) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakWrite(1, 1000, block) == MOTECH_OK && IN_PakShelfPlug(1, "saves/new.mpk") == MOTECH_OK);
    const uint8_t *file = InTest_File("saves/own.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && !memcmp(file + (size_t)1000 * IN_PAK_BLOCK_BYTES, block, sizeof block));
    TEST_CHECK(IN_PakRead(1, 1000, block) == MOTECH_OK && block[0] != 0x3C && InTest_File("saves/new.mpk", &size));
}

/**
 * Runs the shelf tests in order.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(IN_Plugin().kind == MOTECH_PLUGIN_INPUT);
    closed_shelf_refuses();
    empty_slots_share_the_first_pak();
    shelf_lists_its_paks();
    shared_pak_is_one_card();
    refused_pak_leaves_the_old_one();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak shelf passed\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shelf of Controller Paks over an in memory file system: every slot has a pak once the shelf opens, a new pak
 * takes a free name, and a pak that cannot be used or is in another controller leaves the one that was in.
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
    TEST_CHECK(IN_PakShelfList(files, 1) == MOTECH_ERR_INVALID && IN_PakShelfHolder("a.mpk") == -1);
    TEST_CHECK(IN_PakShelfPlug(0, "a.mpk") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(nullptr, motech_engine_fs(engine), "saves") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), nullptr, "saves") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "") == MOTECH_ERR_INVALID);
}

/** An empty slot gets a pak of its own, and a slot that names one keeps it. */
static void every_slot_gets_a_pak(void)
{
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(engine), "in_pak2", "saves/controller-pak-1.mpk") == MOTECH_OK);
    TEST_CHECK(IN_PakShelfOpen(motech_engine_cvars(engine), motech_engine_fs(engine), "saves") == MOTECH_OK);
    TEST_CHECK(!strcmp(path_of_slot(0), "saves/controller-pak-5.mpk") && !strcmp(path_of_slot(1), "saves/controller-pak-1.mpk"));
    TEST_CHECK(!strcmp(path_of_slot(2), "saves/controller-pak-3.mpk") && !strcmp(path_of_slot(3), "saves/controller-pak-4.mpk"));
    for (int player = 0; player < 4; ++player)
        TEST_CHECK(IN_PakCheck(player) == IN_PAK_READY);
}

/** The listing holds the paks of the folder in order and nothing else. */
static void shelf_lists_its_paks(void)
{
    static const uint8_t noise[16] = {0};
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    IN_PakShelfFile files[IN_PAK_SHELF_FILES];
    TEST_CHECK(fs->write(fs->self, "saves/note.txt", noise, sizeof noise) == MOTECH_OK);
    TEST_CHECK(fs->write(fs->self, "saves/A.MPK", noise, sizeof noise) == MOTECH_OK);
    TEST_CHECK(IN_PakShelfList(files, IN_PAK_SHELF_FILES) == 5);
    TEST_CHECK(!strcmp(files[0].path, "saves/A.MPK") && !strcmp(files[4].path, "saves/controller-pak-5.mpk"));
    TEST_CHECK(IN_PakShelfList(files, 2) == 2 && IN_PakShelfList(files, 0) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakShelfHolder("saves/controller-pak-3.mpk") == 2 && IN_PakShelfHolder("saves/A.MPK") == -1);
}

/** A refused pak leaves the one that was in, and a change of the pak that leaves is saved first. */
static void refused_pak_leaves_the_old_one(void)
{
    uint8_t block[IN_PAK_BLOCK_BYTES];
    size_t size = 0;
    memset(block, 0x3C, sizeof block);
    TEST_CHECK(IN_PakShelfPlug(0, "saves/A.MPK") == MOTECH_ERR_FORMAT && !strcmp(path_of_slot(0), "saves/controller-pak-5.mpk"));
    TEST_CHECK(IN_PakCheck(0) == IN_PAK_READY);
    TEST_CHECK(IN_PakShelfPlug(0, path_of_slot(1)) == MOTECH_ERR_CONTRACT && IN_PakShelfPlug(4, "a.mpk") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakWrite(0, 1000, block) == MOTECH_OK);
    TEST_CHECK(IN_PakShelfPlug(0, "saves/controller-pak-2.mpk") == MOTECH_OK); /* a path with no file is a new pak */
    TEST_CHECK(!strcmp(path_of_slot(0), "saves/controller-pak-2.mpk") && IN_PakCheck(0) == IN_PAK_READY);
    const uint8_t *file = InTest_File("saves/controller-pak-5.mpk", &size);
    TEST_CHECK(file && size == IN_CPAK_BYTES && !memcmp(file + (size_t)1000 * IN_PAK_BLOCK_BYTES, block, sizeof block));
    TEST_CHECK(IN_PakRead(0, 1000, block) == MOTECH_OK && block[0] != 0x3C);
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
    every_slot_gets_a_pak();
    shelf_lists_its_paks();
    refused_pak_leaves_the_old_one();
    IN_Shutdown();
    InTest_Destroy();
    printf("controller pak shelf passed\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The store of an automatic run: it shows none of the saved players on the disk, takes none of its writes to the disk,
 * and answers as the file seam of the engine does.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_runner.h"
#include "in_test_support.h"
#include "motech/status.h"

static int names;

static int count_name(void *user, const char *name)
{
    (void)user;
    TEST_CHECK(strcmp(name, "one.mpk") == 0 || strcmp(name, "two") == 0);
    ++names;
    return 0;
}

/** Reads a file of the store and checks its words. */
static void holds(const MoTechFs *store, const char *path, const char *words)
{
    void *data = nullptr;
    size_t size = 0;
    TEST_CHECK(store->read(store->self, path, 64, &data, &size) == MOTECH_OK);
    TEST_CHECK(size == strlen(words) && strcmp(data, words) == 0);
    free(data);
}

int main(void)
{
    const MoTechFs *disk = motech_engine_fs(InTest_Engine());
    TEST_CHECK(disk->mkdir(disk->self, "saves") == MOTECH_OK);
    TEST_CHECK(disk->write(disk->self, "saves/player.mpk", "kept", 4) == MOTECH_OK);

    /* Outside an automatic run the player's own files are used. */
    TEST_CHECK(IN_RunnerStore(disk) == disk);
    TEST_CHECK(IN_RunnerBegin(nullptr) == MOTECH_OK);
    const MoTechFs *store = IN_RunnerStore(disk);
    TEST_CHECK(store != disk && IN_RunnerStore(disk) == store);

    /* It starts blank, whatever the disk holds, and writes nothing there. */
    TEST_CHECK(store->kind(store->self, "saves/player.mpk") == MOTECH_FS_MISSING);
    void *data = nullptr;
    size_t size = 0;
    TEST_CHECK(store->read(store->self, "saves/player.mpk", 64, &data, &size) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(store->list(store->self, "saves", count_name, nullptr) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(motech_fs_mkdirs(store, "saves/two") == MOTECH_OK);
    TEST_CHECK(store->kind(store->self, "saves") == MOTECH_FS_DIR);
    TEST_CHECK(store->write(store->self, "saves/one.mpk", "first", 5) == MOTECH_OK);
    size_t on_disk = 0;
    TEST_CHECK(InTest_File("saves/one.mpk", &on_disk) == nullptr);

    /* What a run writes it reads again. */
    holds(store, "saves/one.mpk", "first");
    TEST_CHECK(store->write_private(store->self, "saves/one.mpk", "second", 6) == MOTECH_OK);
    holds(store, "saves/one.mpk", "second");
    TEST_CHECK(store->read(store->self, "saves/one.mpk", 5, &data, &size) == MOTECH_ERR_FORMAT);
    TEST_CHECK(store->read(store->self, "saves", 64, &data, &size) == MOTECH_ERR_IO);
    TEST_CHECK(store->write(store->self, "saves/two", "x", 1) == MOTECH_ERR_IO);
    TEST_CHECK(store->mkdir(store->self, "saves/one.mpk") == MOTECH_ERR_IO);
    TEST_CHECK(store->list(store->self, "saves", count_name, nullptr) == 0 && names == 2);

    TEST_CHECK(store->move(store->self, "saves/none", "saves/other") == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(store->write(store->self, "saves/new", "third", 5) == MOTECH_OK);
    TEST_CHECK(store->move(store->self, "saves/new", "saves/one.mpk") == MOTECH_OK);
    holds(store, "saves/one.mpk", "third");
    TEST_CHECK(store->kind(store->self, "saves/new") == MOTECH_FS_MISSING);

    TEST_CHECK(store->remove_all(store->self, "") == MOTECH_ERR_INVALID);
    TEST_CHECK(store->remove_all(store->self, "saves") == MOTECH_OK);
    TEST_CHECK(store->kind(store->self, "saves") == MOTECH_FS_MISSING);
    TEST_CHECK(store->kind(store->self, "saves/one.mpk") == MOTECH_FS_MISSING);
    TEST_CHECK(disk->kind(disk->self, "saves/player.mpk") == MOTECH_FS_FILE);

    InTest_Destroy();
    return 0;
}

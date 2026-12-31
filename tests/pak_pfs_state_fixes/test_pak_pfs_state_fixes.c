/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A refused Controller Pak path is logged once per value, and a failed file system init
 * leaves the player uninitialised.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_cpak.h"
#include "in_log.h"
#include "in_pak.h"
#include "in_pfs.h"
#include "in_test_support.h"
#include "qcommon/com_format.h"

static int errors;
static int failures;

/* Every check runs, so one run reports every fault. */
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #condition);             \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

/** Counts the error lines in place of the host log. */
void IN_Log(int level, const char *format, ...) {
    (void)format;
    if (level == MOTECH_LOG_ERROR)
        ++errors;
}

/**
 * Points a player at a card file.
 * @param player Zero based player.
 * @param path File name, empty for none.
 */
static void set_card(int player, const char *path) {
    char name[16];
    Com_Text(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
}

/**
 * Asks for a card many times and counts the error lines that made.
 * @param player Zero based player with a refused path.
 * @return The number of error lines.
 */
static int errors_of_polls(int player) {
    const int before = errors;
    for (int i = 0; i < 100; ++i)
        CHECK(!IN_PakPresent(player) && !IN_PakImage(player));
    return errors - before;
}

/**
 * An over long path is reported once, and again only after the value changes.
 */
static void long_path_is_logged_once(void) {
    static char first[600];
    static char second[600];
    memset(first, 'a', sizeof first - 1);
    memset(second, 'b', sizeof second - 1);

    set_card(1, first);
    CHECK(errors_of_polls(1) == 1);
    set_card(1, second);
    CHECK(errors_of_polls(1) == 1);
    set_card(1, "");
    CHECK(errors_of_polls(1) == 0);
    set_card(1, second);
    CHECK(errors_of_polls(1) == 1);
    set_card(1, "short.mpk");
    CHECK(IN_PakPresent(1));
    set_card(1, second);
    CHECK(errors_of_polls(1) == 1);
}

/**
 * A second init that fails takes back what the first one gave.
 */
static void failed_init_leaves_the_player_uninitialised(void) {
    static const uint8_t zeros[IN_CPAK_BYTES];
    uint8_t name[16] = {1};
    uint8_t ext[4] = {0};
    uint8_t block[32] = {0};
    int32_t file_no = -1;
    int32_t bytes = 0;
    IN_PfsState state;
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    TEST_CHECK(fs->write(fs->self, "zeros.mpk", zeros, sizeof zeros) == MOTECH_OK);

    set_card(0, "good.mpk");
    CHECK(IN_PfsInit(0) == 0);
    set_card(0, "zeros.mpk");
    CHECK(IN_PfsInit(0) == PFS_ERR_ID_FATAL);
    CHECK(IN_PfsFreeBytes(0, &bytes) == PFS_ERR_INVALID);
    CHECK(IN_PfsAllocateFile(0, 1, 2, name, ext, 256, &file_no) == PFS_ERR_INVALID);
    CHECK(IN_PfsFileState(0, 0, &state) == PFS_ERR_INVALID);
    CHECK(IN_PfsFindFile(0, 1, 2, name, ext, &file_no) == PFS_ERR_INVALID);
    CHECK(IN_PfsDeleteFile(0, 1, 2, name, ext) == PFS_ERR_INVALID);
    CHECK(IN_PfsReadWriteFile(0, 0, 0, 0, 32, block) == PFS_ERR_INVALID);

    /* A card that left fails the init too. */
    set_card(0, "good.mpk");
    CHECK(IN_PfsInit(0) == 0);
    set_card(0, "");
    CHECK(IN_PfsInit(0) == PFS_ERR_NOPACK);
    set_card(0, "good.mpk");
    CHECK(IN_PfsFreeBytes(0, &bytes) == PFS_ERR_INVALID);
}

int main(void) {
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine &&
               IN_PakInit(motech_engine_cvars(engine), motech_engine_fs(engine)) == MOTECH_OK);
    long_path_is_logged_once();
    failed_init_leaves_the_player_uninitialised();
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    InTest_Destroy();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}

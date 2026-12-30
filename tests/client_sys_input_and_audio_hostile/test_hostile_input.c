/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Binds, labels, the touch bridge, the Controller Pak store and its file system, and rig
 * scripts against bad input. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_control_labels.h"
#include "in_cpak.h"
#include "in_keymap.h"
#include "in_pak.h"
#include "in_pakfmt.h"
#include "in_pfs.h"
#include "in_rig.h"
#include "in_test_support.h"
#include "in_touch.h"
#include "motech/status.h"

#include "../test_text.h"
#include "hostile.h"

enum { COMPANY = 0x3031, GAME = 0x4E525745 };

static void labels_refuse_what_no_page_lists(void) {
    const int bad[] = {INT_MIN, -1, IN_BIND_CATEGORY_COUNT, INT_MAX};
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    for (size_t i = 0; i < 4; ++i) {
        CHECK(IN_CategoryLabel(bad[i]) == nullptr);
        CHECK(IN_CategoryRows(bad[i], rows) == 0);
    }
    const int targets[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < 4; ++i) {
        for (int kind = IN_BIND_KIND_GAME; kind <= IN_BIND_KIND_COMMAND; ++kind) {
            const IN_BindRow row = {.kind = (IN_BindKind)kind, .target = targets[i]};
            CHECK(IN_BindRowLabel(row) == nullptr && IN_BindRowCommand(row) == nullptr);
        }
    }
    CHECK(IN_BindRowLabel((IN_BindRow){.kind = IN_BIND_KIND_MENU, .target = IN_MENU_COUNT}) == nullptr);
    CHECK(IN_BindRowLabel((IN_BindRow){.kind = IN_BIND_KIND_COMMAND, .target = IN_COMMAND_COUNT}) == nullptr);
    for (int category = 0; category < IN_BIND_CATEGORY_COUNT; ++category) {
        const int count = IN_CategoryRows(category, rows);
        CHECK(count > 0 && count <= IN_BINDING_PAGE_ROWS);
        for (int i = 0; i < count; ++i)
            CHECK(IN_BindRowLabel(rows[i]) != nullptr);
    }
}

static void binds_refuse_unknown_keys_and_targets(void) {
    CHECK(IN_KeymapInit() == MOTECH_OK);
    CHECK(IN_KeymapInit() == MOTECH_OK);
    const int codes[] = {INT_MIN, -1, 0, 100000, INT_MAX};
    for (size_t i = 0; i < 5; ++i)
        CHECK(IN_KeymapKeyCode(codes[i]) == 0 && IN_KeymapMouseCode(codes[i]) == 0);
    CHECK(IN_KeymapName(IN_KeymapNameCount()) == nullptr && IN_KeymapName(SIZE_MAX) == nullptr);
    CHECK(IN_KeymapMenuPadKeys(INT_MIN) == 0 && IN_KeymapMenuPadKeys(IN_MENU_COUNT) == 0);

    MoTechConfig *config = motech_engine_config(InTest_Engine());
    CHECK(config != nullptr);
    static const char *const keys[] = {"", "nokey", "mouse99", "pad99", "pad-1", "w w", "\x80"};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        CHECK(IN_KeymapAssign(config, keys[i], 0, IN_ACT_A) < 0);
        CHECK(IN_KeymapAssignMenu(config, keys[i], IN_MENU_UP) < 0);
        CHECK(IN_KeymapRelease(config, keys[i], 0, IN_ACT_A) < 0);
    }
    const int bad[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < 4; ++i) {
        CHECK(IN_KeymapAssign(config, "w", 0, bad[i]) == MOTECH_ERR_INVALID);
        CHECK(IN_KeymapAssignMenu(config, "w", bad[i]) == MOTECH_ERR_INVALID);
    }
    CHECK(IN_KeymapAssign(config, "w", IN_PLAYERS * 100, IN_ACT_A) == MOTECH_ERR_INVALID);
    CHECK(IN_KeymapAssign(config, "w", IN_PLAYER_ANY, IN_ACT_A) == MOTECH_ERR_INVALID);

    /* The config or the keymap may refuse a long bind, and neither ever overruns. */
    char command[600];
    for (size_t length = 7; length < sizeof command; length += 7) {
        for (size_t at = 0; at < length; at += 7)
            memcpy(command + at, "+junk; ", 7);
        command[length] = '\0';
        if (motech_config_bind(config, "w", command) < 0)
            continue;
        char before[sizeof command];
        Test_Text(before, sizeof before, "%s", motech_config_binding(config, "w"));
        if (IN_KeymapAssign(config, "w", 0, IN_ACT_A) < 0)
            CHECK(strcmp(motech_config_binding(config, "w"), before) == 0);
    }
    CHECK(motech_config_bind(config, "w", ";;; ;  ;") >= 0);
    CHECK(IN_KeymapAssign(config, "w", 0, IN_ACT_A) == MOTECH_OK);
    CHECK(IN_KeymapRelease(config, "w", 0, IN_ACT_A) == MOTECH_OK);
    CHECK(IN_KeymapRelease(config, "w", 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND);
    CHECK(IN_KeymapFactory(config) == MOTECH_OK);
    const uint64_t signature = IN_KeymapSignature(config);
    CHECK(IN_KeymapFactory(config) == MOTECH_OK && IN_KeymapSignature(config) == signature);
    const char *names[2] = {nullptr, nullptr};
    CHECK(IN_KeymapKeysFor(config, 0, IN_ACT_STICK_UP, names, 0) == 0 && names[0] == nullptr);
    CHECK(IN_KeymapMenuKeysFor(config, IN_MENU_CONFIRM, names, 1) == 1 && names[1] == nullptr);
    CHECK(IN_KeymapKeysFor(config, INT_MAX, INT_MAX, names, 2) == 0);
}

static void touch_refuses_broken_surfaces_and_samples(void) {
    const float bad[] = {NAN, INFINITY, -INFINITY, 0.0f, -0.0f, -1.0f};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        CHECK(IN_TouchSurface(bad[i], 100.0f) == MOTECH_ERR_INVALID);
        CHECK(IN_TouchSurface(100.0f, bad[i]) == MOTECH_ERR_INVALID);
    }
    const float sizes[][2] = {
        {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    for (size_t i = 0; i < 4; ++i)
        CHECK(IN_TouchSurface(sizes[i][0], sizes[i][1]) == MOTECH_OK);
    /* The bridge is off without its cvar: every sample is taken and dropped. */
    for (int cycle = 0; cycle < 200; ++cycle) {
        CHECK(IN_TouchFinger(UINT32_MAX, NAN, INFINITY, true) == MOTECH_OK);
        CHECK(IN_TouchFinger(0, -FLT_MAX, FLT_TRUE_MIN, false) == MOTECH_OK);
        IN_TouchReset();
    }
    CHECK(!IN_TouchEvent(nullptr));
    SDL_Event event = {0};
    event.type = SDL_EVENT_KEY_DOWN;
    CHECK(!IN_TouchEvent(&event));
    event.type = SDL_EVENT_FINGER_DOWN;
    event.tfinger.fingerID = UINT64_MAX;
    event.tfinger.windowID = UINT32_MAX;
    CHECK(IN_TouchEvent(&event));
}

static void packets_of_noise_are_left_alone(void) {
    uint32_t state = 21;
    for (int round = 0; round < 300; ++round) {
        uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
        uint8_t record[IN_PAKFMT_CONTROL_BYTES];
        for (size_t i = 0; i < sizeof packet; ++i)
            packet[i] = (uint8_t)hostile_next(&state);
        for (size_t i = 0; i < sizeof record; ++i)
            record[i] = (uint8_t)hostile_next(&state);
        uint8_t *a = hostile_exact(packet, sizeof packet);
        uint8_t *b = hostile_exact(record, sizeof record);
        if (in_pakfmt_players_decode(a) == IN_PAKFMT_BAD)
            CHECK(memcmp(a, packet, sizeof packet) == 0);
        if (in_pakfmt_control_decode(b) == IN_PAKFMT_BAD)
            CHECK(memcmp(b, record, sizeof record) == 0);
        in_pakfmt_players_encode(a);
        CHECK(in_pakfmt_players_decode(a) == IN_PAKFMT_CART);
        in_pakfmt_control_encode(b);
        CHECK(in_pakfmt_control_decode(b) == IN_PAKFMT_CART);
        free(a);
        free(b);
    }
    CHECK(in_pakfmt_crc32(nullptr, 0, 7) == in_pakfmt_crc32(nullptr, 0, 7));
}

static int insert(int player, const char *path, const void *bytes, size_t size) {
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    CHECK(fs->write(fs->self, path, bytes, size) == MOTECH_OK);
    char name[16];
    Test_Text(name, sizeof name, "in_pak%d", player + 1);
    CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, path) == MOTECH_OK);
    return IN_PakReload(player);
}

static void card_store_refuses_bad_players_blocks_and_files(void) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    CHECK(IN_PakInit(nullptr, motech_engine_fs(InTest_Engine())) == MOTECH_ERR_INVALID);
    CHECK(IN_PakInit(cvars, nullptr) == MOTECH_ERR_INVALID);
    const MoTechFs hollow = {0};
    CHECK(IN_PakInit(cvars, &hollow) == MOTECH_ERR_INVALID);
    CHECK(IN_PakInit(cvars, motech_engine_fs(InTest_Engine())) == MOTECH_OK);
    uint8_t block[IN_PAK_BLOCK_BYTES] = {0};
    const int players[] = {INT_MIN, -1, IN_PAK_SLOTS, INT_MAX};
    for (size_t i = 0; i < 4; ++i) {
        CHECK(!IN_PakPresent(players[i]) && IN_PakImage(players[i]) == nullptr);
        CHECK(IN_PakRead(players[i], 0, block) == MOTECH_ERR_INVALID);
        CHECK(IN_PakWrite(players[i], 0, block) == MOTECH_ERR_INVALID);
        CHECK(IN_PakReload(players[i]) == MOTECH_ERR_INVALID);
        CHECK(IN_PakCommit(players[i], 0, 0) == MOTECH_ERR_NOT_FOUND);
        CHECK(IN_PfsStatus(players[i]) == PFS_ERR_NOPACK);
        CHECK(IN_PfsInit(players[i]) == PFS_ERR_NOPACK);
        CHECK(IN_PfsMotor(players[i], 1) == PFS_ERR_INVALID);
    }
    CHECK(IN_PakRead(0, 0, block) == MOTECH_ERR_NOT_FOUND);
    CHECK(IN_PakRead(0, IN_PAK_BLOCKS, block) == MOTECH_ERR_INVALID);
    CHECK(IN_PakRead(0, 0, nullptr) == MOTECH_ERR_INVALID);
    CHECK(IN_PakWrite(0, UINT32_MAX, block) == MOTECH_ERR_INVALID);
    CHECK(IN_PakWrite(0, 0, nullptr) == MOTECH_ERR_INVALID);

    static uint8_t big[IN_CPAK_DEX_BYTES + 2];
    const size_t wrong[] = {
        0, 1, IN_CPAK_BYTES - 1, IN_CPAK_BYTES + 1, IN_CPAK_DEX_BYTES, IN_CPAK_DEX_BYTES + 2};
    for (size_t i = 0; i < sizeof wrong / sizeof *wrong; ++i)
        CHECK(insert(0, "wrong.mpk", big, wrong[i]) == MOTECH_ERR_NOT_FOUND);
    char path[700];
    memset(path, 'p', sizeof path - 1);
    path[sizeof path - 1] = '\0';
    CHECK(motech_cvar_set(cvars, "in_pak1", path) == MOTECH_OK);
    CHECK(IN_PakReload(0) == MOTECH_ERR_NOT_FOUND);

    static uint8_t image[IN_CPAK_BYTES];
    IN_CpakFormat(image);
    CHECK(insert(0, "good.mpk", image, sizeof image) == MOTECH_OK);
    CHECK(IN_PakCommit(0, IN_CPAK_BYTES, 0) == MOTECH_OK);
    CHECK(IN_PakCommit(0, IN_CPAK_BYTES, 1) == MOTECH_ERR_INVALID);
    CHECK(IN_PakCommit(0, 1, UINT32_MAX) == MOTECH_ERR_INVALID);
    CHECK(IN_PakCommit(0, UINT32_MAX, 1) == MOTECH_ERR_INVALID);
    CHECK(IN_PakRead(0, IN_PAK_BLOCKS - 1, block) == MOTECH_OK);
    for (int cycle = 0; cycle < 20; ++cycle) {
        CHECK(IN_PakWrite(0, IN_PAK_BLOCKS - 1, block) == MOTECH_OK);
        CHECK(IN_PakFlush(cycle % 2) == MOTECH_OK);
        CHECK(IN_PakShutdown() == MOTECH_OK);
        CHECK(IN_PakShutdown() == MOTECH_OK);
        CHECK(IN_PakPresent(0));
    }
}

static void note_calls_refuse_bad_arguments(void) {
    static uint8_t image[IN_CPAK_BYTES];
    static const uint8_t name[16] = {1};
    static const uint8_t ext[4] = {2};
    IN_CpakFormat(image);
    CHECK(insert(1, "notes.mpk", image, sizeof image) == MOTECH_OK);
    CHECK(IN_PfsInit(1) == 0);
    int32_t file = -1;
    const int sizes[] = {INT_MIN, -32, 0, 1, 31, 33};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i)
        CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, name, ext, sizes[i], &file) == PFS_ERR_INVALID);
    CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, name, ext, INT_MAX - 31, &file) ==
          PFS_ERR_DATA_FULL);
    CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, name, ext, 32, nullptr) == PFS_ERR_INVALID);
    CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, name, ext, 32, &file) == 0);
    CHECK(IN_PfsAllocateFile(1, COMPANY, GAME, name, ext, 32, &file) == PFS_ERR_EXIST);
    uint8_t block[32] = {0};
    const int offsets[] = {INT_MIN, -32, 1, 256, INT_MAX - 31};
    for (size_t i = 0; i < sizeof offsets / sizeof *offsets; ++i)
        CHECK(IN_PfsReadWriteFile(1, file, 0, offsets[i], 32, block) == PFS_ERR_INVALID);
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i)
        CHECK(IN_PfsReadWriteFile(1, file, 0, 0, sizes[i], block) == PFS_ERR_INVALID);
    CHECK(IN_PfsReadWriteFile(1, file, 0, INT_MAX - 31, INT_MAX - 31, block) == PFS_ERR_INVALID);
    CHECK(IN_PfsReadWriteFile(1, file, 0, 0, 32, nullptr) == PFS_ERR_INVALID);
    CHECK(IN_PfsReadWriteFile(1, -1, 0, 0, 32, block) == PFS_ERR_INVALID);
    CHECK(IN_PfsReadWriteFile(1, IN_CPAK_NOTES, 0, 0, 32, block) == PFS_ERR_INVALID);
    IN_PfsState state;
    CHECK(IN_PfsFileState(1, INT_MIN, &state) == PFS_ERR_INVALID);
    CHECK(IN_PfsFileState(1, INT_MAX, &state) == PFS_ERR_INVALID);
    CHECK(IN_PfsFileState(1, file, nullptr) == PFS_ERR_INVALID);
    CHECK(IN_PfsFreeBytes(1, nullptr) == PFS_ERR_INVALID);
    CHECK(IN_PfsFindFile(1, COMPANY, GAME, name, ext, nullptr) == PFS_ERR_INVALID);
    CHECK(IN_PfsFindFile(1, 0, 0, nullptr, nullptr, &file) == PFS_ERR_INVALID);
    CHECK(IN_PfsDeleteFile(1, COMPANY, GAME, name, ext) == 0);
    CHECK(IN_PfsDeleteFile(1, COMPANY, GAME, name, ext) == PFS_ERR_INVALID);
}

/* Cards with a sound id area and checksums that hold over noise in the index and the notes: every
 * chain, note and size the calls read comes from the noise. */
static void note_calls_survive_noisy_cards(void) {
    static uint8_t image[IN_CPAK_BYTES];
    uint32_t state = 77;
    for (int round = 0; round < 400; ++round) {
        IN_CpakFormat(image);
        uint8_t *index = image + IN_CPAK_PAGE;
        for (size_t i = IN_CPAK_FIRST_DATA_PAGE; i < IN_CPAK_PAGES; ++i) {
            const uint32_t pick = hostile_next(&state);
            index[2 * i] = (pick & 15u) == 0 ? (uint8_t)(pick >> 8u) : 0;
            index[2 * i + 1] = (uint8_t)(pick >> 16u);
        }
        uint8_t *notes = image + (size_t)3 * IN_CPAK_PAGE;
        for (size_t i = 0; i < (size_t)2 * IN_CPAK_PAGE; ++i)
            notes[i] = (uint8_t)hostile_next(&state);
        for (size_t i = 0; i < IN_CPAK_NOTES; ++i) {
            notes[i * IN_CPAK_NOTE_BYTES + 6] = 0;
            notes[i * IN_CPAK_NOTE_BYTES + 7] = (uint8_t)(hostile_next(&state) % 140u);
        }
        IN_CpakIndexSeal(image);
        CHECK(insert(2, "noise.mpk", image, sizeof image) == MOTECH_OK);
        CHECK(IN_PfsInit(2) == 0 && IN_PfsCheckId(2) == 0);
        uint8_t block[64];
        for (int i = 0; i < (int)IN_CPAK_NOTES; ++i) {
            IN_PfsState note;
            if (IN_PfsFileState(2, i, &note) == 0) {
                CHECK(note.file_size > 0 && note.file_size <= IN_CPAK_BYTES);
                const int last = (int)note.file_size - 32;
                CHECK(IN_PfsReadWriteFile(2, i, 0, last, 32, block) == 0);
                CHECK(IN_PfsReadWriteFile(2, i, 1, last, 32, block) == 0);
                CHECK(IN_PfsReadWriteFile(2, i, 0, last, 64, block) == PFS_ERR_INVALID);
                CHECK(IN_PfsDeleteFile(2, note.company_code, note.game_code,
                                       (const uint8_t *)note.game_name,
                                       (const uint8_t *)note.ext_name) == 0);
            }
        }
        int32_t free_bytes = -1;
        CHECK(IN_PfsFreeBytes(2, &free_bytes) == 0 && free_bytes >= 0 &&
              free_bytes <= (int32_t)IN_CPAK_BYTES);
        int32_t file = -1;
        const int32_t made = IN_PfsAllocateFile(2, COMPANY, GAME, nullptr, nullptr, 512, &file);
        CHECK(made == 0 || made == PFS_ERR_DATA_FULL || made == PFS_ERR_DIR_FULL ||
              made == PFS_ERR_EXIST);
    }
    /* Pure noise holds no id block. */
    for (size_t i = 0; i < sizeof image; ++i)
        image[i] = (uint8_t)hostile_next(&state);
    CHECK(insert(2, "noise.mpk", image, sizeof image) == MOTECH_ERR_NOT_FOUND);
    CHECK(IN_PfsInit(2) == PFS_ERR_ID_FATAL && IN_PfsCheckId(2) == PFS_ERR_ID_FATAL);
}

static int load_pad_text(const char *text, size_t size, bool keys) {
    static const char path[] = "rig_script.txt";
    FILE *file = fopen(path, "wb");
    CHECK(file != nullptr);
    CHECK(fwrite(text, 1, size, file) == size);
    CHECK(fclose(file) == 0);
    const int rc = keys ? IN_RigLoad(nullptr, path) : IN_RigLoad(path, nullptr);
    CHECK(remove(path) == 0);
    IN_RigStop();
    return rc;
}

static void rig_scripts_refuse_every_bad_line(void) {
    CHECK(IN_RigLoad(nullptr, nullptr) == MOTECH_OK);
    CHECK(IN_RigLoad("no/such/file", nullptr) == MOTECH_ERR_IO);
    CHECK(IN_RigLoad(nullptr, "no/such/file") == MOTECH_ERR_IO);
    static const char *const bad_pads[] = {"1",
                                           "1 1",
                                           "-1 1 a down",
                                           "1 0 a down",
                                           "1 9 a down",
                                           "99999999999999999999 1 a down",
                                           "1 1 nobutton down",
                                           "1 1 a sideways",
                                           "1 1 a",
                                           "1 1 a down extra",
                                           "1 1 unplug now",
                                           "1.5 1 a down"};
    for (size_t i = 0; i < sizeof bad_pads / sizeof *bad_pads; ++i)
        CHECK(load_pad_text(bad_pads[i], strlen(bad_pads[i]), false) == MOTECH_ERR_INVALID);
    static const char *const bad_keys[] = {"1 0 1", "1 -4 1", "1 100000 1", "1 4 2",
                                           "1 4",   "x 4 1",  "1 4 1 1"};
    for (size_t i = 0; i < sizeof bad_keys / sizeof *bad_keys; ++i)
        CHECK(load_pad_text(bad_keys[i], strlen(bad_keys[i]), true) == MOTECH_ERR_INVALID);
    static const char nul[] = "1 1 a\0down\n";
    CHECK(load_pad_text(nul, sizeof nul - 1, false) == MOTECH_ERR_INVALID);
    CHECK(load_pad_text("", 0, false) == MOTECH_OK);
    static const char fine[] =
        "# comment\n\n \t \r\n0 4 a up\r\n2 1 plug averyverylongmakename\n3 1 unplug";
    CHECK(load_pad_text(fine, sizeof fine - 1, false) == MOTECH_OK);
    static const char line[6] = {'1', ' ', '4', ' ', '1', '\n'};
    char many[65 * sizeof line];
    for (size_t i = 0; i < sizeof many; i += sizeof line)
        memcpy(&many[i], line, sizeof line);
    CHECK(load_pad_text(many, sizeof many, true) == MOTECH_ERR_INVALID);
    char wide[5000];
    memset(wide, '1', sizeof wide);
    CHECK(load_pad_text(wide, sizeof wide, false) == MOTECH_ERR_INVALID);
    uint32_t state = 31;
    for (int round = 0; round < 200; ++round) {
        char noise[256];
        for (size_t i = 0; i < sizeof noise; ++i)
            noise[i] = (char)hostile_next(&state);
        (void)load_pad_text(noise, sizeof noise, (round % 2) != 0);
    }
    for (int cycle = 0; cycle < 1000; ++cycle) {
        IN_RigTick();
        IN_RigStop();
    }
}

int main(void) {
    CHECK(InTest_Engine() != nullptr);
    labels_refuse_what_no_page_lists();
    binds_refuse_unknown_keys_and_targets();
    touch_refuses_broken_surfaces_and_samples();
    packets_of_noise_are_left_alone();
    card_store_refuses_bad_players_blocks_and_files();
    note_calls_refuse_bad_arguments();
    note_calls_survive_noisy_cards();
    rig_scripts_refuse_every_bad_line();
    CHECK(IN_PakShutdown() == MOTECH_OK);
    InTest_Destroy();
    puts("hostile input passed: 8 groups");
    return 0;
}

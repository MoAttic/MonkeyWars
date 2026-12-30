/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress of the bind grammar, the key map and the control labels: hostile names and
 * pointers, many sources on one target, conflicts, persistence round trips and the limits of the
 * input map.
 */
#include <SDL3/SDL_scancode.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_control_labels.h"
#include "in_keymap.h"
#include "in_test_support.h"

static MoTechConfig *config;
static IN_Maps maps;
static IN_MapIds ids;

/**
 * Tests the command of a key.
 * @param key Key name.
 * @param command Wanted command, or nullptr for an unbound key.
 * @return True when they match.
 */
static bool bound(const char *key, const char *command) {
    const char *now = motech_config_binding(config, key);
    return command ? now && !strcmp(now, command) : !now;
}

/**
 * Tests whether a list holds a name.
 * @param list Names.
 * @param count Number of names.
 * @param name Wanted name.
 * @return True when present.
 */
static bool holds(const char *const *list, size_t count, const char *name) {
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(list[i], name))
            return true;
    return false;
}

/**
 * Nothing is named before the table is built.
 */
static void before_init(void) {
    TEST_CHECK(IN_KeymapKeyCode(SDL_SCANCODE_A) == 0 && IN_KeymapMouseCode(1) == 0);
    TEST_CHECK(IN_KeymapNameCount() == 0 && IN_KeymapName(0) == nullptr);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_ERR_CONTRACT);
}

/**
 * Every name parses to a source of its own, and numbers out of range name nothing.
 */
static void names_and_codes(void) {
    const size_t count = IN_KeymapNameCount();
    TEST_CHECK(count > 0 && !IN_KeymapName(count) && !IN_KeymapName(SIZE_MAX));
    for (size_t i = 0; i < count; ++i) {
        MoTechInputSource a;
        TEST_CHECK(motech_config_key_parse(IN_KeymapName(i), &a) == MOTECH_OK);
        for (size_t j = 0; j < i; ++j) {
            MoTechInputSource b;
            TEST_CHECK(motech_config_key_parse(IN_KeymapName(j), &b) == MOTECH_OK);
            TEST_CHECK(a.device != b.device || a.code != b.code);
        }
    }
    static const int bad[] = {INT_MIN, -1, 0, SDL_SCANCODE_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        TEST_CHECK(IN_KeymapKeyCode(bad[i]) == 0 && IN_KeymapMouseCode(bad[i]) == 0);
    TEST_CHECK(IN_KeymapMouseCode(8) != 0 && IN_KeymapMouseCode(9) == 0);
    TEST_CHECK(IN_KeymapMenuPadKeys(-1) == 0 && IN_KeymapMenuPadKeys(IN_MENU_COUNT) == 0 &&
               IN_KeymapMenuPadKeys(INT_MIN) == 0);
}

/**
 * Unknown, empty, overlong and missing names, bad players and bad targets bind nothing.
 */
static void hostile_names(void) {
    char overlong[4096];
    memset(overlong, 'a', sizeof overlong - 1);
    overlong[sizeof overlong - 1] = '\0';
    const char *const bad[] = {
        nullptr,  "",   " ",   "nokey", "pad32", "pad-1", "pad007",           "mouse0",
        "mouse9", "f0", "f13", "a;",    "\"",    ";",     "abcdefghijklmnop", overlong};
    const size_t binds = motech_config_bind_count(config);
    const uint64_t signature = IN_KeymapSignature(config);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, bad[i], 0, IN_ACT_A) < 0);
        TEST_CHECK(IN_KeymapAssignMenu(config, bad[i], IN_MENU_UP) < 0);
        TEST_CHECK(IN_KeymapRelease(config, bad[i], 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND);
    }
    static const int players[] = {INT_MIN, -3, IN_PLAYER_MENU, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof *players; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, "x", players[i], IN_ACT_A) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssign(config, "pad4", players[i], IN_ACT_A) == MOTECH_ERR_INVALID);
    }
    TEST_CHECK(IN_KeymapAssign(config, "x", IN_PLAYER_ANY, IN_ACT_A) == MOTECH_ERR_INVALID);
    static const int targets[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof targets / sizeof *targets; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, "x", 0, targets[i]) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssign(config, "pad4", IN_PLAYER_ANY, targets[i]) ==
                   MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssignMenu(config, "x", targets[i]) == MOTECH_ERR_INVALID);
    }
    TEST_CHECK(motech_config_bind_count(config) == binds &&
               IN_KeymapSignature(config) == signature);

    const char *const commands[] = {nullptr,  "",         "+",         "a",     "-p1_a", "+p0_a",
                                    "+p9_a",  "+p1_",     "+p1a",      "+P1_a", "+p1_A", "+p1_a ",
                                    "+menu_", "+menu_UP", "+menu_upx", overlong};
    for (size_t i = 0; i < sizeof commands / sizeof *commands; ++i) {
        int player = 77, target = 77;
        TEST_CHECK(!IN_CommandParse(commands[i], &player, &target) && player == 77 && target == 77);
    }
    char small[4] = "zzz";
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, small, 0) &&
               !IN_TargetCommand(0, IN_ACT_A, small, sizeof small));
    TEST_CHECK(!IN_MenuCommand(IN_MENU_UP, small, sizeof small) &&
               !IN_PadTargetCommand(IN_ACT_STICK_UP, small, sizeof small));
}

/**
 * One key holds one menu statement and one use in the game, a target or a console command. A new
 * one of a class replaces the old, and releases drop only their own.
 */
static void conflicts(void) {
    motech_config_unbind_all(config);
    for (int cycle = 0; cycle < 64; ++cycle) {
        TEST_CHECK(IN_KeymapAssign(config, "x", 0, IN_ACT_A) == MOTECH_OK && bound("x", "+p1_a"));
        TEST_CHECK(IN_KeymapAssignMenu(config, "X", IN_MENU_UP) == MOTECH_OK &&
                   bound("x", "+p1_a; +menu_up"));
        TEST_CHECK(IN_KeymapAssign(config, "x", 3, IN_ACT_WALK) == MOTECH_OK &&
                   bound("x", "+menu_up; +p4_walk"));
        TEST_CHECK(IN_KeymapRelease(config, "x", 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(IN_KeymapRelease(config, "x", IN_PLAYER_MENU, IN_MENU_DOWN) ==
                   MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(IN_KeymapRelease(config, "x", IN_PLAYER_MENU, IN_MENU_UP) == MOTECH_OK &&
                   bound("x", "+p4_walk"));
        TEST_CHECK(IN_KeymapRelease(config, "x", 3, IN_ACT_WALK) == MOTECH_OK &&
                   bound("x", nullptr));
        TEST_CHECK(IN_KeymapRelease(config, "x", 3, IN_ACT_WALK) == MOTECH_ERR_NOT_FOUND);
    }
    /* A pad key bound for every player answers for each of them. */
    TEST_CHECK(IN_KeymapAssign(config, "pad7", IN_PLAYER_ANY, IN_ACT_Z) == MOTECH_OK &&
               bound("pad7", "+z"));
    const char *found[4];
    for (int player = 0; player < IN_PLAYERS; ++player)
        TEST_CHECK(IN_KeymapKeysFor(config, player, IN_ACT_Z, found, 4) == 1 &&
                   !strcmp(found[0], "pad7"));
    TEST_CHECK(IN_KeymapKeysFor(config, 0, IN_ACT_Z, nullptr, 0) == 0);
    TEST_CHECK(IN_KeymapRelease(config, "pad7", 2, IN_ACT_Z) == MOTECH_OK &&
               bound("pad7", nullptr));

    /* A game target takes the place of the console commands of the key, a menu target leaves them,
     * and a command that would not fit is refused and leaves the key as it was. */
    TEST_CHECK(motech_config_bind(config, "x", "  say hi ;;; +p1_a ;\t") == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssignMenu(config, "x", IN_MENU_UP) == MOTECH_OK &&
               bound("x", "say hi; +p1_a; +menu_up"));
    TEST_CHECK(IN_KeymapAssign(config, "x", 1, IN_ACT_B) == MOTECH_OK &&
               bound("x", "+menu_up; +p2_b"));
    TEST_CHECK(IN_KeymapAssignCommand(config, "x", "say hi") == MOTECH_OK &&
               bound("x", "+menu_up; say hi"));
    char longest[201];
    memset(longest, 'q', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    TEST_CHECK(motech_config_bind(config, "x", longest) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssignMenu(config, "x", IN_MENU_UP) < 0 && bound("x", longest));
    TEST_CHECK(IN_KeymapAssign(config, "x", 0, IN_ACT_A) == MOTECH_OK && bound("x", "+p1_a"));
    motech_config_unbind_all(config);
}

/**
 * A seeded run of binds and releases over every key survives the config text and back.
 */
static void round_trips(void) {
    const size_t count = IN_KeymapNameCount();
    uint32_t seed = 37u;
    for (int round = 0; round < 6; ++round) {
        for (int step = 0; step < 120; ++step) {
            seed = seed * 1664525u + 1013904223u;
            const char *key = IN_KeymapName((seed >> 4u) % count);
            const int player = (int)((seed >> 16u) % IN_PLAYERS);
            const int target = (int)((seed >> 20u) % IN_ACT_GAME_COUNT);
            const int menu = (int)((seed >> 26u) % IN_MENU_COUNT);
            const char *found[128];
            switch (seed >> 30u) {
            case 0:
            case 1:
                TEST_CHECK(IN_KeymapAssign(config, key, player, target) == MOTECH_OK);
                TEST_CHECK(holds(found, IN_KeymapKeysFor(config, player, target, found, 128), key));
                break;
            case 2:
                TEST_CHECK(IN_KeymapAssignMenu(config, key, menu) == MOTECH_OK);
                TEST_CHECK(holds(found, IN_KeymapMenuKeysFor(config, menu, found, 128), key));
                break;
            default:
                if (IN_KeymapRelease(config, key, player, target) == MOTECH_OK)
                    TEST_CHECK(
                        !holds(found, IN_KeymapKeysFor(config, player, target, found, 128), key));
                break;
            }
        }
        const uint64_t signature = IN_KeymapSignature(config);
        const size_t binds = motech_config_bind_count(config);
        char *saved = nullptr;
        TEST_CHECK(motech_config_render(config, &saved) == MOTECH_OK);
        motech_config_unbind_all(config);
        TEST_CHECK(IN_KeymapSignature(config) != signature);
        TEST_CHECK(motech_config_load_text(config, saved) == MOTECH_OK);
        TEST_CHECK(motech_config_bind_count(config) == binds &&
                   IN_KeymapSignature(config) == signature);
        char *again = nullptr;
        TEST_CHECK(motech_config_render(config, &again) == MOTECH_OK);
        TEST_CHECK(strlen(again) == strlen(saved));
        free(again);
        free(saved);
    }
    motech_config_unbind_all(config);
}

/**
 * Presses one source on the maps and reads an action.
 * @param key Key name.
 * @param owner Player of a pad key, ignored for the other devices.
 * @param map The map of the action.
 * @param action Map action.
 * @return True when the press holds the action.
 */
static bool presses(const char *key, int owner, const MoTechInputMap *map, int action) {
    MoTechInputSource source;
    TEST_CHECK(motech_config_key_parse(key, &source) == MOTECH_OK);
    MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                              .device = source.device,
                              .code = source.device == MOTECH_DEVICE_GAMEPAD
                                          ? IN_CODE_PAD(owner, source.code)
                                          : source.code,
                              .value = 1.0f};
    IN_MapsHandle(&maps, &event);
    const bool down = motech_input_action_down(map, action);
    event.value = 0.0f;
    IN_MapsHandle(&maps, &event);
    TEST_CHECK(!motech_input_action_down(map, action));
    return down;
}

/**
 * The applied map follows the binds, can be applied again and again, and names what it refuses.
 */
static void applied_map(void) {
    motech_config_unbind_all(config);
    TEST_CHECK(IN_KeymapFactory(config) == MOTECH_OK);
    for (int i = 0; i < 200; ++i)
        TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_OK);
    for (int player = 0; player < IN_PLAYERS; ++player)
        TEST_CHECK(presses("pad5", player, maps.seat[player], ids.action[IN_ACT_START]));
    TEST_CHECK(presses("escape", 0, maps.seat[0], ids.action[IN_ACT_START]) &&
               presses("escape", 0, maps.shared, ids.menu[IN_MENU_BACK]));
    TEST_CHECK(IN_KeymapMenuPadKeys(IN_MENU_CONFIRM) == 1u);
    motech_config_unbind_all(config);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_OK);
    TEST_CHECK(!presses("escape", 0, maps.seat[0], ids.action[IN_ACT_START]) &&
               IN_KeymapMenuPadKeys(IN_MENU_CONFIRM) == 0);

    /* Several sources hold one action until the map has no room for one more. */
    static const char *const keys[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
    int status = MOTECH_OK;
    size_t taken = 0;
    for (; taken < sizeof keys / sizeof *keys && status == MOTECH_OK; ++taken) {
        TEST_CHECK(IN_KeymapAssign(config, keys[taken], 0, IN_ACT_A) == MOTECH_OK);
        status = IN_KeymapApply(config, &maps, &ids);
    }
    TEST_CHECK(status == MOTECH_ERR_FULL && taken == MOTECH_INPUT_MAX_BINDINGS);
    TEST_CHECK(presses("a", 0, maps.seat[0], ids.action[IN_ACT_A]));
    TEST_CHECK(IN_KeymapRelease(config, keys[0], 0, IN_ACT_A) == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_OK &&
               !presses("a", 0, maps.seat[0], ids.action[IN_ACT_A]));

    /* A pad statement on a keyboard key and a menu bind past the last pad key are refused. A later
     * apply recovers. */
    motech_config_unbind_all(config);
    TEST_CHECK(motech_config_bind(config, "a", "+r") == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_ERR_INVALID);
    motech_config_unbind_all(config);
    TEST_CHECK(IN_KeymapAssignMenu(config, "pad26", IN_MENU_UP) == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_ERR_INVALID);
    motech_config_unbind_all(config);
    TEST_CHECK(motech_config_bind(config, "a", "say hi; +p9_a") == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, &maps, &ids) == MOTECH_OK);
    motech_config_unbind_all(config);
}

/**
 * Every row of every page has a label, and values outside the tables have none.
 */
static void labels(void) {
    static const int bad[] = {INT_MIN, -1, IN_BIND_CATEGORY_COUNT, INT_MAX};
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        rows[0] = (IN_BindRow){.kind = IN_BIND_KIND_MENU, .target = 12345};
        TEST_CHECK(!IN_CategoryLabel(bad[i]) && IN_CategoryRows(bad[i], rows) == 0 &&
                   rows[0].target == 12345);
    }
    bool game_listed[IN_ACT_GAME_COUNT] = {false};
    bool menu_listed[IN_MENU_COUNT] = {false};
    bool command_listed[IN_COMMAND_COUNT] = {false};
    bool *const listed_of[] = {[IN_BIND_KIND_GAME] = game_listed,
                               [IN_BIND_KIND_MENU] = menu_listed,
                               [IN_BIND_KIND_COMMAND] = command_listed};
    for (int category = 0; category < IN_BIND_CATEGORY_COUNT; ++category) {
        TEST_CHECK(IN_CategoryLabel(category));
        const int count = IN_CategoryRows(category, rows);
        TEST_CHECK(count > 0 && count <= IN_BINDING_PAGE_ROWS);
        for (int i = 0; i < count; ++i) {
            TEST_CHECK(IN_BindRowLabel(rows[i]));
            bool *listed = &listed_of[rows[i].kind][rows[i].target];
            TEST_CHECK(!*listed);
            *listed = true;
        }
    }
    for (int target = 0; target < IN_ACT_GAME_COUNT; ++target)
        TEST_CHECK(!game_listed[target] ||
                   IN_BindRowLabel((IN_BindRow){.kind = IN_BIND_KIND_GAME, .target = target}));
    for (int target = 0; target < IN_MENU_COUNT; ++target)
        TEST_CHECK(menu_listed[target]);
    for (int target = 0; target < IN_COMMAND_COUNT; ++target)
        TEST_CHECK(command_listed[target]);
    TEST_CHECK(!IN_BindRowLabel((IN_BindRow){.kind = IN_BIND_KIND_GAME, .target = IN_ACT_L}));
    static const int counts[] = {[IN_BIND_KIND_GAME] = IN_ACT_GAME_COUNT,
                                 [IN_BIND_KIND_MENU] = IN_MENU_COUNT,
                                 [IN_BIND_KIND_COMMAND] = IN_COMMAND_COUNT};
    for (int kind = IN_BIND_KIND_GAME; kind <= IN_BIND_KIND_COMMAND; ++kind) {
        const int outside[] = {-1, INT_MIN, INT_MAX, counts[kind]};
        for (size_t i = 0; i < sizeof outside / sizeof *outside; ++i) {
            const IN_BindRow row = {.kind = (IN_BindKind)kind, .target = outside[i]};
            TEST_CHECK(!IN_BindRowLabel(row) && !IN_BindRowCommand(row));
        }
    }
}

/**
 * Runs the key map stress tests.
 * @return Zero when every check held.
 */
int main(void) {
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine);
    config = motech_engine_config(engine);
    TEST_CHECK(config && IN_MapsCreate(&maps, &ids) == MOTECH_OK);

    before_init();
    TEST_CHECK(IN_KeymapInit() == MOTECH_OK && IN_KeymapInit() == MOTECH_OK);
    names_and_codes();
    hostile_names();
    conflicts();
    round_trips();
    applied_map();
    labels();

    IN_MapsDestroy(&maps);
    InTest_Destroy();
    puts("input_stress_keymap ok");
    return 0;
}

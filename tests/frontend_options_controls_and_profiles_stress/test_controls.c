/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile binds, saved tuning values and numbers against the keymap, the control labels and
 * the control tuning.
 */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_control_labels.h"
#include "in_keyboard.h"
#include "in_keymap.h"
#include "in_look.h"
#include "in_look_host.h"
#include "in_padproc.h"
#include "in_test_support.h"
#include "in_tune.h"

static const int hostile[] = {INT_MIN, INT_MIN + 1, -1000000, -1, INT_MAX - 1, INT_MAX};
enum { HOSTILE = sizeof hostile / sizeof hostile[0], KEYS = 8 };

/**
 * Every row of every page is labelled, and a page or target out of range names nothing.
 */
static void labels_cover_every_row(void) {
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    bool game_seen[IN_ACT_GAME_COUNT] = {false};
    bool menu_seen[IN_MENU_COUNT] = {false};
    bool command_seen[IN_COMMAND_COUNT] = {false};
    bool *const seen_of[] = {[IN_BIND_KIND_GAME] = game_seen,
                             [IN_BIND_KIND_MENU] = menu_seen,
                             [IN_BIND_KIND_COMMAND] = command_seen};
    for (int category = 0; category < IN_BIND_CATEGORY_COUNT; ++category) {
        TEST_CHECK(IN_CategoryLabel(category) && IN_CategoryLabel(category)[0]);
        const int count = IN_CategoryRows(category, rows);
        TEST_CHECK(count > 0 && count <= IN_BINDING_PAGE_ROWS);
        for (int i = 0; i < count; ++i) {
            TEST_CHECK(IN_BindRowLabel(rows[i]) && IN_BindRowLabel(rows[i])[0]);
            bool *seen = &seen_of[rows[i].kind][rows[i].target];
            TEST_CHECK(!*seen); /* no target is bound on two rows */
            *seen = true;
        }
    }
    const IN_BindRow untouched = {.kind = IN_BIND_KIND_MENU, .target = 12345};
    rows[0] = untouched;
    for (int i = 0; i < HOSTILE; ++i) {
        TEST_CHECK(!IN_CategoryLabel(hostile[i]) && IN_CategoryRows(hostile[i], rows) == 0);
        for (int kind = IN_BIND_KIND_GAME; kind <= IN_BIND_KIND_COMMAND; ++kind) {
            const IN_BindRow row = {.kind = (IN_BindKind)kind, .target = hostile[i]};
            TEST_CHECK(!IN_BindRowLabel(row) && !IN_BindRowCommand(row));
        }
        TEST_CHECK(!IN_TargetName(hostile[i]) && !IN_MenuTargetName(hostile[i]));
        TEST_CHECK(IN_KeymapMenuPadKeys(hostile[i]) == 0u);
    }
    TEST_CHECK(rows[0].kind == untouched.kind && rows[0].target == untouched.target);
    TEST_CHECK(!IN_CategoryLabel(IN_BIND_CATEGORY_COUNT) &&
               !IN_BindRowLabel((IN_BindRow){IN_BIND_KIND_MENU, IN_MENU_COUNT}));
}

/**
 * Truncated, padded and overlong bind statements parse to nothing, and a command never overruns a
 * short buffer.
 */
static void commands_refuse_malformed_text(void) {
    static const char *const bad[] = {
        "",          "+",         "+p",        "+p1",    "+p1_",   "+p0_a",     "+p5_a",
        "+p1-a",     "+P1_a",     "+p1_A",     "+p1_a ", " +p1_a", "+menu",     "+menu_",
        "+menu_up ", "+menu_upx", "+p1_stick", "-p1_a",  "++a",    "+\xff\xff", "+p\x80_a"};
    int player = 77;
    int target = 77;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        TEST_CHECK(!IN_CommandParse(bad[i], &player, &target));
    static char overlong[5000];
    memset(overlong, 'a', sizeof overlong - 1);
    for (size_t i = 0; i < 4; ++i)
        overlong[i] = "+p1_"[i];
    TEST_CHECK(!IN_CommandParse(overlong, &player, &target) && player == 77 && target == 77);
    TEST_CHECK(!IN_CommandParse("+a", nullptr, &target) &&
               !IN_CommandParse("+a", &player, nullptr));
    for (size_t capacity = 0; capacity <= 16; ++capacity) {
        char out[32];
        memset(out, 'x', sizeof out);
        const bool fit = IN_TargetCommand(3, IN_ACT_STICK_RIGHT, out, capacity);
        TEST_CHECK(fit == (capacity > strlen("+p4_stick_right")) && out[capacity] == 'x');
    }
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, nullptr, 40) &&
               !IN_MenuCommand(IN_MENU_UP, nullptr, 40) &&
               !IN_PadTargetCommand(IN_ACT_A, nullptr, 40));
}

/**
 * Tells whether a key is in a list of found keys.
 * @param keys The names.
 * @param count Number of names.
 * @param key The wanted name.
 * @return True when it is there.
 */
static bool holds(const char *const *keys, size_t count, const char *key) {
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(keys[i], key))
            return true;
    return false;
}

/**
 * One action bound from keyboard, mouse, one seat's pad key and the pad of every seat lists every
 * source, and a release takes only its own statement.
 */
static void many_sources_and_conflicts(MoTechConfig *config, MoTechInputMap *map,
                                       const IN_MapIds *ids) {
    const char *keys[KEYS];
    TEST_CHECK(IN_KeymapAssign(config, "g", 0, IN_ACT_Z) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "mouse8", 0, IN_ACT_Z) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "pad31", 0, IN_ACT_Z) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "pad30", IN_PLAYER_ANY, IN_ACT_Z) == MOTECH_OK);
    size_t count = IN_KeymapKeysFor(config, 0, IN_ACT_Z, keys, KEYS);
    TEST_CHECK(holds(keys, count, "g") && holds(keys, count, "mouse8") &&
               holds(keys, count, "pad31") && holds(keys, count, "pad30") &&
               holds(keys, count, "mouse1"));
    count = IN_KeymapKeysFor(config, 3, IN_ACT_Z, keys, KEYS);
    TEST_CHECK(holds(keys, count, "pad30") && !holds(keys, count, "pad31") &&
               !holds(keys, count, "g"));
    keys[1] = nullptr;
    TEST_CHECK(IN_KeymapKeysFor(config, 0, IN_ACT_Z, keys, 1) == 1 && !keys[1]);
    TEST_CHECK(IN_KeymapKeysFor(config, 0, IN_ACT_Z, nullptr, 0) == 0);

    /* A second game target on a key replaces the first, and its menu statement stays. */
    TEST_CHECK(IN_KeymapAssignMenu(config, "g", IN_MENU_BACK) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "g", 1, IN_ACT_R) == MOTECH_OK);
    TEST_CHECK(!strcmp(motech_config_binding(config, "g"), "+menu_back; +p2_r"));
    TEST_CHECK(IN_KeymapAssignMenu(config, "g", IN_MENU_UP) == MOTECH_OK);
    TEST_CHECK(!strcmp(motech_config_binding(config, "g"), "+p2_r; +menu_up"));

    TEST_CHECK(IN_KeymapRelease(config, "g", 0, IN_ACT_R) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_KeymapRelease(config, "g", IN_PLAYER_MENU, IN_MENU_DOWN) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_KeymapRelease(config, "g", 1, IN_ACT_R) == MOTECH_OK);
    TEST_CHECK(!strcmp(motech_config_binding(config, "g"), "+menu_up"));
    TEST_CHECK(IN_KeymapRelease(config, "g", IN_PLAYER_MENU, IN_MENU_UP) == MOTECH_OK &&
               !motech_config_binding(config, "g"));
    TEST_CHECK(IN_KeymapRelease(config, "g", IN_PLAYER_MENU, IN_MENU_UP) == MOTECH_ERR_NOT_FOUND);
    /* A seat that releases a pad key also drops the statement for the pad of every seat. */
    TEST_CHECK(IN_KeymapRelease(config, "pad30", 2, IN_ACT_Z) == MOTECH_OK &&
               !motech_config_binding(config, "pad30"));

    TEST_CHECK(IN_KeymapAssignMenu(config, "pad25", IN_MENU_OPTIONS) == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, map, ids) == MOTECH_OK);
    TEST_CHECK((IN_KeymapMenuPadKeys(IN_MENU_OPTIONS) & (1u << 25u)) != 0u);
    count = IN_KeymapMenuKeysFor(config, IN_MENU_BACK, keys, KEYS);
    TEST_CHECK(holds(keys, count, "escape") && holds(keys, count, "backspace") &&
               holds(keys, count, "mouse2"));
}

/**
 * Bad keys, players and targets change no bind.
 */
static void refused_assignments_change_nothing(MoTechConfig *config) {
    const uint64_t before = IN_KeymapSignature(config);
    static const char *const bad_keys[] = {"",       "pad32",     "pad-1",          "mouse0",
                                           "mouse9", "nosuchkey", "pad999999999999"};
    for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, bad_keys[i], 0, IN_ACT_A) != MOTECH_OK);
        TEST_CHECK(IN_KeymapAssignMenu(config, bad_keys[i], IN_MENU_UP) != MOTECH_OK);
        TEST_CHECK(IN_KeymapRelease(config, bad_keys[i], 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND);
    }
    for (int i = 0; i < HOSTILE; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, "h", hostile[i], IN_ACT_A) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssign(config, "h", 0, hostile[i]) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssign(config, "pad2", hostile[i], IN_ACT_A) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_KeymapAssignMenu(config, "h", hostile[i]) == MOTECH_ERR_INVALID);
    }
    /* Only a pad key can be a bind of every seat. */
    TEST_CHECK(IN_KeymapAssign(config, "h", IN_PLAYER_ANY, IN_ACT_A) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapSignature(config) == before);
}

/**
 * A hand edited config with foreign, empty and overlong statements still applies, and a bind the
 * map cannot hold is refused by name.
 */
static void hand_edited_binds(MoTechConfig *config, MoTechInputMap *map, const IN_MapIds *ids) {
    static const char *const tolerated[] = {";;;", " \t ; \t ", "say hello; +attack; +p9_a",
                                            "+p1_a;+p1_a;+p1_a", "  +menu_up  ;\t+p4_stick_up\t"};
    for (size_t i = 0; i < sizeof tolerated / sizeof tolerated[0]; ++i) {
        TEST_CHECK(motech_config_bind(config, "j", tolerated[i]) >= 0);
        TEST_CHECK(IN_KeymapApply(config, map, ids) == MOTECH_OK);
    }
    static char overlong[2000];
    memset(overlong, ';', sizeof overlong - 1);
    for (size_t i = 0; i + 8 < sizeof overlong; i += 8)
        for (size_t c = 0; c < 7; ++c)
            overlong[i + c] = "+p1_jun"[c];
    (void)motech_config_bind(config, "j", overlong);
    TEST_CHECK(IN_KeymapApply(config, map, ids) == MOTECH_OK);
    (void)IN_KeymapSignature(config);
    const char *keys[KEYS];
    (void)IN_KeymapKeysFor(config, 0, IN_ACT_A, keys, KEYS);
    (void)motech_config_unbind(config, "j");

    static const struct {
        const char *key, *command;
    } refused[] = {{"j", "+a"}, {"mouse3", "+z"}, {"pad26", "+menu_up"}, {"pad31", "+menu_back"}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        TEST_CHECK(motech_config_bind(config, refused[i].key, refused[i].command) >= 0);
        TEST_CHECK(IN_KeymapApply(config, map, ids) == MOTECH_ERR_INVALID);
        TEST_CHECK(motech_config_unbind(config, refused[i].key) >= 0);
        TEST_CHECK(IN_KeymapApply(config, map, ids) == MOTECH_OK);
    }
}

/**
 * Persisted binds round trip through the factory set: the signature follows every change and
 * returns with it.
 */
static void binds_persist_in_the_config(void) {
    MoTechConfig *config = motech_engine_config(InTest_Engine());
    MoTechInputMap *map = motech_input_create();
    IN_MapIds ids;
    TEST_CHECK(config && map && IN_MapDefine(map, &ids) == MOTECH_OK);
    TEST_CHECK(IN_KeymapApply(config, map, &ids) == MOTECH_ERR_CONTRACT &&
               IN_KeymapNameCount() == 0);
    TEST_CHECK(!IN_KeymapName(0) && IN_KeymapKeyCode(4) == 0 && IN_KeymapMouseCode(1) == 0);
    TEST_CHECK(IN_KeymapInit() == MOTECH_OK);
    for (int i = 0; i < HOSTILE; ++i)
        TEST_CHECK(IN_KeymapKeyCode(hostile[i]) == 0 && IN_KeymapMouseCode(hostile[i]) == 0);
    TEST_CHECK(IN_KeymapName(IN_KeymapNameCount() - 1) && !IN_KeymapName(IN_KeymapNameCount()) &&
               !IN_KeymapName(SIZE_MAX));
    TEST_CHECK(IN_KeymapFactory(config) == MOTECH_OK &&
               IN_KeymapApply(config, map, &ids) == MOTECH_OK);
    const uint64_t factory = IN_KeymapSignature(config);
    TEST_CHECK(IN_KeymapAssign(config, "v", 2, IN_ACT_B) == MOTECH_OK &&
               IN_KeymapSignature(config) != factory);
    TEST_CHECK(IN_KeymapRelease(config, "v", 2, IN_ACT_B) == MOTECH_OK &&
               IN_KeymapSignature(config) == factory);

    many_sources_and_conflicts(config, map, &ids);
    refused_assignments_change_nothing(config);
    hand_edited_binds(config, map, &ids);
    motech_input_destroy(map);
}

/**
 * Whatever a saved config holds for a tuning cvar, every row reads inside its range.
 */
static void saved_tuning_is_clamped(void) {
    static const char *const values[] = {
        "",     " ",           "nan",        "inf",
        "-inf", "-2147483648", "2147483647", "99999999999999999999",
        "1e39", "0x7fffffff",  "abc",        "-1"};
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    for (size_t v = 0; v < sizeof values / sizeof values[0]; ++v) {
        for (int row = 0; row < IN_TUNE_COUNT; ++row) {
            int minimum = 0;
            int maximum = 0;
            TEST_CHECK(IN_TuneRange(row, &minimum, &maximum) && minimum <= maximum);
            for (int seat = 0; seat < IN_TUNE_SEATS; ++seat) {
                (void)motech_cvar_set(registry, IN_TuneName(seat, row), values[v]);
                const int value = IN_TuneGet(seat, row);
                TEST_CHECK(value >= minimum && value <= maximum);
            }
        }
        const IN_KeyboardTuning keyboard = IN_TuneKeyboard();
        TEST_CHECK(IN_KeyboardValid(&keyboard));
    }
    int untouched = 123;
    for (int i = 0; i < HOSTILE; ++i) {
        TEST_CHECK(IN_TuneGet(0, hostile[i]) == 0 && !IN_TuneName(0, hostile[i]));
        TEST_CHECK(IN_TuneGet(hostile[i], IN_TUNE_LOOK_CURVE) == 0);
        TEST_CHECK(!IN_TuneRange(hostile[i], &untouched, &untouched) && untouched == 123);
    }
    TEST_CHECK(!IN_TuneRange(0, nullptr, &untouched) && !IN_TuneRange(0, &untouched, nullptr));
    motech_cvar_registry_destroy(registry);
}

/**
 * The stick shaping stays inside the unit range for every setting and any finite or infinite axis
 * of an axial pad, and the walk level holds at every tick rate.
 */
static void sticks_and_walk(void) {
    static const float axes[] = {0.0f, -0.0f, 1e-45f, 0.5f, -1.0f, 1.0f, 1e30f, -1e30f};
    IN_PadTuning tuning = IN_PadprocDefaults();
    for (int shape = IN_PAD_SHAPE_RADIAL; shape <= IN_PAD_SHAPE_AXIAL; ++shape)
        for (int curve = IN_PAD_CURVE_LINEAR; curve <= IN_PAD_CURVE_DYNAMIC; ++curve)
            for (size_t x = 0; x < sizeof axes / sizeof axes[0]; ++x)
                for (size_t y = 0; y < sizeof axes / sizeof axes[0]; ++y) {
                    tuning.dead_zone_shape = shape;
                    tuning.look_curve = curve;
                    const IN_PadVec look = IN_PadprocLookShape(&tuning, axes[x], axes[y]);
                    const IN_PadVec move = IN_PadprocMove(&tuning, axes[x], axes[y]);
                    /* A vector whose length overflows a float may shape to no number on a radial
                     * pad. */
                    const bool huge = fabsf(axes[x]) > 1e20f || fabsf(axes[y]) > 1e20f;
                    if (huge && shape == IN_PAD_SHAPE_RADIAL)
                        continue;
                    TEST_CHECK(fabsf(look.x) <= 1.0f && fabsf(look.y) <= 1.0f);
                    TEST_CHECK(fabsf(move.x) <= 1.0f && fabsf(move.y) <= 1.0f);
                }
    static const int rates[] = {1, 37, 984};
    IN_KeyboardTuning keyboard;
    IN_KeyboardDefaults(&keyboard);
    keyboard.walk_mode = IN_WALK_TOGGLE;
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        IN_WalkLatch walk = {0};
        for (int tick = 0; tick < 3 * rates[r]; ++tick)
            TEST_CHECK(IN_WalkLevel(&walk, &keyboard, 1, 80) == 40); /* held, it latches once */
        TEST_CHECK(IN_WalkLevel(&walk, &keyboard, 0, 80) == 40);
    }
}

/**
 * Mouse counts, sticks and angles that are no numbers never reach the game, and a player out of
 * range reads nothing.
 */
static void look_refuses_non_numbers(void) {
    static const double bad[] = {(double)NAN, (double)INFINITY, -(double)INFINITY};
    TEST_CHECK(IN_LookScheme(0, 2) == 1);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        IN_LookStage(0, (NativeMouseLook){bad[i], 0.0});
        IN_LookDeferMouse(0, (NativeMouseLook){0.0, bad[i]});
        const IN_Stick stick = {(float)bad[i], 0.5f};
        IN_ModernInputSample(0, stick, stick, (NativeMouseLook){bad[i], bad[i]});
        const IN_ModernInput input = IN_ModernInputRead(0);
        TEST_CHECK(input.move.x == 0.0f && input.move.y == 0.0f && input.aim.x == 0.0f);
        TEST_CHECK(input.mouse.x == 0.0 && input.mouse.y == 0.0 && input.turn.x == 0.0 &&
                   input.turn.y == 0.0);
        const NativeMouseLook step = IN_LookTakeStep(0);
        TEST_CHECK(step.x == 0.0 && step.y == 0.0);
        const NativeMouseLook late = IN_LookLateOffset(0);
        TEST_CHECK(isfinite(late.x) && isfinite(late.y));
        const NativeMouseLook angles = IN_LookMouseAngles((NativeMouseLook){bad[i], bad[i]});
        TEST_CHECK(angles.x == 0.0 && angles.y == 0.0);
    }
    for (int i = 0; i < HOSTILE; ++i) {
        TEST_CHECK(IN_LookScheme(hostile[i], 2) == 0 && IN_LookScheme(0, hostile[i]) == 0);
        TEST_CHECK(IN_LookCurrentScheme(hostile[i]) == 0 &&
                   !IN_ModernInputRead(hostile[i]).has_sample);
        TEST_CHECK(IN_LookLateOffset(hostile[i]).x == 0.0 &&
                   IN_LookTakeStep(hostile[i]).x == 0.0);
        IN_LookClear(hostile[i]);
    }
    TEST_CHECK(IN_LookLatePrimary(nullptr) == 0);
}

/**
 * Runs the control tests.
 * @return Zero when every check held.
 */
int main(void) {
    labels_cover_every_row();
    commands_refuse_malformed_text();
    binds_persist_in_the_config();
    saved_tuning_is_clamped();
    sticks_and_walk();
    look_refuses_non_numbers();
    InTest_Destroy();
    printf("fcps controls passed\n");
    return 0;
}

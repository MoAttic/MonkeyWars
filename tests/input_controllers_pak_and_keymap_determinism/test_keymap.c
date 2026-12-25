/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keymap determinism: the key names, bind, unbind and rebind, the statements of several seats on
 * one key, press and release state through the SDL event path and the factory reset, over poisoned
 * fresh processes and odd tick rates. */
#include <SDL3/SDL_scancode.h>
#include <string.h>

#include "det_support.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "motech/config.h"

enum { KEYS_MAX = 16, DURATION_MS = 600 };

/**
 * Digests every bind of the config and the keys of every target.
 * @param hash The digest.
 * @param config The config.
 */
static void digest_binds(DetHash *hash, const MoTechConfig *config) {
    Det_U64(hash, IN_KeymapSignature(config));
    Det_U64(hash, motech_config_bind_count(config));
    for (size_t i = 0; i < IN_KeymapNameCount(); ++i) {
        const char *command = motech_config_binding(config, IN_KeymapName(i));
        Det_Text(hash, command ? command : "");
    }
    for (int player = 0; player < IN_PLAYERS; ++player)
        for (int target = 0; target < IN_ACT_GAME_COUNT; ++target) {
            const char *names[KEYS_MAX];
            const size_t count = IN_KeymapKeysFor(config, player, target, names, KEYS_MAX);
            for (size_t i = 0; i < count; ++i)
                Det_Text(hash, names[i]);
            Det_U64(hash, count);
        }
    for (int target = 0; target < IN_MENU_COUNT; ++target) {
        const char *names[KEYS_MAX];
        const size_t count = IN_KeymapMenuKeysFor(config, target, names, KEYS_MAX);
        for (size_t i = 0; i < count; ++i)
            Det_Text(hash, names[i]);
        Det_U64(hash, IN_KeymapMenuPadKeys(target));
    }
}

/**
 * Every name parses to one source of its own, in either case, and every other name is refused.
 * @param hash The digest.
 * @param config The config.
 */
static void names_parse(DetHash *hash, MoTechConfig *config) {
    const size_t count = IN_KeymapNameCount();
    TEST_CHECK(count > 0 && IN_KeymapName(count) == nullptr);
    for (size_t i = 0; i < count; ++i) {
        const char *name = IN_KeymapName(i);
        MoTechInputSource source;
        TEST_CHECK(name && motech_config_key_parse(name, &source) == MOTECH_OK);
        for (size_t other = 0; other < i; ++other) {
            MoTechInputSource earlier;
            TEST_CHECK(motech_config_key_parse(IN_KeymapName(other), &earlier) == MOTECH_OK);
            TEST_CHECK(earlier.device != source.device || earlier.code != source.code);
        }
        char upper[16] = {0};
        for (size_t c = 0; name[c] && c + 1 < sizeof upper; ++c)
            upper[c] = name[c] >= 'a' && name[c] <= 'z' ? (char)(name[c] - 'a' + 'A') : name[c];
        MoTechInputSource same;
        TEST_CHECK(motech_config_key_parse(upper, &same) == MOTECH_OK && same.code == source.code);
        Det_Text(hash, name);
        Det_U64(hash, source.device);
        Det_U64(hash, source.code);
    }
    static const char *const refused[] = {"",       "banana", "pad32", "pad01", "mouse0",
                                          "mouse9", "f13",    ";",     "\""};
    const uint64_t before = IN_KeymapSignature(config);
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        TEST_CHECK(IN_KeymapAssign(config, refused[i], 0, IN_ACT_A) < 0);
        TEST_CHECK(IN_KeymapAssignMenu(config, refused[i], IN_MENU_UP) < 0);
    }
    TEST_CHECK(IN_KeymapAssign(config, "k", IN_PLAYERS, IN_ACT_A) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapAssign(config, "k", 0, IN_ACT_GAME_COUNT) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapAssign(config, "k", IN_PLAYER_ANY, IN_ACT_A) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapAssignMenu(config, "k", IN_MENU_COUNT) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_KeymapSignature(config) == before);
    for (int scancode = -1; scancode <= SDL_SCANCODE_COUNT; ++scancode)
        Det_U64(hash, IN_KeymapKeyCode(scancode));
    for (int button = -1; button <= 9; ++button)
        Det_U64(hash, IN_KeymapMouseCode(button));
    TEST_CHECK(IN_KeymapKeyCode(-1) == 0 && IN_KeymapKeyCode(SDL_SCANCODE_COUNT) == 0 &&
               IN_KeymapMouseCode(9) == 0);
}

/**
 * One key holds one game statement and one menu statement: a second seat takes the key over, and
 * release is exact.
 * @param hash The digest.
 * @param config The config.
 */
static void seats_share_keys(DetHash *hash, MoTechConfig *config) {
    const char *names[KEYS_MAX];
    /* No factory bind names C-left, so only the key bound here shows up for it. */
    TEST_CHECK(IN_KeymapAssign(config, "k", 1, IN_ACT_CLEFT) == MOTECH_OK);
    TEST_CHECK(IN_KeymapKeysFor(config, 1, IN_ACT_CLEFT, names, KEYS_MAX) == 1 &&
               !strcmp(names[0], "k"));
    TEST_CHECK(IN_KeymapAssignMenu(config, "k", IN_MENU_CONFIRM) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "k", 2, IN_ACT_B) == MOTECH_OK);
    TEST_CHECK(!strcmp(motech_config_binding(config, "k"), "+menu_confirm; +p3_b"));
    TEST_CHECK(IN_KeymapKeysFor(config, 1, IN_ACT_CLEFT, names, KEYS_MAX) == 0);
    TEST_CHECK(IN_KeymapRelease(config, "k", 1, IN_ACT_CLEFT) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_KeymapRelease(config, "k", 2, IN_ACT_B) == MOTECH_OK);
    TEST_CHECK(IN_KeymapRelease(config, "k", IN_PLAYER_MENU, IN_MENU_CONFIRM) == MOTECH_OK);
    TEST_CHECK(motech_config_binding(config, "k") == nullptr);
    TEST_CHECK(IN_KeymapRelease(config, "k", IN_PLAYER_MENU, IN_MENU_CONFIRM) ==
               MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(IN_KeymapAssign(config, "pad6", IN_PLAYER_ANY, IN_ACT_CUP) == MOTECH_OK);
    for (int player = 0; player < IN_PLAYERS; ++player)
        TEST_CHECK(IN_KeymapKeysFor(config, player, IN_ACT_CUP, names, KEYS_MAX) == 1);
    digest_binds(hash, config);
    TEST_CHECK(IN_KeymapRelease(config, "pad6", 3, IN_ACT_CUP) == MOTECH_OK);
    TEST_CHECK(IN_KeymapKeysFor(config, 0, IN_ACT_CUP, names, KEYS_MAX) == 0);
}

/**
 * The factory reset gives the first binds back whatever was bound, and the order of binds does not
 * show.
 * @param hash The digest.
 * @param config The config.
 */
static void reset_restores(DetHash *hash, MoTechConfig *config) {
    const uint64_t factory = IN_KeymapSignature(config);
    TEST_CHECK(IN_KeymapAssign(config, "i", 1, IN_ACT_STICK_UP) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "j", 2, IN_ACT_Z) == MOTECH_OK);
    const uint64_t forward = IN_KeymapSignature(config);
    TEST_CHECK(forward != factory);
    TEST_CHECK(motech_config_unbind(config, "i") == MOTECH_OK &&
               motech_config_unbind(config, "j") == MOTECH_OK);
    TEST_CHECK(IN_KeymapSignature(config) == factory);
    TEST_CHECK(IN_KeymapAssign(config, "j", 2, IN_ACT_Z) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "i", 1, IN_ACT_STICK_UP) == MOTECH_OK);
    TEST_CHECK(IN_KeymapSignature(config) == forward);
    motech_config_unbind_all(config);
    TEST_CHECK(motech_config_bind_count(config) == 0 && IN_KeymapFactory(config) == MOTECH_OK);
    TEST_CHECK(IN_KeymapSignature(config) == factory);
    digest_binds(hash, config);
}

/**
 * A key rebound to another seat while it is held leaves neither seat stuck.
 * @param hash The digest.
 * @param config The config.
 */
static void rebind_while_held(DetHash *hash, MoTechConfig *config) {
    TEST_CHECK(IN_KeymapAssign(config, "k", 0, IN_ACT_A) == MOTECH_OK);
    (void)Det_Frame(hash);
    InTest_Key(SDL_SCANCODE_K, true);
    (void)Det_Frame(hash);
    TEST_CHECK(IN_ActionDown(0, IN_ACT_A) && !IN_ActionDown(1, IN_ACT_A));
    TEST_CHECK(IN_KeymapAssign(config, "k", 1, IN_ACT_A) == MOTECH_OK);
    (void)Det_Frame(hash);
    Det_U64(hash, IN_ActionDown(0, IN_ACT_A));
    Det_U64(hash, IN_ActionDown(1, IN_ACT_A));
    InTest_Key(SDL_SCANCODE_K, false);
    (void)Det_Frame(hash);
    TEST_CHECK(!IN_ActionDown(0, IN_ACT_A) && !IN_ActionDown(1, IN_ACT_A));
    InTest_Key(SDL_SCANCODE_K, true);
    (void)Det_Frame(hash);
    TEST_CHECK(!IN_ActionDown(0, IN_ACT_A) && IN_ActionDown(1, IN_ACT_A));
    InTest_Key(SDL_SCANCODE_K, false);
    (void)Det_Frame(hash);
    TEST_CHECK(!IN_ActionDown(1, IN_ACT_A));
}

/**
 * Four seats on one keyboard, pressed and released by time. Variant 1 gives one key to another seat
 * and variant 2 holds one key longer.
 * @param hash The digest.
 * @param config The config.
 * @param run The run.
 */
static void timeline(DetHash *hash, MoTechConfig *config, const DetRun *run) {
    TEST_CHECK(IN_KeymapAssign(config, "i", 1, IN_ACT_STICK_UP) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "t", 2, IN_ACT_A) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "g", 2, IN_ACT_A) == MOTECH_OK);
    TEST_CHECK(IN_KeymapAssign(config, "n", run->variant == 1 ? 2 : 3, IN_ACT_Z) == MOTECH_OK);
    const unsigned late = run->variant == 2 ? 150 : 0;
    const DetStep steps[] = {
        {10, 1, SDL_SCANCODE_W, 0},         {30, 1, SDL_SCANCODE_I, 0},
        {50, 1, SDL_SCANCODE_T, 0},         {70, 1, SDL_SCANCODE_G, 0},
        {90, 1, SDL_SCANCODE_N, 0},         {120, 0, SDL_SCANCODE_T, 0},
        {200, 0, SDL_SCANCODE_W, 0},        {250, 0, SDL_SCANCODE_N, 0},
        {260, 1, SDL_SCANCODE_RETURN, 0},   {300, 0, SDL_SCANCODE_RETURN, 0},
        {310 + late, 0, SDL_SCANCODE_G, 0}, {480, 0, SDL_SCANCODE_I, 0},
    };
    size_t next = 0;
    bool third_was_held_by_one_key = false;
    for (unsigned frame = 0; frame < Det_Frames(run->hz, DURATION_MS); ++frame) {
        const DetStep *step;
        while ((step = Det_Due(steps, sizeof steps / sizeof steps[0], &next, run->hz, frame)) !=
               nullptr)
            InTest_Key(step->a, step->kind != 0);
        (void)Det_Frame(hash);
        const unsigned now_ms = frame * 1000u / run->hz;
        if (now_ms > 160 && now_ms < 280) {
            TEST_CHECK(IN_ActionDown(2, IN_ACT_A));
            third_was_held_by_one_key = true;
        }
        for (int player = 0; player < IN_PLAYERS; ++player)
            for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target)
                Det_U64(hash, IN_ActionDown(player, target));
        Det_Pads(hash, run->poison);
    }
    TEST_CHECK(third_was_held_by_one_key && next == sizeof steps / sizeof steps[0]);
    for (int player = 0; player < IN_PLAYERS; ++player)
        for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target)
            TEST_CHECK(!IN_ActionDown(player, target));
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
    MoTechConfig *config = IN_Config();
    TEST_CHECK(config != nullptr);
    digest_binds(&trace, config);
    names_parse(&trace, config);
    seats_share_keys(&trace, config);
    reset_restores(&trace, config);
    rebind_while_held(&trace, config);
    timeline(&trace, config, run);
    digest_binds(&state, config);
    Det_PluginStop();
    return (DetResult){trace.value, state.value};
}

int main(void) {
    Det_Matrix(scenario, 3);
    (void)puts("keymap determinism ok");
    return 0;
}

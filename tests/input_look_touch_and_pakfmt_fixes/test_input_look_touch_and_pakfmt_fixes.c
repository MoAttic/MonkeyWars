/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Values that are not finite, integers at their limits, players that do not exist, damaged notes,
 * odd surfaces and odd picture rates, and a touch button release the full event ring refused. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/src/ENGINE/CONTPAD/weapon_select.h"
#include "in_cpak.h"
#include "in_keyboard.h"
#include "in_look_host.h"
#include "in_map.h"
#include "in_mouse.h"
#include "in_pad.h"
#include "in_pak_seed.h"
#include "in_pakfmt.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_seat.h"
#include "in_test_support.h"
#include "in_touch.h"
#include "in_tune.h"
#include "motech/touch.h"

static MoTechCvarRegistry *registry;

static const int bad_index[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};
#define BAD_INDEXES (sizeof bad_index / sizeof *bad_index)

static int drain(void) {
    MoTechInputEvent event;
    int count = 0;
    while (IN_SdlPop(&event) == 1)
        ++count;
    return count;
}

static void fill_ring(void) {
    const MoTechInputEvent filler = {
        .type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    int pushed = 0;
    while (IN_SdlPush(&filler) == MOTECH_OK)
        TEST_CHECK(++pushed < 100000);
}

static void look_refuses_bad_values(void) {
    const double bad[] = {(double)NAN, (double)INFINITY, -(double)INFINITY};
    TEST_CHECK(IN_LookScheme(0, 2) == 1);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const NativeMouseLook value = {bad[i], 1.0};
        const NativeMouseLook angles = IN_LookMouseAngles(value);
        TEST_CHECK(angles.x == 0.0 && angles.y == 0.0);
        IN_LookDeferMouse(0, value);
        IN_LookStage(0, value);
        IN_ModernInputSample(0, (IN_Stick){(float)bad[i], 0}, (IN_Stick){0, (float)bad[i]}, value);
        const NativeMouseLook late = IN_LookLateOffset(0, bad[i]);
        TEST_CHECK(late.x == 0.0 && late.y == 0.0);
        const IN_ModernInput input = IN_ModernInputRead(0);
        TEST_CHECK(input.mouse.x == 0.0 && input.mouse.y == 0.0 && input.turn.x == 0.0);
        TEST_CHECK(input.move.x == 0.0f && input.aim.y == 0.0f);
        const NativeMouseLook step = IN_LookTakeStep(0);
        TEST_CHECK(step.x == 0.0 && step.y == 0.0);
    }
    const NativeMouseLook huge = IN_LookMouseAngles((NativeMouseLook){DBL_MAX, -DBL_MAX});
    const NativeMouseLook tiny = IN_LookMouseAngles((NativeMouseLook){DBL_TRUE_MIN, -DBL_TRUE_MIN});
    TEST_CHECK(isfinite(huge.x) && isfinite(huge.y) && isfinite(tiny.x) && isfinite(tiny.y));
    for (size_t i = 0; i < BAD_INDEXES; ++i) {
        const int player = bad_index[i];
        IN_LookDeferMouse(player, (NativeMouseLook){1, 1});
        IN_LookStage(player, (NativeMouseLook){1, 1});
        IN_ModernInputSample(player, (IN_Stick){1, 1}, (IN_Stick){1, 1}, (NativeMouseLook){1, 1});
        IN_LookClear(player);
        TEST_CHECK(!IN_LookScheme(player, 0) && !IN_LookScheme(0, player) &&
                   IN_LookCurrentScheme(player) == 0);
        TEST_CHECK(IN_ModernInputRead(player).has_sample == 0 && IN_LookTakeStep(player).x == 0.0);
        TEST_CHECK(IN_LookLateOffset(player, 0.5).x == 0.0);
    }
    TEST_CHECK(IN_LookLatePrimary(nullptr, 0.5) == 0);
}

/* Whatever the picture rate between two ticks, the counts of a tick arrive once and the late offset
 * stays finite. */
static void look_keeps_counts_at_odd_rates(void) {
    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        IN_LookClear(0);
        for (int picture = 1; picture <= rates[r]; ++picture) {
            IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1, -1});
            const NativeMouseLook late = IN_LookLateOffset(0, (double)picture / rates[r]);
            TEST_CHECK(isfinite(late.x) && isfinite(late.y) && late.x > 0.0);
        }
        const IN_ModernInput input = IN_ModernInputRead(0);
        TEST_CHECK(input.mouse.x == (double)rates[r] && input.mouse.y == (double)-rates[r]);
    }
    IN_LookClear(0);
}

static void mouse_and_keyboard_hold_their_limits(void) {
    const IN_MouseTune tune = {.vertical_ratio = 100};
    TEST_CHECK(IN_MouseSensitivityScale(INT_MIN) == 0.1 &&
               IN_MouseSensitivityScale(INT_MAX) == 32.0);
    const double bad[] = {(double)NAN, (double)INFINITY, DBL_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const NativeMouseLook out = IN_MouseUnits(&tune, INT_MAX, true, bad[i], 1.0);
        TEST_CHECK(out.x == 0.0 && out.y == 0.0);
    }
    TEST_CHECK(IN_MouseUnits(nullptr, 80, false, 1, 1).x == 0.0);
    TEST_CHECK(isfinite(IN_MouseUnits(&tune, 1, false, DBL_TRUE_MIN, -DBL_TRUE_MIN).y));

    IN_KeyboardTuning keyboard;
    IN_KeyboardDefaults(&keyboard);
    IN_WalkLatch walk = {0};
    TEST_CHECK(IN_KeyboardValid(&keyboard) && !IN_KeyboardValid(nullptr));
    TEST_CHECK(IN_WalkLevel(&walk, &keyboard, INT_MIN, INT_MAX) == INT_MAX / 2);
    TEST_CHECK(IN_WalkLevel(&walk, &keyboard, 1, INT_MIN) == INT_MIN / 2);
    keyboard.walk_speed = INT_MAX;
    TEST_CHECK(IN_WalkLevel(&walk, &keyboard, 1, 80) == 80 && !IN_KeyboardValid(&keyboard));
}

static void tune_and_seats_refuse_bad_indexes(void) {
    int low = 0, high = 0;
    for (size_t i = 0; i < BAD_INDEXES; ++i) {
        const int bad = bad_index[i];
        uint16_t motor = 7;
        MoTechSeatTuning tuning;
        TEST_CHECK(IN_TuneGet(bad, IN_TUNE_LOOK_SENSITIVITY) == 0 &&
                   !IN_TuneName(bad, IN_TUNE_LOOK_SENSITIVITY));
        IN_SeatUnbind(bad);
        IN_SeatInputKeyboard(bad);
        IN_SeatInputPad(bad);
        TEST_CHECK(IN_SeatBind(bad, nullptr) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatFamily(bad) == MOTECH_PROMPT_FAMILY_COUNT &&
                   IN_SeatPadFamily(bad) == MOTECH_PROMPT_FAMILY_COUNT);
        TEST_CHECK(IN_SeatFamilySet(bad, MOTECH_PROMPT_XBOX) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatLayoutSet(bad, MOTECH_SEAT_EAST_CONFIRM) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatLayout(bad) == MOTECH_SEAT_SOUTH_CONFIRM);
        TEST_CHECK(IN_SeatTuningRead(bad, &tuning) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatMotor(bad, 1.0f, &motor) == MOTECH_ERR_INVALID && motor == 7);
        TEST_CHECK(!IN_SeatTriggerDown(bad, 1.0f, true));
        TEST_CHECK(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, bad) == bad);
    }
    TEST_CHECK(IN_TuneGet(0, INT_MIN) == 0 && !IN_TuneRange(INT_MAX, &low, &high) &&
               !IN_TuneIsSeatRow(INT_MIN));
    uint16_t motor = 7;
    const float bad[] = {NAN, INFINITY, -INFINITY, -1.0f, 2.0f};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        TEST_CHECK(IN_SeatMotor(0, bad[i], &motor) == MOTECH_ERR_INVALID && motor == 7);
    TEST_CHECK(IN_SeatMotor(0, 1.0f, &motor) == MOTECH_OK && motor == UINT16_MAX);
    TEST_CHECK(IN_SeatMotor(0, FLT_TRUE_MIN, &motor) == MOTECH_OK && motor == 0);
    TEST_CHECK(!IN_SeatTriggerDown(0, NAN, false) && !IN_SeatTriggerDown(0, NAN, true));
}

static void pad_and_script_refuse_bad_players(void) {
    IN_PadFrame frame;
    for (size_t i = 0; i < BAD_INDEXES; ++i) {
        const int bad = bad_index[i];
        TEST_CHECK(IN_PadRead(bad, &frame) == MOTECH_ERR_INVALID && !IN_ActionDown(bad, IN_ACT_A));
        TEST_CHECK(!IN_ActionDown(0, bad) && IN_TakeWeaponInput(bad).held == 0);
        TEST_CHECK(!IN_ScriptPresent(bad) && IN_ScriptPad(bad, 0, 0, 0) == MOTECH_ERR_INVALID);
        IN_PadNumberKey(bad);
    }
    TEST_CHECK(IN_PadRead(0, nullptr) == MOTECH_ERR_INVALID &&
               IN_PadRead(0, &frame) == MOTECH_ERR_CONTRACT);
    IN_PadSnapshot(nullptr);
    IN_PadLatch(nullptr);
    IN_PadReadAll(nullptr);
    IN_PadStatusAll(nullptr);
    const int sticks[] = {INT_MIN, INT16_MIN, -IN_STICK_MAX - 1, IN_STICK_MAX + 1, INT_MAX};
    for (size_t i = 0; i < sizeof sticks / sizeof *sticks; ++i)
        TEST_CHECK(IN_ScriptPad(1, 0, sticks[i], 0) == MOTECH_ERR_INVALID &&
                   IN_ScriptPad(1, 0, 0, sticks[i]) == MOTECH_ERR_INVALID);
    TEST_CHECK(!IN_ScriptPresent(1) && drain() == 0);
}

static void map_refuses_cut_commands(void) {
    const char *cut[] = {"", "+", "+p", "+p1", "+p1_", "+p0_a", "+p5_a", "+menu_", "+menu", "p1_a"};
    for (size_t i = 0; i < sizeof cut / sizeof *cut; ++i) {
        const size_t bytes = strlen(cut[i]) + 1;
        char *exact = malloc(bytes);
        TEST_CHECK(exact);
        memcpy(exact, cut[i], bytes);
        int player = 0, target = 0;
        TEST_CHECK(!IN_CommandParse(exact, &player, &target));
        free(exact);
    }
    char text[16];
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, text, 0) &&
               !IN_TargetCommand(INT_MAX, IN_ACT_A, text, sizeof text));
    TEST_CHECK(!IN_MenuCommand(INT_MIN, text, sizeof text) &&
               !IN_PadTargetCommand(INT_MAX, text, sizeof text));
    TEST_CHECK(!IN_TargetName(-1) && !IN_MenuTargetName(IN_MENU_COUNT));
}

/* Exact heap sizes, so a read or a write past a record is a sanitizer finding. */
static void pak_records_stay_inside_their_bytes(void) {
    uint8_t *packet = malloc(IN_PAKFMT_PLAYER_BYTES);
    uint8_t *record = malloc(IN_PAKFMT_CONTROL_BYTES);
    uint8_t *image = malloc(IN_CPAK_BYTES);
    uint8_t *again = malloc(IN_CPAK_BYTES);
    TEST_CHECK(packet && record && image && again);
    const uint8_t fills[] = {0x00, 0x5A, 0xFF};
    for (size_t i = 0; i < sizeof fills; ++i) {
        memset(packet, fills[i], IN_PAKFMT_PLAYER_BYTES);
        memset(record, fills[i], IN_PAKFMT_CONTROL_BYTES);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD && packet[0] == fills[i]);
        TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_BAD && record[0] == fills[i]);
        in_pakfmt_players_encode(packet);
        in_pakfmt_control_encode(record);
        TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART && packet[0x08] == fills[i]);
        TEST_CHECK(in_pakfmt_control_decode(record) == IN_PAKFMT_CART && record[0] == fills[i]);
    }
    TEST_CHECK(in_pakfmt_players_decode(nullptr) == IN_PAKFMT_BAD &&
               in_pakfmt_control_decode(nullptr) == IN_PAKFMT_BAD);
    IN_PakSeedCard(nullptr, 1);
    IN_PakSeedCard(image, UINT32_MAX);
    IN_PakSeedCard(again, UINT32_MAX);
    TEST_CHECK(!memcmp(image, again, IN_CPAK_BYTES) && IN_CpakIdOk(image + 0x20) &&
               !IN_CpakIdOk(nullptr));
    memcpy(packet, image + (size_t)IN_CPAK_FIRST_DATA_PAGE * IN_CPAK_PAGE, IN_PAKFMT_PLAYER_BYTES);
    TEST_CHECK(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART);
    uint8_t data[32];
    memset(data, 0xFF, sizeof data);
    (void)IN_CpakDataCrc(data);
    TEST_CHECK(IN_CpakAddressCrc(UINT16_MAX) < 32);
    free(packet);
    free(record);
    free(image);
    free(again);
}

static void touch_takes_odd_surfaces(void) {
    const float sizes[][2] = {
        {1, 1}, {1337, 777}, {419, 1999}, {FLT_MAX, FLT_MAX}, {FLT_TRUE_MIN, 1}};
    TEST_CHECK(motech_cvar_set(registry, "in_touch", "1") == MOTECH_OK);
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        TEST_CHECK(IN_TouchSurface(sizes[i][0], sizes[i][1]) == MOTECH_OK);
        for (int corner = 0; corner < 4; ++corner) {
            const float x = (float)(corner % 2), y = corner < 2 ? 0.0f : 1.0f;
            TEST_CHECK(IN_TouchFinger(UINT32_MAX, x, y, true) == MOTECH_OK);
            TEST_CHECK(IN_TouchFinger(UINT32_MAX, 1.0f - x, 1.0f - y, true) == MOTECH_OK);
            TEST_CHECK(IN_TouchFinger(UINT32_MAX, NAN, NAN, false) == MOTECH_OK);
            (void)drain();
        }
    }
    /* One finger more than the set holds is refused, and every lift still works. */
    TEST_CHECK(IN_TouchSurface(1337, 777) == MOTECH_OK);
    for (uint32_t id = 0; id < MOTECH_TOUCH_MAX_FINGERS; ++id)
        TEST_CHECK(IN_TouchFinger(id, 0.9f, 0.1f, true) == MOTECH_OK);
    TEST_CHECK(IN_TouchFinger(MOTECH_TOUCH_MAX_FINGERS, 0.9f, 0.1f, true) == MOTECH_ERR_FULL);
    IN_TouchReset();
    (void)drain();
}

/* A button release the full ring refused is queued again, by the next sample of a finger or by a
 * reset. */
static void touch_release_survives_a_full_ring(bool by_reset) {
    const float w = 1337, h = 777;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_cvar_set(registry, "in_touch", "1") == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(w, h, MOTECH_VIEWPORT_LANDSCAPE, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(w, h) == MOTECH_OK);
    const MoTechViewportRect b = layout.buttons[1];
    const float x = (b.x + b.w / 2) / w, y = (b.y + b.h / 2) / h;
    MoTechInputEvent held[4];
    TEST_CHECK(IN_TouchFinger(2, 0.9f, 0.1f, true) == MOTECH_OK);
    TEST_CHECK(IN_TouchFinger(1, x, y, true) == MOTECH_OK);
    (void)drain();
    TEST_CHECK(IN_SdlHeld(held, 4) == 2);
    fill_ring();
    TEST_CHECK(IN_TouchFinger(1, x, y, false) == MOTECH_ERR_FULL);
    (void)drain();
    if (by_reset)
        IN_TouchReset();
    else
        TEST_CHECK(IN_TouchFinger(2, 0.9f, 0.2f, true) == MOTECH_OK);
    TEST_CHECK(IN_SdlHeld(held, 4) == 0);
    IN_TouchReset();
    (void)drain();
}

int main(void) {
    registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    look_refuses_bad_values();
    look_keeps_counts_at_odd_rates();
    mouse_and_keyboard_hold_their_limits();
    tune_and_seats_refuse_bad_indexes();
    pad_and_script_refuse_bad_players();
    map_refuses_cut_commands();
    pak_records_stay_inside_their_bytes();
    touch_takes_odd_surfaces();
    touch_release_survives_a_full_ring(false);
    touch_release_survives_a_full_ring(true);
    motech_cvar_registry_destroy(registry);
    puts("input_look_touch_and_pakfmt_fixes ok");
    return 0;
}

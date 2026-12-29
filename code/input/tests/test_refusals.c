/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the input modules refuse: null arguments, values that are not finite, damaged scripts, a full event ring
 * and a Controller Pak that cannot be saved. No plugin is built.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_capture.h"
#include "in_keymap.h"
#include "in_look_host.h"
#include "in_map.h"
#include "in_pak.h"
#include "in_rig.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_test_support.h"

/* More than the ring of in_sdl.c holds. */
enum { RING_OVERFILL = 2048 };

/**
 * Empties the event ring.
 * @return The number of events taken.
 */
static int drain(void)
{
    MoTechInputEvent event;
    int count = 0;
    while (IN_SdlPop(&event) == 1)
        ++count;
    return count;
}

/**
 * A button event of the keyboard.
 * @param code Key code.
 * @param value Zero for a release.
 * @return The event.
 */
static MoTechInputEvent key_event(uint32_t code, float value)
{
    return (MoTechInputEvent){.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_KEYBOARD, .code = code, .value = value};
}

/**
 * A capture takes no missing or damaged press and keeps running until a real one.
 */
static void capture_refuses_damaged_presses(void)
{
    char name[IN_CAPTURE_NAME] = {0};
    TEST_CHECK(IN_CaptureBegin() && !IN_CaptureBegin());
    const MoTechInputEvent damaged = key_event('a', NAN);
    TEST_CHECK(!IN_CaptureFeed(nullptr) && !IN_CaptureFeed(&damaged));
    TEST_CHECK(IN_CaptureActive() && IN_CapturePoll(name) == 0);
    const MoTechInputEvent press = key_event('a', 1.0f);
    TEST_CHECK(IN_CaptureFeed(&press));
    TEST_CHECK(IN_CapturePoll(nullptr) == -1);
    TEST_CHECK(IN_CapturePoll(name) == 1 && !strcmp(name, "a"));
    TEST_CHECK(IN_CapturePoll(name) == -1);
}

/**
 * The bind grammar and the map refuse missing arguments.
 */
static void map_refuses_null_arguments(void)
{
    int player = 0;
    int target = 0;
    IN_MapIds ids;
    TEST_CHECK(!IN_CommandParse("+a", nullptr, &target) && !IN_CommandParse("+a", &player, nullptr));
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, nullptr, 8) && !IN_MenuCommand(IN_MENU_UP, nullptr, 8) &&
               !IN_PadTargetCommand(IN_ACT_A, nullptr, 8));
    TEST_CHECK(IN_MapDefine(nullptr, &ids) == MOTECH_ERR_INVALID);
}

/**
 * The ring refuses values that are not finite, keeps a release it could not queue held, and a focus loss on a full ring
 * ends and releases the buttons once there is room.
 */
static void ring_refuses_and_recovers(void)
{
    MoTechInputEvent bad = key_event('a', INFINITY);
    TEST_CHECK(IN_SdlPush(nullptr) == MOTECH_ERR_INVALID && IN_SdlPush(&bad) == MOTECH_ERR_INVALID);
    bad = (MoTechInputEvent){.type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = NAN};
    TEST_CHECK(IN_SdlPush(&bad) == MOTECH_ERR_INVALID);
    const SDL_Event motion = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .yrel = NAN}};
    IN_SdlMouseCaptured(true);
    IN_SdlEvent(&motion);
    IN_SdlMouseCaptured(false);
    const SDL_Event endless = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = INFINITY}};
    IN_SdlEvent(&endless);
    IN_SdlEvent(nullptr);
    TEST_CHECK(IN_SdlPop(nullptr) == 0 && IN_SdlHeld(nullptr, 4) == 0 && drain() == 0);
    const SDL_Event huge = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = 1e30f}};
    IN_SdlEvent(&huge);
    const int wheel_events = drain();
    TEST_CHECK(wheel_events > 0 && wheel_events <= 64);

    const MoTechInputEvent press = key_event('a', 1.0f);
    const MoTechInputEvent release = key_event('a', 0.0f);
    MoTechInputEvent held[4];
    TEST_CHECK(IN_SdlPush(&press) == MOTECH_OK);
    int pushed = 0;
    const MoTechInputEvent filler = {.type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    while (pushed < RING_OVERFILL && IN_SdlPush(&filler) == MOTECH_OK)
        ++pushed;
    TEST_CHECK(pushed < RING_OVERFILL);
    TEST_CHECK(IN_SdlPush(&release) == MOTECH_ERR_FULL && IN_SdlHeld(held, 4) == 1);
    const SDL_Event lost = {.window = {.type = SDL_EVENT_WINDOW_FOCUS_LOST}};
    IN_SdlEvent(&lost);
    TEST_CHECK(IN_SdlHeld(held, 4) == 1);
    (void)drain();
    IN_SdlEvent(&lost);
    TEST_CHECK(IN_SdlHeld(held, 4) == 0 && drain() == 1);
}

/**
 * A scripted change the full ring refused is sent again by the next call.
 */
static void script_resends_what_was_refused(void)
{
    const MoTechInputEvent filler = {.type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    int pushed = 0;
    while (pushed < RING_OVERFILL && IN_SdlPush(&filler) == MOTECH_OK)
        ++pushed;
    TEST_CHECK(IN_ScriptPad(2, 0x8000u, 40, -40) == MOTECH_ERR_FULL);
    (void)drain();
    TEST_CHECK(IN_ScriptPad(2, 0x8000u, 40, -40) == MOTECH_OK && drain() == 3);
    TEST_CHECK(IN_ScriptPad(2, 0x8000u, 40, -40) == MOTECH_OK && drain() == 0);
    TEST_CHECK(IN_ScriptPad(2, 0, 0, 0) == MOTECH_OK && drain() == 3);
    TEST_CHECK(!IN_ScriptPresent(-1) && !IN_ScriptPresent(IN_PLAYERS) && IN_ScriptPresent(2));
}

/**
 * Writes a script file in the working folder of the test.
 * @param path File name.
 * @param text Content.
 */
static void write_script(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    TEST_CHECK(f != nullptr);
    TEST_CHECK(fputs(text, f) >= 0);
    TEST_CHECK(fclose(f) == 0);
}

/**
 * Loads a script that must be refused.
 * @param path Scratch file name.
 * @param text The script.
 * @param pad True for a pad script, false for a key script.
 */
static void refused(const char *path, const char *text, bool pad)
{
    write_script(path, text);
    TEST_CHECK(IN_RigLoad(pad ? path : nullptr, pad ? nullptr : path) == MOTECH_ERR_INVALID);
    IN_RigStop();
}

/**
 * The rig refuses damaged lines and runs the good ones on their frames.
 */
static void rig_refuses_damaged_scripts(void)
{
    static const char *const path = "in_test_refusals.script";
    static const char *const bad_pads[] = {
        "1 1 a\n",           "1 1 a sideways\n", "1 5 a down\n",   "1 0 plug\n",
        "-1 1 plug\n",       "x 1 unplug\n",     "1 1 unplug now\n", "1 1 nobutton down\n",
        "1 1 a down extra\n", "99999999999999999999 1 plug\n",
    };
    static const char *const bad_keys[] = {"1 4\n", "1 4 2\n", "1 0 1\n", "1 100000 1\n", "1 4 1 1\n", "1.5 4 1\n"};
    for (size_t i = 0; i < sizeof bad_pads / sizeof bad_pads[0]; ++i)
        refused(path, bad_pads[i], true);
    for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i)
        refused(path, bad_keys[i], false);

    char longer[256];
    memset(longer, ' ', sizeof longer);
    memcpy(longer + sizeof longer - 8, "1 4 1\n", 7);
    refused(path, longer, false);

    TEST_CHECK(IN_RigLoad("in_test_no_such.script", nullptr) == MOTECH_ERR_IO);
    write_script(path, "# a comment\n\n1 1 a down\n2 1 plug ps5\n3 1 unplug\n");
    TEST_CHECK(IN_RigLoad(path, nullptr) == MOTECH_OK);
    IN_RigStop();

    TEST_CHECK(IN_KeymapInit() == MOTECH_OK);
    (void)drain();
    write_script(path, "2 4 1\nbroken\n3 4 0");
    TEST_CHECK(IN_RigLoad(nullptr, path) == MOTECH_ERR_INVALID);
    IN_RigTick();
    TEST_CHECK(drain() == 0);
    MoTechInputEvent event;
    IN_RigTick();
    TEST_CHECK(IN_SdlPop(&event) == 1 && event.value == 1.0f && event.code == IN_KeymapKeyCode(SDL_SCANCODE_A));
    IN_RigTick();
    TEST_CHECK(IN_SdlPop(&event) == 1 && event.value == 0.0f && drain() == 0);
    IN_RigStop();
    TEST_CHECK(remove(path) == 0);
}

/**
 * The look store refuses bad players, a missing output and values that are not finite.
 */
static void look_refuses_bad_values(void)
{
    TEST_CHECK(IN_LookCurrentScheme(-1) == 0 && IN_LookCurrentScheme(IN_PLAYERS) == 0);
    IN_LookClear(-1);
    IN_LookClear(IN_PLAYERS);
    TEST_CHECK(IN_LookLatePrimary(nullptr) == 0);
    IN_ModernInputSample(IN_PLAYERS, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1.0, 1.0});
    TEST_CHECK(IN_LookScheme(0, 2));
    IN_ModernInputSample(0, (IN_Stick){NAN, 0.0f}, (IN_Stick){0.0f, INFINITY}, (NativeMouseLook){5.0, NAN});
    IN_LookDeferMouse(0, (NativeMouseLook){NAN, 1.0});
    IN_LookStage(0, (NativeMouseLook){INFINITY, 0.0}, (NativeMouseLook){0});
    const NativeMouseLook step = IN_LookTakeStep(0);
    const IN_ModernInput input = IN_ModernInputRead(0);
    TEST_CHECK(step.x == 0.0 && step.y == 0.0);
    TEST_CHECK(input.mouse.x == 0.0 && input.mouse.y == 0.0 && input.turn.x == 0.0);
    TEST_CHECK(input.move.x == 0.0f && input.move.y == 0.0f && input.aim.x == 0.0f && input.aim.y == 0.0f);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1e308, 0.0});
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1e308, 0.0});
    TEST_CHECK(isfinite(IN_ModernInputRead(0).mouse.x));
}

static bool fail_writes;

static MoTechFsKind card_kind(void *self, const char *path)
{
    (void)self;
    (void)path;
    return MOTECH_FS_MISSING;
}

static int card_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    (void)path;
    (void)max;
    (void)data;
    (void)size;
    return MOTECH_ERR_IO;
}

static int card_write(void *self, const char *path, const void *data, size_t size)
{
    (void)self;
    (void)path;
    (void)data;
    (void)size;
    return fail_writes ? MOTECH_ERR_IO : MOTECH_OK;
}

/**
 * A changed card that cannot be saved stays in its slot when the cvar names another file, and leaves once it is saved.
 */
static void pak_keeps_an_unsaved_card(void)
{
    static const MoTechFs card_fs = {.kind = card_kind, .read = card_read, .write = card_write};
    MoTechCvarRegistry *cvars = motech_engine_cvars(InTest_Engine());
    uint8_t block[IN_PAK_BLOCK_BYTES];
    uint8_t back[IN_PAK_BLOCK_BYTES];
    memset(block, 0x5A, sizeof block);
    TEST_CHECK(IN_PakInit(nullptr, &card_fs) == MOTECH_ERR_INVALID && IN_PakInit(cvars, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(cvars, &card_fs) == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(cvars, "in_pak1", "first.mpk") == MOTECH_OK);
    TEST_CHECK(IN_PakWrite(0, 40, block) == MOTECH_OK);
    fail_writes = true;
    TEST_CHECK(motech_cvar_set(cvars, "in_pak1", "second.mpk") == MOTECH_OK);
    TEST_CHECK(IN_PakRead(0, 40, back) == MOTECH_OK && !memcmp(back, block, sizeof block));
    TEST_CHECK(IN_PakFlush(1) == MOTECH_ERR_IO);
    fail_writes = false;
    TEST_CHECK(IN_PakRead(0, 40, back) == MOTECH_OK && memcmp(back, block, sizeof block) != 0);
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
}

int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    capture_refuses_damaged_presses();
    map_refuses_null_arguments();
    ring_refuses_and_recovers();
    script_resends_what_was_refused();
    rig_refuses_damaged_scripts();
    look_refuses_bad_values();
    pak_keeps_an_unsaved_card();
    IN_SdlShutdown();
    InTest_Destroy();
    printf("input refusals passed\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input rig runs each script line at its frame and skips every comment line. The capture, the
 * log, the pack repairs, the renderer host table and the Android installer refuse hostile input. */
#include "assets/model_events.h"
#include "assets/particle_sounds.h"
#include "input/in_capture.h"
#include "input/in_keymap.h"
#include "input/in_log.h"
#include "input/in_rig.h"
#include "input/in_sdl.h"
#include "renderer/r_host.h"
#include "sys/android/android_installer.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(bool ok, const char *what, int line) {
    if (ok)
        return;
    (void)fprintf(stderr, "input_rig_assets_and_installer_fixes:%d: %s\n", line, what);
    ++failures;
}
#define CHECK(x) check((x), #x, __LINE__)

static const char *const key_file = "rig_keys.txt";
static const char *const pad_file = "rig_pads.txt";

static void write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (!f || fputs(text, f) < 0 || fclose(f) != 0)
        exit(2);
}

/* Ticks the rig one frame and returns the key events it pushed. */
static int tick(MoTechInputEvent *out, int capacity) {
    IN_RigTick();
    int count = 0;
    MoTechInputEvent event;
    while (IN_SdlPop(&event) == 1) {
        if (count < capacity)
            out[count] = event;
        ++count;
    }
    return count;
}

static bool is_key(const MoTechInputEvent *event, int scancode, bool down) {
    return event->code == IN_KeymapKeyCode(scancode) && (event->value != 0.0f) == down;
}

static void test_key_lines_run_at_their_frame(void) {
    MoTechInputEvent got[4];
    IN_RigStop();
    write_file(key_file, "3 5 1\n1 4 1\n2 6 1\n2 6 0\n");
    CHECK(IN_RigLoad(nullptr, key_file) == MOTECH_OK);
    CHECK(tick(got, 4) == 1 && is_key(&got[0], 4, true));
    /* Lines of one frame keep their order. */
    CHECK(tick(got, 4) == 2 && is_key(&got[0], 6, true) && is_key(&got[1], 6, false));
    CHECK(tick(got, 4) == 1 && is_key(&got[0], 5, true));
    /* A script added later with a frame already gone runs at the next tick and replays nothing. */
    write_file(key_file, "9 8 1\n1 7 1\n");
    CHECK(IN_RigLoad(nullptr, key_file) == MOTECH_OK);
    CHECK(tick(got, 4) == 1 && is_key(&got[0], 7, true));
    CHECK(tick(got, 4) == 0);
    IN_RigStop();
    CHECK(tick(got, 4) == 0);
}

static int joysticks(void) {
    int count = 0;
    SDL_free(SDL_GetJoysticks(&count));
    return count;
}

static void test_pad_lines_run_at_their_frame(void) {
    MoTechInputEvent got[1];
    IN_RigStop();
    (void)SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    if (!SDL_Init(SDL_INIT_JOYSTICK)) {
        CHECK(!"SDL joystick init");
        return;
    }
    const int before = joysticks();
    write_file(pad_file, "2 1 unplug\n1 1 plug xbox\n");
    CHECK(IN_RigLoad(pad_file, nullptr) == MOTECH_OK);
    (void)tick(got, 1);
    CHECK(joysticks() == before + 1);
    (void)tick(got, 1);
    CHECK(joysticks() == before);
    IN_RigStop();
    SDL_Quit();
}

static void test_long_comment_lines(void) {
    char script[512];
    char words[201];
    memset(words, 'x', sizeof words - 1);
    words[sizeof words - 1] = '\0';

    IN_RigStop();
    (void)snprintf(script, sizeof script, "# %s\n  #%s\n1 4 1\n", words, words);
    write_file(key_file, script);
    CHECK(IN_RigLoad(nullptr, key_file) == MOTECH_OK);
    write_file(pad_file, script);
    CHECK(IN_RigLoad(pad_file, nullptr) == MOTECH_ERR_INVALID); /* the key line is no pad line */
    (void)snprintf(script, sizeof script, "# %s\n", words);
    write_file(pad_file, script);
    CHECK(IN_RigLoad(pad_file, nullptr) == MOTECH_OK);

    /* A long line that is no comment is still refused. */
    (void)snprintf(script, sizeof script, "1 4 1 %s\n", words);
    write_file(key_file, script);
    CHECK(IN_RigLoad(nullptr, key_file) == MOTECH_ERR_INVALID);
    CHECK(IN_RigLoad("no/such/script", nullptr) == MOTECH_ERR_IO);
    IN_RigStop();
}

static void test_capture(void) {
    char name[IN_CAPTURE_NAME];
    MoTechInputEvent event = {
        .type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_KEYBOARD, .value = NAN};
    event.code = IN_KeymapKeyCode(SDL_SCANCODE_A);
    CHECK(IN_CapturePoll(nullptr) == -1);
    CHECK(!IN_CaptureFeed(&event) && IN_CapturePoll(name) == -1);
    CHECK(IN_CaptureBegin() && !IN_CaptureBegin());
    CHECK(!IN_CaptureFeed(nullptr) && !IN_CaptureFeed(&event) && IN_CaptureActive());
    MoTechInputEvent seat = {
        .type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_GAMEPAD, .value = 1.0f};
    seat.code = UINT32_MAX;
    CHECK(IN_CaptureFeed(&seat) && IN_CaptureActive());
    event.value = 1.0f;
    CHECK(IN_CaptureFeed(&event) && IN_CapturePoll(name) == 1 && strcmp(name, "a") == 0);
    CHECK(IN_CaptureBegin());
    IN_CaptureCancel();
    CHECK(IN_CapturePoll(name) == -1);
}

static void test_log(void) {
    char text[600];
    memset(text, 'y', sizeof text - 1);
    text[sizeof text - 1] = '\0';
    IN_Log(MOTECH_LOG_ERROR, "%s", text);
}

static void test_repairs(void) {
    uint8_t *tiny = calloc(1, 8);
    if (!tiny)
        exit(2);
    void *out = tiny;
    size_t out_size = 1;
    const char *why = nullptr;
    CHECK(pack_model_events_repair(tiny, 8, &out, &out_size, nullptr, &why) == -1 && !out &&
          !out_size && why);
    CHECK(pack_model_events_repair(nullptr, 0, &out, &out_size, nullptr, nullptr) == -1);
    CHECK(pack_particle_sounds_repair(tiny, 8, nullptr, &why) == -1 && why);
    CHECK(pack_particle_sounds_repair(nullptr, SIZE_MAX, nullptr, nullptr) == -1);
    free(tiny);
}

static void test_host_table(void) {
    const R_HostSys *sys = R_HostGetSys();
    CHECK(!sys->init(nullptr));
    CHECK(!sys->set_brightness(-1) && !sys->set_brightness(101));
    CHECK(!sys->set_texture_filter(-1) && !sys->set_texture_filter(99));
    CHECK(!sys->set_window_mode(-1) && !sys->set_window_mode(99));
}

static void test_installer(void) {
    char err[256] = "";
    AndroidInstallerRomInfo info;
    AndroidInstallerResult result;
    CHECK(!AndroidInstaller_InspectRom(nullptr, "x", &info, err, sizeof err) && err[0]);
    CHECK(!AndroidInstaller_InspectRom(&inst_game, "", &info, nullptr, 0));
    CHECK(!AndroidInstaller_InspectRom(&inst_game, "no/such/rom", &info, err, sizeof err) &&
          err[0] && !info.id[0]);
    write_file("not_a_rom.z64", "not a rom");
    char small[8];
    CHECK(!AndroidInstaller_InspectRom(&inst_game, "not_a_rom.z64", nullptr, small, sizeof small));
    CHECK(strlen(small) == sizeof small - 1);

    const char *paths[] = {"not_a_rom.z64", nullptr};
    CHECK(!AndroidInstaller_PrepareStage(&inst_game, paths, 0, "stage", &result, err, sizeof err));
    CHECK(!AndroidInstaller_PrepareStage(&inst_game, paths, SIZE_MAX, "stage", &result, err,
                                         sizeof err));
    CHECK(!AndroidInstaller_PrepareStage(&inst_game, paths, 1, "", &result, err, sizeof err));
    CHECK(!AndroidInstaller_PrepareStage(&inst_game, paths, 1, "stage", &result, err, sizeof err));
    CHECK(strstr(err, "ROM #1") && result.dump_count == 0);
    CHECK(!AndroidInstaller_PrepareStage(&inst_game, paths + 1, 1, "stage", &result, err,
                                         sizeof err) &&
          err[0]);
}

int main(void) {
    CHECK(IN_KeymapInit() == MOTECH_OK);
    test_key_lines_run_at_their_frame();
    test_pad_lines_run_at_their_frame();
    test_long_comment_lines();
    test_capture();
    test_log();
    test_repairs();
    test_host_table();
    test_installer();
    return failures ? 1 : 0;
}

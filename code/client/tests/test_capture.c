/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The still capture at its bounds: camera positions that are no tick, stills no picture wrote, the longest tick list and
 * folder name, and refused setups. The save seam is a fake, so no test writes a picture. */
#include "client/cl_capture.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_format.h"
#include "qcommon/com_tick_shot.h"
#include "test_check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int saves;
static char last_path[512];

/**
 * Records the path instead of writing a picture.
 *
 * @param path Path of the still.
 * @return True.
 */
static bool fake_save(const char *path) {
    ++saves;
    Com_Text(last_path, sizeof last_path, "%s", path);
    return true;
}

/**
 * Opens a capture into the folder "s".
 *
 * @param flyover Flyover tick list.
 * @param match Match tick list.
 * @return What CL_CaptureOpen answered.
 */
static bool open_capture(const char *flyover, const char *match) {
    char error[256];
    const CL_CaptureSetup setup = {
        .flyover_ticks = flyover, .match_ticks = match, .directory = "s", .save = fake_save};
    saves = 0;
    return CL_CaptureOpen(&setup, error, sizeof error);
}

/** A camera position that is no number or lies before the start takes no tick. */
static void positions_that_are_no_tick(void) {
    static const float bad[] = {NAN, INFINITY, -INFINITY, -1.0f};
    Test_Check(open_capture("0,30", ""), "a flyover list opens");
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Capture_FrameBuilt(1, bad[i], 0, 1);
        CL_CapturePicture();
    }
    Test_Check(saves == 0, "no still for no tick");
    Capture_FrameBuilt(1, 0.0f, 0, 1);
    CL_CapturePicture();
    Capture_FrameBuilt(1, 1.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 2 && strcmp(last_path, "s/flyover_000030.ppm") == 0, "both stills follow");
    Test_Check(CL_CaptureClose(), "and nothing was missed");

    Test_Check(open_capture("5,108000", ""), "the highest tick is a list");
    Capture_FrameBuilt(1, 1e30f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 0 && !CL_CaptureClose(), "a position past every tick misses them all");
}

/** A tick that was taken and never written is a failed capture, not a complete one. */
static void stills_no_picture_wrote(void) {
    Test_Check(open_capture("", "0"), "one match still");
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    Test_Check(!CL_CaptureClose() && saves == 0, "closing before its picture fails the capture");

    Test_Check(open_capture("", "0,1"), "two match stills");
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && strcmp(last_path, "s/match_000001.ppm") == 0, "the later still");
    Test_Check(!CL_CaptureClose(), "the overwritten still fails the capture");
}

/** The longest folder name and tick list pass, one more refuses, and a refusal starts nothing. */
static void setup_bounds(void) {
    char error[256], folder[385], list[COM_TICK_SHOT_MAX * 4 + 8];
    memset(folder, 'd', sizeof folder);
    folder[383] = 0;
    CL_CaptureSetup setup = {
        .flyover_ticks = "0", .match_ticks = "", .directory = folder, .save = fake_save};
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "a folder of 383 bytes");
    saves = 0;
    Capture_FrameBuilt(1, 0.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && strlen(last_path) == 383 + strlen("/flyover_000000.ppm"),
               "the path is whole");
    Test_Check(CL_CaptureClose(), "it closes");
    folder[383] = 'd';
    folder[384] = 0;
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && !CL_CaptureLockstep(),
               "a folder of 384 bytes refuses");

    size_t used = 0;
    for (int i = 0; i <= COM_TICK_SHOT_MAX; ++i)
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%d", i ? "," : "", i);
    Test_Check(!open_capture(list, ""), "one still too many");
    *strrchr(list, ',') = 0;
    Test_Check(open_capture(list, "") && CL_CaptureClose() == false, "the longest list, all missed");
    static const char *const bad[] = {"108001", "-1", "1,1",  "2,1",      "1,",
                                      ",1",     " 1", "1x",   "nan",      "99999999999999999999",
                                      "1,,2",   "+1", "0x10", "1.000000", nullptr};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!open_capture(bad[i], "") && !CL_CaptureLockstep(), "a malformed list refuses");
    Test_Check(!CL_CaptureOpen(nullptr, error, sizeof error), "no setup refuses");
    Test_Check(!CL_CaptureOpen(nullptr, nullptr, 0), "with no room for the reason too");
}

/** A seed writes nothing through a missing profile or a slot that is no player. */
static void seed_refusals(void) {
    char error[256];
    const CL_CaptureSetup setup = {.flyover_ticks = "", .match_ticks = "", .badge_seed = 984};
    unsigned char profile[400] = {0}, zero[400] = {0};
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "a seed alone opens");
    Capture_SeedProfile(0, nullptr);
    Capture_SeedProfile(-1, profile);
    Test_Check(memcmp(profile, zero, sizeof profile) == 0, "nothing written");
    Capture_SeedProfile(0, profile);
    Test_Check(memcmp(profile, zero, sizeof profile) != 0, "a player is seeded");
    Test_Check(CL_CaptureClose(), "it closes");
}

/**
 * Runs the capture bounds.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    positions_that_are_no_tick();
    stills_no_picture_wrote();
    setup_bounds();
    seed_refusals();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The still capture: a list takes each of its ticks once and in order, the flyover follows its camera and the match its
 * built frames, and a run that ends early names what it missed. The picture is a fake that keeps the paths. */
#include <stdio.h>
#include <string.h>

#include "client/cl_capture.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_tick_shot.h"
#include "test_check.h"

static char saved[8][64];
static int saves;
static bool refuse_save;

/**
 * Keeps the path of a still.
 *
 * @param path The file asked for.
 * @return False while the test refuses the write.
 */
static bool fake_save(const char *path) {
    if (refuse_save)
        return false;
    (void)snprintf(saved[saves++], sizeof saved[0], "%s", path);
    return true;
}

/**
 * Opens a capture into the folder s.
 *
 * @param flyover The flyover list.
 * @param match The match list.
 * @return True when the capture took the lists.
 */
static bool open_capture(const char *flyover, const char *match) {
    char error[160] = "";
    const CL_CaptureSetup setup = {
        .flyover_ticks = flyover, .match_ticks = match, .directory = "s", .save = fake_save};
    saves = 0;
    refuse_save = false;
    const bool opened = CL_CaptureOpen(&setup, error, sizeof error);
    Test_Check(opened == (error[0] == 0), "a refusal has a reason and an opened capture has none");
    return opened;
}

/** The list grammar. */
static void lists(void) {
    Com_TickTrack track;
    Test_Check(Com_TickTrackParse("", &track) && track.count == 0 && Com_TickTrackDone(&track), "no text is no stills");
    Test_Check(Com_TickTrackParse("0,45,108000", &track) && track.count == 3 && track.ticks[0] == 0 &&
                   track.ticks[1] == 45 && track.ticks[2] == 108000,
               "a list reads in order");
    static const char *const bad[] = {",", "1,", ",1", "1,,2", "2,1", "3,3", "1 2", "-1", "x", "1;2", "108001",
                                      "99999999999", " 1", "1 ", "+1", "4294967296", "1,108001"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Com_TickTrackParse(bad[i], &track) && track.count == 3, "a malformed list is refused whole");
    Test_Check(!Com_TickTrackParse(NULL, &track) && !Com_TickTrackParse("1", NULL) && track.count == 3,
               "no text or no track is refused");
    /* Steps of the odd rates 37 and 984. */
    Test_Check(Com_TickTrackParse("37,984", &track) && !Com_TickTrackAt(&track, 36) && Com_TickTrackAt(&track, 37) &&
                   Com_TickTrackAt(&track, 984) && track.missed == 0 && Com_TickTrackDone(&track),
               "odd offsets are taken on their tick");
    char many[4 * COM_TICK_SHOT_MAX + 8] = "";
    size_t used = 0;
    for (int i = 0; i <= COM_TICK_SHOT_MAX; ++i)
        used += (size_t)snprintf(many + used, sizeof many - used, "%s%d", i ? "," : "", 100 + i);
    Test_Check(!Com_TickTrackParse(many, &track), "a list past the capacity is refused");
    many[used - 4] = 0;
    Test_Check(Com_TickTrackParse(many, &track) && track.count == COM_TICK_SHOT_MAX, "a list of the capacity reads");
}

/** One tick is taken once, a passed tick is missed. */
static void track_order(void) {
    Com_TickTrack track;
    Test_Check(Com_TickTrackParse("1,3,5,9", &track), "the list reads");
    Test_Check(!Com_TickTrackAt(&track, 0) && Com_TickTrackAt(&track, 1) && !Com_TickTrackAt(&track, 1),
               "a tick answers once, also when the sequence stands still");
    Test_Check(Com_TickTrackAt(&track, 5) && track.missed == 1, "the tick the sequence jumped over is missed");
    Com_TickTrackEnd(&track);
    Test_Check(Com_TickTrackDone(&track) && track.missed == 2 && !Com_TickTrackAt(&track, 9), "the end misses the rest");
}

/** A flyover of 8 steps, then a match: every still carries the tick asked for. */
static void run_whole(void) {
    Test_Check(open_capture("0,3,7", "0,2") && CL_CaptureLockstep() && Capture_FixedStep() == 1, "a list steps in lockstep");
    float seconds = 0.0f;
    for (int frame = 0; frame < 8; ++frame) {
        Capture_FrameBuilt(1, seconds, 0, 1);
        CL_CapturePicture();
        CL_CapturePicture(); /* a picture with no new tick leaves no still */
        seconds += 0.5f * 0.06666667f;
    }
    Capture_FrameBuilt(0, 0.0f, 0, 1); /* the match is frozen: no tick */
    CL_CapturePicture();
    for (int frame = 0; frame < 4; ++frame) {
        Capture_FrameBuilt(0, 0.0f, 1, 1);
        CL_CapturePicture();
    }
    static const char *const want[] = {"s/flyover_000000.ppm", "s/flyover_000003.ppm", "s/flyover_000007.ppm",
                                       "s/match_000000.ppm", "s/match_000002.ppm"};
    Test_Check(saves == 5, "five stills are written");
    for (int i = 0; i < saves; ++i)
        Test_Check(strcmp(saved[i], want[i]) == 0, "each still is named by its sequence and tick");
    Test_Check(CL_CaptureClose() && !CL_CaptureLockstep(), "a whole capture closes clean");
}

/** The flyover tick is where the camera stands, so an hour of rounding or a slow start moves nothing. */
static void flyover_position(void) {
    Test_Check(open_capture("300", ""), "the list opens");
    float seconds = 0.0f;
    int taken_at = -1;
    for (int frame = 0; frame <= 320; ++frame) {
        Capture_FrameBuilt(1, seconds, 0, 1);
        CL_CapturePicture();
        if (saves && taken_at < 0)
            taken_at = frame;
        seconds += 0.5f * 0.06666667f;
    }
    Test_Check(taken_at == 300 && saves == 1, "three hundred steps are tick three hundred");
    Test_Check(CL_CaptureClose(), "it closes clean");
}

/** What a run could not capture is a failure, never silence. */
static void failures(void) {
    Test_Check(open_capture("2,50", "4"), "the lists open");
    for (int frame = 0; frame < 4; ++frame)
        Capture_FrameBuilt(1, (float)frame / 30.0f, 0, 1);
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(), "a flyover that ends early misses its last still");

    Test_Check(open_capture("", "0"), "the list opens");
    refuse_save = true;
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(!CL_CaptureClose(), "a still that cannot be written fails the capture");

    Test_Check(open_capture("", "0"), "the list opens");
    Capture_FrameBuilt(0, 0.0f, 1, 0);
    CL_CapturePicture();
    Test_Check(saves == 0 && !CL_CaptureClose(), "a frame with nothing to draw is no still");
}

/** The setups that are refused, and the run that captures nothing. */
static void setups(void) {
    char error[160] = "";
    Test_Check(!open_capture("5,1", ""), "a malformed list is refused");
    CL_CaptureSetup setup = {.flyover_ticks = "1", .match_ticks = "", .directory = "", .save = fake_save};
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && strstr(error, "cl_shotDir"), "a list needs a folder");
    setup.directory = "s";
    setup.threaded = true;
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && strstr(error, "r_smp"), "a list needs one thread");
    Test_Check(open_capture("", "") && !CL_CaptureLockstep() && Capture_FixedStep() == 0, "no list is a normal run");
    Capture_FrameBuilt(1, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(saves == 0 && CL_CaptureClose(), "a normal run writes nothing");
}

/**
 * Runs every check.
 *
 * @return 0 when all pass. A failed check ends the program.
 */
int main(void) {
    lists();
    track_order();
    run_whole();
    flyover_position();
    failures();
    setups();
    return 0;
}

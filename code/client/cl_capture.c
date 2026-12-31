/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The still capture and the seeded badges of a comparison run.
 */
#include "cl_capture.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_format.h"
#include "qcommon/com_tick_shot.h"

/** Ticks a second of the flyover camera. */
#define TICKS_PER_SECOND 30.0f

enum { DIRECTORY_BYTES = 384, PATH_BYTES = 448 };

static struct {
    Com_TickTrack flyover, match;
    bool lockstep, reported, flyover_seen;
    uint32_t match_tick;
    uint32_t badge_seed;
    char directory[DIRECTORY_BYTES];
    bool (*save)(const char *path);
    const char *due; /* the sequence of the still the next picture leaves, nullptr for none */
    uint32_t due_tick;
    float due_seconds;
    unsigned saved, failed;
} capture;

/**
 * Starts the capture of a run. A refused setup leaves no capture running.
 *
 * @param setup What to capture.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the setup is valid.
 */
bool CL_CaptureOpen(const CL_CaptureSetup *setup, char *error, size_t capacity) {
    memset(&capture, 0, sizeof capture);
    if (!setup) {
        Com_Text(error, capacity, "capture: no setup");
        return false;
    }
    Com_TickTrack flyover = {.count = 0}, match = {.count = 0};
    if (!Com_TickTrackParse(setup->flyover_ticks, &flyover) ||
        !Com_TickTrackParse(setup->match_ticks, &match)) {
        Com_Text(
            error, capacity,
            "capture: a tick list is rising numbers up to %d joined by commas, at most %d of them",
            COM_TICK_SHOT_LAST, COM_TICK_SHOT_MAX);
        return false;
    }
    if (flyover.count + match.count > 0) {
        const size_t length = setup->directory ? strlen(setup->directory) : 0;
        if (!length || length >= sizeof capture.directory || !setup->save) {
            Com_Text(error, capacity,
                     "capture: a tick list needs the folder of its stills in cl_shotDir");
            return false;
        }
        capture.lockstep = true;
    }
    if (setup->directory && strlen(setup->directory) < sizeof capture.directory) {
        memcpy(capture.directory, setup->directory, strlen(setup->directory) + 1);
        capture.save = setup->save;
    }
    capture.flyover = flyover;
    capture.match = match;
    capture.badge_seed = setup->badge_seed;
    return true;
}

/**
 * Tells whether the frame loop runs one tick a picture.
 *
 * @return True while a tick list is set.
 */
bool CL_CaptureLockstep(void) {
    return capture.lockstep;
}

/**
 * Tells the game whether its flyover steps by the frame time.
 *
 * @return 1 in lockstep, 0 otherwise.
 */
int Capture_FixedStep(void) {
    return capture.lockstep;
}

/**
 * Counts the still no picture wrote, if one is waiting, as failed.
 */
static void drop_due(void) {
    if (!capture.due)
        return;
    (void)fprintf(stderr, "capture: FAILED %s tick %u, no picture was written for it\n", capture.due,
                  capture.due_tick);
    ++capture.failed;
    capture.due = nullptr;
}

/**
 * Asks for a still of the frame just built. A still still waiting for its picture is lost, so it
 * fails.
 *
 * @param sequence Name of the sequence, which the file name starts with.
 * @param tick The tick.
 * @param seconds Position of the flyover camera, 0 in a match.
 * @param drawn 0 for a frame that had nothing to draw, which is a failed still.
 */
static void ask(const char *sequence, uint32_t tick, float seconds, int drawn) {
    drop_due();
    if (!drawn) {
        (void)fprintf(stderr, "capture: FAILED %s tick %u, the frame had nothing to draw\n",
                      sequence, tick);
        ++capture.failed;
        return;
    }
    capture.due = sequence;
    capture.due_tick = tick;
    capture.due_seconds = seconds;
}

/**
 * Turns the camera position of a flyover into its tick.
 *
 * @param seconds Position of the camera.
 * @param tick Receives the tick, at most one past the last a list can name.
 * @return False for a position that is no number or lies before the start.
 */
static bool flyover_tick(float seconds, uint32_t *tick) {
    const float ticks = seconds * TICKS_PER_SECOND;
    if (!isfinite(seconds) || ticks <= -0.5f)
        return false;
    *tick = ticks > (float)COM_TICK_SHOT_LAST ? (uint32_t)COM_TICK_SHOT_LAST + 1U
                                              : (uint32_t)lroundf(ticks);
    return true;
}

/**
 * Moves the two sequences to the frame just built.
 *
 * @param flyover 1 while an arena flyover runs.
 * @param seconds Position of its camera.
 * @param playing 1 while a match runs with no flyover and no freeze.
 * @param drawn 0 for a frame that had nothing to draw.
 */
void Capture_FrameBuilt(int flyover, float seconds, int playing, int drawn) {
    if (!capture.lockstep)
        return;
    if (flyover) {
        uint32_t tick = 0;
        capture.flyover_seen = true;
        if (flyover_tick(seconds, &tick) && Com_TickTrackAt(&capture.flyover, tick))
            ask("flyover", tick, seconds, drawn);
    } else if (capture.flyover_seen) {
        Com_TickTrackEnd(&capture.flyover);
    }
    if (playing) {
        const uint32_t tick = capture.match_tick;
        if (capture.match_tick < UINT32_MAX)
            ++capture.match_tick;
        if (Com_TickTrackAt(&capture.match, tick))
            ask("match", tick, 0.0f, drawn);
    }
}

/**
 * Tells the game whether the frame just built leaves a still.
 *
 * @return 1 when it does.
 */
int Capture_StillDue(void) {
    return capture.due != nullptr;
}

/**
 * Fills a new player profile from the badge seed.
 *
 * @param slot Zero based player.
 * @param profile The profile record.
 */
void Capture_SeedProfile(int slot, void *profile) {
    if (capture.badge_seed && profile && slot >= 0)
        Com_BadgeSeedApply(profile, slot, capture.badge_seed);
}

/**
 * Prints the outcome once: the stills written, failed and never reached.
 *
 * @return True when every still asked for was written.
 */
static bool report(void) {
    const size_t missed = capture.flyover.missed + capture.match.missed;
    const bool whole = capture.failed == 0 && missed == 0;
    if (!capture.reported)
        (void)fprintf(stderr, "capture: %s, %u written, %u failed, %zu missed\n",
                      whole ? "complete" : "INCOMPLETE", capture.saved, capture.failed, missed);
    capture.reported = true;
    return whole;
}

bool CL_CaptureMenu(uint32_t number) {
    char path[PATH_BYTES];
    const int length = snprintf(path, sizeof path, "%s/menu_%06u.ppm", capture.directory, number);
    const bool named = capture.directory[0] != '\0' && length > 0 && (size_t)length < sizeof path;
    const bool saved = named && capture.save && capture.save(path);
    if (saved)
        (void)fprintf(stderr, "capture: wrote menu %u %s\n", number, path);
    else
        (void)fprintf(stderr, "capture: FAILED menu %u, cannot write it into cl_shotDir \"%s\"\n", number, capture.directory);
    return saved;
}

/**
 * Writes the still the last tick asked for.
 */
void CL_CapturePicture(void) {
    if (!capture.lockstep)
        return;
    if (capture.due) {
        char path[PATH_BYTES];
        const int length = snprintf(path, sizeof path, "%s/%s_%06u.ppm", capture.directory,
                                    capture.due, capture.due_tick);
        if (length > 0 && (size_t)length < sizeof path && capture.save(path)) {
            ++capture.saved;
            (void)fprintf(stderr, "capture: %s tick %u seconds %.6f %s\n", capture.due,
                          capture.due_tick, (double)capture.due_seconds, path);
        } else {
            ++capture.failed;
            (void)fprintf(stderr, "capture: FAILED %s tick %u, cannot write %s\n", capture.due,
                          capture.due_tick, path);
        }
        capture.due = nullptr;
    }
    if (Com_TickTrackDone(&capture.flyover) && Com_TickTrackDone(&capture.match))
        (void)report();
}

/**
 * Ends the capture and names the stills the run never reached.
 *
 * @return True when every still asked for was written.
 */
bool CL_CaptureClose(void) {
    bool whole = true;
    if (capture.lockstep) {
        drop_due();
        Com_TickTrackEnd(&capture.flyover);
        Com_TickTrackEnd(&capture.match);
        whole = report();
    }
    memset(&capture, 0, sizeof capture);
    return whole;
}

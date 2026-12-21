/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The frame loop's calls into the scenario runner, and the frame loop's picture reader the runner uses.
 *
 * The frame owner (sys_frame.c) binds the picture reader once, then calls the rig functions at the points their
 * names give. Every call does nothing when no scenario runs, so the loop calls them in every program.
 */
#ifndef RAGE_RUNNER_RIG_H
#define RAGE_RUNNER_RIG_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The presentation the runner forces for a measured run. */
typedef struct RunnerPresentation {
    int unlock;  /* 1: frames are not capped to the simulation rate */
    int vsync;   /* 0: the swap does not wait */
    int cap_max; /* 1: no frame rate cap */
} RunnerPresentation;

/** What the runner reads from the frame owner. */
typedef struct RunnerFrameHost {
    /* The presented image scaled to width by height (caller frees), nullptr when never rendered. shown selects the
     * window's picture instead of the game's own. quiet suppresses the log line of a missing picture. */
    uint32_t *(*read_presented)(uint32_t width, uint32_t height, int quiet, int shown);
} RunnerFrameHost;

/**
 * Binds the frame owner's picture reader.
 * @param host The reader table, copied. nullptr removes it.
 */
void RageRunner_BindFrame(const RunnerFrameHost *host);

/**
 * Gives the speed of the run.
 * @return The simulation speed multiplier, 1 when no scenario runs.
 */
uint32_t RageRunner_Speed(void);

/**
 * Forces the presentation of a measured run.
 * @param presentation Edited in place when a scenario runs.
 */
void RageRunner_Unlock(RunnerPresentation *presentation);

/** The window opened: the run clock starts. */
void RageRunner_LiveOpen(void);

/** The window is closing: a run that ended early is reported failed. */
void RageRunner_LiveClose(void);

/** Before each frame: once the script ended the report is written and the window closes. */
void RageRunner_Interval(void);

/**
 * After each presented picture: times it and records it.
 * @param interpolated Nonzero when the picture is an interpolation between two simulation frames.
 */
void RageRunner_Picture(int interpolated);

/**
 * After each frame: counts the simulation frames and hashes the game picture.
 * @param live Nonzero when the frame ran the simulation.
 */
void RageRunner_UnlockCheck(int live);

/**
 * Once per simulation tick before the game ticks: runs the script and presses the scripted pads through the map.
 */
void RageRunner_Poll(void);

#ifdef __cplusplus
}
#endif

#endif

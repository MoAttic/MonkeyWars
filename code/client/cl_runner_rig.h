/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The frame loop's calls into the scenario runner.
 *
 * The frame owner (sys_frame.c) calls the rig functions at the points their names give. Every call does nothing when
 * no scenario runs, so the loop calls them in every program.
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

/** After each presented picture: times it and records it. */
void RageRunner_Picture(void);

/** 1 when a step asked for a still of the picture on the screen, with its number, once for each step. */
int RageRunner_TakeShot(uint32_t *number);

/**
 * After each frame: counts the simulation frames.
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

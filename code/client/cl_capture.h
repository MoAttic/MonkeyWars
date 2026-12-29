/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The still capture and the seeded badges of a comparison run.
 *
 * cl_flyoverShots and cl_matchShots hold the tick lists (com_tick_shot.h) and cl_shotDir the folder the stills go to.
 * A flyover tick is the position of its camera, thirty a second. A match tick is a built frame since play began. While a
 * list is set the run is in lockstep: one tick a picture, and the flyover steps by the frame time and not by the clock.
 * g_badgeSeed above 0 fills every new player profile from that seed. All four are read once, when the run starts.
 */
#ifndef CL_CAPTURE_H
#define CL_CAPTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** What a run captures. The texts are read during CL_CaptureOpen only. */
typedef struct CL_CaptureSetup {
    const char *flyover_ticks;
    const char *match_ticks;
    const char *directory;
    uint32_t badge_seed;            /* 0 seeds no badges */
    bool (*save)(const char *path); /* writes the last picture drawn as a PPM file */
} CL_CaptureSetup;

/**
 * Starts the capture of a run.
 * @param setup What to capture.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the setup is valid. A setup with no list and no seed is valid and captures nothing.
 */
[[nodiscard]] bool CL_CaptureOpen(const CL_CaptureSetup *setup, char *error, size_t capacity);

/**
 * Tells whether the frame loop runs one tick a picture.
 * @return True while a tick list is set.
 */
bool CL_CaptureLockstep(void);

/**
 * Writes the last picture drawn as menu_<number>.ppm in cl_shotDir. The shot step of a scenario asks for it, so a menu can be looked
 * at with no tick list set.
 * @param number The number in the name, from 0.
 * @return True when the still was written. A refusal is named on stderr.
 */
bool CL_CaptureMenu(uint32_t number);

/** Writes the still the last tick asked for. The frame loop calls it after each picture. */
void CL_CapturePicture(void);

/**
 * Ends the capture and names the stills the run never reached.
 * @return True when every still asked for was written.
 */
bool CL_CaptureClose(void);

#ifdef __cplusplus
}
#endif

#endif

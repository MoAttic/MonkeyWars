/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The camera tour of a pack arena: levels/<pack>/<arena>/camera_tour.json (motech.camera-tour/1). The camera
 * flies straight from key to key. A key with cut keeps the seconds of the key before it and the camera jumps there.
 */
#ifndef LEVEL_TOUR_H
#define LEVEL_TOUR_H
#include <stddef.h>

#include "motech/pack.h"
#include "qcommon/com_json.h"

typedef struct LevelTour LevelTour;

/**
 * Reads the tour of one arena.
 * @param vfs The mounted VFS.
 * @param directory The arena directory, levels/<pack>/<arena>.
 * @param out Receives the tour, or null when the arena has no camera_tour.json or the read fails.
 * @param why Receives one line with the file and the reason on failure.
 * @param capacity Size of why.
 * @return MOTECH_OK, also for an arena without a tour, or a negative MoTechStatus.
 */
int LevelTour_Load(MoTechVfs *vfs, const char *directory, LevelTour **out, char *why, size_t capacity);

/**
 * Reads a tour from its parsed document, for a file that holds one inside another.
 * @param doc The document, or null when its text is no JSON.
 * @param out Receives the tour. A refusal leaves it as it is.
 * @param status Receives MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM, which counts on a refusal alone.
 * @return Null, or why the document is refused.
 */
const char *LevelTour_Read(const Com_Json *doc, LevelTour **out, int *status);

/**
 * Places the camera in units after some seconds. A looping tour starts over past its end.
 * @param tour The tour.
 * @param seconds Time since the start.
 * @param eye Receives the camera position.
 * @param target Receives the point the camera looks at.
 * @return False past the end of a tour that does not loop, with eye and target left as they are.
 */
bool LevelTour_At(const LevelTour *tour, float seconds, float eye[3], float target[3]);

/**
 * Releases a tour.
 * @param tour The tour. Null does nothing.
 */
void LevelTour_Free(LevelTour *tour);

/**
 * Gives the length of one pass, which is where the intro ends a looping tour.
 * @param tour The tour.
 * @return The seconds of the last key.
 */
float LevelTour_Seconds(const LevelTour *tour);

/** Tells whether a tour starts over past its end. */
bool LevelTour_Loops(const LevelTour *tour);

#endif

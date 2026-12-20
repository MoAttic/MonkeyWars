/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SLIDESHOW_H
#define INST_SLIDESHOW_H
/* A folder slideshow: the PNG files of one transition folder, played in lexicographic filename
 * order and spread evenly over the transition's duration. The folder holds as many frames as it
 * holds files. No frame count is spelled in code. */
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char **name; /* the file names, sorted, each ending in .png */
    size_t count;
} InstSlideshow;

/**
 * Scans a folder for PNG files and sorts their names. A name starting with a dot is skipped.
 *
 * @param dir The transition folder.
 * @param show Receives the sorted names, released with inst_slideshow_free.
 * @return 0 on success, -1 when the folder does not read or holds no PNG file.
 */
int inst_slideshow_scan(const char *dir, InstSlideshow *show);

/**
 * Releases a scanned slideshow.
 *
 * @param show The slideshow, may be empty.
 */
void inst_slideshow_free(InstSlideshow *show);

/**
 * The frame to show at a moment of the transition. The frames share the duration equally, the first
 * from 0 and the last until the duration ends.
 *
 * @param count How many frames the slideshow holds.
 * @param elapsed Time into the transition.
 * @param duration The transition's length.
 * @return The frame index, 0 to count - 1. 0 for no frames or no duration, the last frame once
 * elapsed reaches duration.
 */
size_t inst_slideshow_frame(size_t count, uint32_t elapsed, uint32_t duration);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Entry of the audio determinism suite: one area per CTest test.
 */
#include <string.h>

#include "det.h"

int main(int argc, char **argv) {
    const char *area = argc == 2 ? argv[1] : "";
    if (strcmp(area, "mixer") == 0)
        return det_test_mixer();
    if (strcmp(area, "midi") == 0)
        return det_test_midi();
    if (strcmp(area, "reverb") == 0)
        return det_test_reverb();
    if (strcmp(area, "events") == 0)
        return det_test_events();
    if (strcmp(area, "matrix_cartridge") == 0)
        return det_test_matrix(DET_RATE);
    if (strcmp(area, "matrix_device") == 0)
        return det_test_matrix(48000);
    (void)fprintf(
        stderr,
        "usage: audio_determinism mixer|midi|reverb|events|matrix_cartridge|matrix_device\n");
    return 2;
}

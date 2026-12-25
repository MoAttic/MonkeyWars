/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The video mode table carries its own indices. It is read in a unit of its own, because the shared
 * declarations the other table checks need name it as one byte. */
#include "COMMON/OSVISCALE.H"
#include "test_check.h"

enum { VIDEO_MODES = 42 };

extern Modep g_videoModeLabels[];
void check_video_modes(void);

void check_video_modes(void) {
    for (int i = 0; i < VIDEO_MODES; ++i) {
        Test_Check(g_videoModeLabels[i].type == i, "a video mode carries its own index");
        Test_Check(g_videoModeLabels[i].comRegs.width > 0, "and a width");
    }
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The data only units of GAMECORE, SYSTEM, ITEMMENU and ONSCRN, and the status bar scripts. */
#include <stdint.h>
#include <string.h>

#include "test_edges.h"

/* The mover scripts of the two status bars: place at 10, 20 and stop. */
int32_t g_firstStatusBarMoverScript[4] = {1, 10, 20, 6};
int32_t g_secondStatusBarMoverScript[4] = {1, 10, 20, 6};

extern const float g_maskedImageTextureCoordinateScaleWordsUsRev1[];
extern const float g_OnScreen_DrawStatusBarsConstantWords[];

static void constants(void) {
    Test_Check(g_maskedImageTextureCoordinateScaleWordsUsRev1[0] == 4.0f &&
                   g_OnScreen_DrawStatusBarsConstantWords[0] == 0.7f,
               "the on screen constants");
}

void Test_Data(void) {
    constants();
}

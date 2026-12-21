/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_public.h"
#include "../test_check.h"
#include <math.h>

int main(void) {
    S_Mixer mixer;
    S_Init(&mixer);
    float samples[2048];
    S_Mix(&mixer, samples, 1024);
    Test_Check(samples[15] == 0, "idle mixer is silent");
    Test_Check(!S_StartTone(&mixer, NAN, 1, 1) && !S_StartTone(&mixer, 440, 2, 1) &&
                   !S_StartTone(&mixer, 440, 1, INFINITY),
               "reject invalid channel parameters");
    for (size_t i = 0; i < S_CHANNELS; ++i)
        Test_Check(S_StartTone(&mixer, 440, 1, 0.01), "allocate channel");
    Test_Check(!S_StartTone(&mixer, 880, 1, 1), "channel limit");
    S_Mix(&mixer, samples, 1024);
    double energy = 0;
    for (size_t i = 0; i < 2048; ++i) {
        Test_Check(isfinite(samples[i]) && fabsf(samples[i]) <= 1, "finite clipped output");
        energy += fabsf(samples[i]);
    }
    Test_Check(energy > 1 && samples[1200] == 0 && samples[0] == samples[1],
               "tone then silence with stereo output");
    Test_Check(S_StartTone(&mixer, 880, 0.2f, 1), "finished channel reusable");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/release_audio_bridge.h"
#include "test_check.h"

#include <float.h>
#include <math.h>

int main(void)
{
    ReleaseAudioVoiceParams p;
    Test_Check(release_audio_voice_params(&p, 1.5f, 32000, 48000, 32767, 64, 0, 1000), "valid voice");
    Test_Check(p.pitch == 1 && p.gain == 32766.0f / 32768 && p.pan == 64, "pitch, gain and pan");
    Test_Check(p.dry == 1 && p.wet == 0 && p.ramp_frames == 48, "dry endpoint and millisecond ramp");
    Test_Check(release_audio_voice_params(&p, 1, 32000, 48000, -1, 255, 255, 1), "clamped controls");
    Test_Check(p.gain == 0 && p.pan == 127 && p.dry == 0 && p.wet == 1 && p.ramp_frames == 1,
               "wet endpoint and upward rounding");
    Test_Check(release_audio_voice_params(&p, 1, 48000, 48000, 16384, 0, 64, -1), "midpoint voice");
    Test_Check(fabsf(p.gain - 0.25f) < 0.0001f && p.ramp_frames == 0, "squared half gain and immediate ramp");
    Test_Check(fabsf(p.dry * p.dry + p.wet * p.wet - 1) < 0.0001f && p.wet > p.dry,
               "equal-power dry and wet gains");
    Test_Check(release_audio_voice_params(&p, 1, 48000, 48000, -16384, 0, 0, 0)
               && p.gain == 0.25f, "signed legacy volume is squared");
    Test_Check(!release_audio_voice_params(&p, NAN, 1, 1, 0, 0, 0, 0), "invalid pitch");
    Test_Check(!release_audio_voice_params(&p, FLT_MAX, 2, 1, 0, 0, 0, 0), "pitch overflow");
    Test_Check(!release_audio_voice_params(&p, 1, 1, 0, 0, 0, 0, 0), "invalid rate");
    puts("release_audio_bridge ok");
    return 0;
}

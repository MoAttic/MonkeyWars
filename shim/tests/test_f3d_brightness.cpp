// SPDX-License-Identifier: GPL-3.0-or-later
#include "../fast3d/f3d_brightness.h"
#include <cmath>
#include <cstdio>

static int checks, failures;
#define CHECK(c)                                                                                                      \
    do {                                                                                                              \
        ++checks;                                                                                                     \
        if (!(c)) {                                                                                                   \
            ++failures;                                                                                               \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c);                                                 \
        }                                                                                                             \
    } while (0)

int main()
{
    CHECK(N64c::kBrightnessDefault == 50);
    CHECK(N64c::ClampBrightnessPercent(-25) == 0);
    CHECK(N64c::ClampBrightnessPercent(0) == 0);
    CHECK(N64c::ClampBrightnessPercent(50) == 50);
    CHECK(N64c::ClampBrightnessPercent(100) == 100);
    CHECK(N64c::ClampBrightnessPercent(250) == 100);

    // 50 percent is an exact 1.0x neutral pass-through.
    CHECK(N64c::BrightnessGamma(50) == 1.0f);
    for (int i = 0; i <= 10; ++i) {
        const float sample = static_cast<float>(i) / 10.0f;
        CHECK(N64c::ApplyBrightnessChannel(sample, 50) == sample);
    }

    // Below 50 percent darkens cleanly, above 50 percent brightens cleanly, and blacks/whites stay anchored.
    CHECK(std::fabs(N64c::BrightnessGamma(0) - 2.0f) < 1e-5f);
    CHECK(std::fabs(N64c::BrightnessGamma(100) - 0.5f) < 1e-5f);
    CHECK(N64c::ApplyBrightnessChannel(0.0f, 0) == 0.0f);
    CHECK(N64c::ApplyBrightnessChannel(0.0f, 50) == 0.0f);
    CHECK(N64c::ApplyBrightnessChannel(0.0f, 100) == 0.0f);
    CHECK(N64c::ApplyBrightnessChannel(1.0f, 0) == 1.0f);
    CHECK(N64c::ApplyBrightnessChannel(1.0f, 50) == 1.0f);
    CHECK(N64c::ApplyBrightnessChannel(1.0f, 100) == 1.0f);

    const float dark = N64c::ApplyBrightnessChannel(0.5f, 0);
    const float mid = N64c::ApplyBrightnessChannel(0.5f, 50);
    const float bright = N64c::ApplyBrightnessChannel(0.5f, 100);
    CHECK(dark > 0.0f && dark < mid && mid < bright && bright < 1.0f);
    CHECK(std::fabs(dark - 0.25f) < 1e-5f);
    CHECK(std::fabs(bright - std::sqrt(0.5f)) < 1e-5f);

    // Strictly monotonic increase from 0 to 100 percent for every interior tone.
    float previous = N64c::ApplyBrightnessChannel(0.4f, 0);
    for (int p = 1; p <= 100; ++p) {
        const float current = N64c::ApplyBrightnessChannel(0.4f, p);
        CHECK(current > previous);
        previous = current;
    }

    std::printf("f3d_brightness: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}

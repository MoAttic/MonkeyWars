// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>

namespace N64c {
// Display brightness curve for the Enhanced Video Options slider (0 to 100 percent).
// 50 percent is an exact 1.0x neutral pass-through. Below 50 percent darkens cleanly
// (gamma up to 2.0) and above 50 percent brightens cleanly (gamma down to 0.5) while
// keeping black at 0.0 and white at 1.0 without chalky washout.
constexpr int kBrightnessMin = 0;
constexpr int kBrightnessDefault = 50;
constexpr int kBrightnessMax = 100;

inline int ClampBrightnessPercent(int percent)
{
    return percent < kBrightnessMin ? kBrightnessMin : (percent > kBrightnessMax ? kBrightnessMax : percent);
}

inline float BrightnessGamma(int percent)
{
    const int clamped = ClampBrightnessPercent(percent);
    if (clamped == kBrightnessDefault)
        return 1.0f;
    const float normalized = static_cast<float>(clamped - kBrightnessDefault) / static_cast<float>(kBrightnessDefault);
    return std::pow(2.0f, -normalized);
}

inline float ApplyBrightnessChannel(float channel, int percent)
{
    if (channel <= 0.0f)
        return 0.0f;
    if (channel >= 1.0f)
        return 1.0f;
    const float gamma = BrightnessGamma(percent);
    if (gamma == 1.0f)
        return channel;
    return std::pow(channel, gamma);
}
} // namespace N64c

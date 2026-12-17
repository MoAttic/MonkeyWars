// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

// The size the game renders its picture at inside a window. Every aspect ratio renders at the full drawable size
// (Hor+ when wider than 4:3, Vert+ when narrower than 4:3) so neither portrait nor ultrawide windows show black bars.
namespace N64c {
struct FitSize {
    uint32_t width, height;
};

inline FitSize FitRenderSize(uint32_t window_w, uint32_t window_h)
{
    return {window_w, window_h};
}
} // namespace N64c

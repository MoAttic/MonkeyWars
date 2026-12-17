// SPDX-License-Identifier: GPL-3.0-or-later
// The touch zones and the mod crosshair over the finished frame (f3d_frame_layer.cpp). No touch zone is drawn until a
// finger has touched the window.
#pragma once
#include <SDL3/SDL.h>

namespace N64c {
void DrawFrameLayer(SDL_Window* window);
void ResetFrameLayerTiming();
} // namespace N64c

#if RAGE_NATIVE_SETTINGS
namespace N64c {
// Average two overlapping quarter-second samples of actual window swaps.
class PresentedFrameRate {
public:
    int Sample(Uint64 now);
    void Reset();

private:
    bool started = false;
    Uint64 start = 0, previousDuration = 0;
    unsigned frames = 0, previousFrames = 0;
    int rate = -1;
};
} // namespace N64c
#endif

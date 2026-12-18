// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <utility>
#include <vector>

namespace N64c {
// The window overlays of a game frame (the transition fade over an intro screen) are queued once by the game and drawn
// over the picture at present. The VI shows a picture on every retrace, and a game frame outlasts a retrace whenever the
// game runs under the display's rate, or a triple buffered swapchain presents the frame again. The queue serves the
// first present only, so every later retrace of the same frame showed the picture with no fade: a bright flash between
// fade frames, the intro fade in flicker of the Galaxy S21 Ultra report.
//
// The hold keeps the overlays last taken and gives them to every present of the frame. A newer queue replaces them. A
// game frame that begins with nothing queued has no overlay, so FrameBegan with no submission drops the hold: the fade
// ends on the frame that no longer asks for it, not on the next present.
template <class Overlay>
class OverlayHold {
  public:
    // A present: `taken` is what the queue held (empty when nothing was queued). Returns what to draw over this picture.
    const std::vector<Overlay>& Present(std::vector<Overlay>&& taken)
    {
        if (!taken.empty())
            held_ = std::move(taken);
        return held_;
    }
    // The game began a frame. `submitted` is whether its overlays are already queued.
    void FrameBegan(bool submitted)
    {
        if (!submitted)
            held_.clear();
    }
    void Clear() { held_.clear(); }
    const std::vector<Overlay>& Held() const { return held_; }

  private:
    std::vector<Overlay> held_;
};
} // namespace N64c

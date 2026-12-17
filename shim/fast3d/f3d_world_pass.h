// SPDX-License-Identifier: GPL-3.0-or-later
// The world pass contract between F3dTargetSync (which drives it) and F3dWorldTarget (which draws it).
#pragma once
#include <algorithm>
#include <cstdint>

namespace N64c {
struct F3dWorldRect {
    int x, y, width, height;
};
// The smallest rectangle holding both.
inline F3dWorldRect UnionRect(const F3dWorldRect& a, const F3dWorldRect& b)
{
    const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
    const int x1 = std::max(a.x + a.width, b.x + b.width), y1 = std::max(a.y + a.height, b.y + b.height);
    return {x0, y0, x1 - x0, y1 - y0};
}
// The overlap of a and b, empty (zero width or height) when they do not meet.
inline F3dWorldRect IntersectRect(const F3dWorldRect& a, const F3dWorldRect& b)
{
    const int x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
    const int x1 = std::min(a.x + a.width, b.x + b.width), y1 = std::min(a.y + a.height, b.y + b.height);
    return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}
// A game surface as the seal reads it in place: its colour and depth texture names, its size, and its sample count
// (1 for a single sampled GL_TEXTURE_2D surface; greater than 1 for a GL_TEXTURE_2D_MULTISAMPLE surface).
struct F3dWorldSurface {
    uint32_t color, depth;
    int width, height;
    int samples = 1;
};
// The widest run of gap pixels the seal closes along x and along y where a view shows the depth clear.
//
// A T junction vertex sits a fraction of an N64 pixel off the long edge it should meet, and the RDP's coverage AA hides
// any gap narrower than one N64 pixel. A picture drawn at k times the N64 scale shows such a gap as a run of up to
// ceil(k) pixels: at 2400x1080 a gap of 0.4 N64 pixel is a red slit 2 pixels wide down a whole wall. So the seal closes
// runs up to one N64 pixel at the picture's scale, and a run of 1 at the N64 scale, as before.
struct F3dSealReach {
    int x = 1, y = 1;
};
inline constexpr int kMaxSealReach = 16;
// The reach for a picture height pixels tall drawn from an N64 image of n64_width x n64_height. A perspective view is
// hor+ on every target (f3d_widescreen.h): its 4:3 frame is height * 4 / 3 pixels wide whatever the picture's width, so
// an N64 pixel spans that over n64_width columns and height over n64_height rows. An unknown N64 size keeps a run of 1.
inline F3dSealReach F3dSealReachFor(int height, int n64_width, int n64_height)
{
    if (height <= 0 || n64_width <= 0 || n64_height <= 0) return {};
    const auto run = [](int64_t pixels, int64_t n64) {
        const int64_t whole = (pixels + n64 - 1) / n64;
        return (int)std::clamp<int64_t>(whole, 1, kMaxSealReach);
    };
    return {run((int64_t)height * 4, (int64_t)n64_width * 3), run(height, n64_height)};
}
class F3dWorldPass {
  public:
    virtual ~F3dWorldPass() = default;
    virtual bool Begin(uint32_t width, uint32_t height, bool area) = 0;
    virtual void Bind() const = 0;
    virtual void End(int native_width, int native_height, F3dWorldRect clip, bool area) = 0;
    // Seals a range drawn straight into the bound surface, inside clip, where no world target drew it.
    virtual void SealInPlace(const F3dWorldSurface& surface, F3dWorldRect clip) = 0;
    // The reach the next End or SealInPlace seals with: the caller sets it for the picture that pass reads.
    void SetSealReach(F3dSealReach reach) { seal_reach = reach; }
    F3dSealReach SealReach() const { return seal_reach; }

  protected:
    F3dSealReach seal_reach;
};
} // namespace N64c

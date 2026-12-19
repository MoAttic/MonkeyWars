// SPDX-License-Identifier: GPL-3.0-or-later
// The world pass contract between F3dTargetSync (which drives it) and F3dWorldTarget (which draws it).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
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
// The pixels of the render target the triangles of one draw can reach: the box of their vertices through the viewport,
// grown by pad pixels on every side and cut to within. A vertex holds its clip position (x, y, z, w) first, and the
// vertex count of the buffer is 3 * triangles. A buffer that does not divide into whole vertices, or a vertex at or
// behind the eye plane (whose projection is unbounded), leaves the whole of within.
inline F3dWorldRect F3dDrawnRect(const float* vertices, size_t floats, size_t triangles, const F3dWorldRect& viewport,
                                 const F3dWorldRect& within, int pad)
{
    if (!vertices || triangles == 0 || viewport.width <= 0 || viewport.height <= 0 || floats % (3 * triangles) != 0)
        return within;
    const size_t stride = floats / (3 * triangles);
    if (stride < 4) return within;
    float low_x = 1.0f, low_y = 1.0f, high_x = -1.0f, high_y = -1.0f;
    for (size_t i = 0; i < 3 * triangles; ++i) {
        const float* vertex = vertices + i * stride;
        const float w = vertex[3];
        if (!(w > 1e-6f)) return within;
        const float x = std::clamp(vertex[0] / w, -1.0f, 1.0f), y = std::clamp(vertex[1] / w, -1.0f, 1.0f);
        low_x = std::min(low_x, x), high_x = std::max(high_x, x);
        low_y = std::min(low_y, y), high_y = std::max(high_y, y);
    }
    const auto to_pixel = [](float ndc, int origin, int extent) {
        return (float)origin + (ndc + 1.0f) * 0.5f * (float)extent;
    };
    const int x0 = (int)std::floor(to_pixel(low_x, viewport.x, viewport.width)) - pad;
    const int y0 = (int)std::floor(to_pixel(low_y, viewport.y, viewport.height)) - pad;
    const int x1 = (int)std::ceil(to_pixel(high_x, viewport.x, viewport.width)) + pad;
    const int y1 = (int)std::ceil(to_pixel(high_y, viewport.y, viewport.height)) + pad;
    return IntersectRect({x0, y0, x1 - x0, y1 - y0}, within);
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
class F3dPassTimer;
class F3dWorldPass {
  public:
    virtual ~F3dWorldPass() = default;
    // Times the seal and the area filter inside End, or none for a null timer.
    virtual void SetPassTimer(F3dPassTimer*) {}
    virtual bool Begin(uint32_t width, uint32_t height, bool area) = 0;
    virtual void Bind() const = 0;
    virtual void End(int native_width, int native_height, F3dWorldRect clip, bool area) = 0;
    // Seals a range drawn straight into the bound surface, inside clip, where no world target drew it.
    virtual void SealInPlace(const F3dWorldSurface& surface, F3dWorldRect clip) = 0;
    // Seals what the view drew so far into the world target itself, over clip (in the native picture of native_width x
    // native_height), before a clear takes the depth of that picture away. The weapon's depth clear and a split screen
    // view's clear come in the middle of the world pass, and End seals from the depth that is left. A pass with no world
    // target of its own has nothing to seal here.
    virtual void SealBeforeClear(int native_width, int native_height, F3dWorldRect clip)
    {
        (void)native_width;
        (void)native_height;
        (void)clip;
    }
    // Keeps the sealed colour inside region of the bound single sampled surface and answers a handle for it, or zero
    // when the pass cannot keep it. A later frame that draws the same range again puts the colour back in place of
    // sealing, since the seal changes nothing but colour and depends on nothing but what the range drew.
    virtual uint32_t SaveSealed(const F3dWorldSurface& surface, F3dWorldRect region)
    {
        (void)surface;
        (void)region;
        return 0;
    }
    // Writes the colour kept under handle over region of the bound surface.
    virtual void RestoreSealed(uint32_t handle, F3dWorldRect region)
    {
        (void)handle;
        (void)region;
    }
    // Releases what SaveSealed kept.
    virtual void DropSealed(uint32_t handle) { (void)handle; }
    // The reach the next End or SealInPlace seals with: the caller sets it for the picture that pass reads.
    void SetSealReach(F3dSealReach reach) { seal_reach = reach; }
    F3dSealReach SealReach() const { return seal_reach; }

  protected:
    F3dSealReach seal_reach;
};
} // namespace N64c

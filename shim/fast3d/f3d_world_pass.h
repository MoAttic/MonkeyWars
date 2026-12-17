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
class F3dWorldPass {
  public:
    virtual ~F3dWorldPass() = default;
    virtual bool Begin(uint32_t width, uint32_t height, bool area) = 0;
    virtual void Bind() const = 0;
    virtual void End(int native_width, int native_height, F3dWorldRect clip, bool area) = 0;
    // Seals a range drawn straight into the bound surface, inside clip, where no world target drew it.
    virtual void SealInPlace(const F3dWorldSurface& surface, F3dWorldRect clip) = 0;
};
} // namespace N64c

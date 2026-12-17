// SPDX-License-Identifier: GPL-3.0-or-later
// A color-image address can be reused at a different resolution. Keep its framebuffer ID,
// but refresh the native coordinate system and, when needed, its scaled allocation. The height comes
// from the game's scissor, which can cover part of the image (one player's view): at an unchanged
// width a smaller height keeps the surface's own.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>

namespace N64c {
// A VI surface manages its own allocation to preserve complete native rows.
// It still needs scaled draw coordinates when that allocation differs from the native size.
template <class Framebuffer>
bool SurfaceHasScaledCoordinates(const Framebuffer& fb)
{
    return fb.resize || fb.applied_width != fb.orig_width || fb.applied_height != fb.orig_height;
}

template <class Interpreter, class Renderer>
int ColorImageSurface(Interpreter& gfx, Renderer& renderer, std::map<uint32_t, int>& surfaces,
                      uint32_t phys, uint32_t width, uint32_t height,
                      bool preserve_rows = false)
{
    auto it = surfaces.find(phys);
    if (it == surfaces.end()) {
        const int fb = gfx.CreateFrameBuffer(width, height, width, height, 1);
        it = surfaces.emplace(phys, fb).first;
    }
    auto& info = gfx.mFrameBuffers.at(it->second);
    if (info.orig_width == width && height < info.orig_height)
        height = info.orig_height;
    if (info.orig_width != width || info.orig_height != height || preserve_rows || !info.resize) {
        info.orig_width = info.native_width = width;
        info.orig_height = info.native_height = height;
        uint32_t scaled_width = width, scaled_height = height;
        gfx.AdjustWidthHeightForScale(scaled_width, scaled_height, width, height);
        // StartFrame must leave manually scaled targets to this function.
        info.resize = !preserve_rows;
        if (preserve_rows)
            scaled_height = height * std::max(1u, (scaled_height + height / 2) / height);
        if (info.applied_width != scaled_width || info.applied_height != scaled_height) {
            renderer.UpdateFramebufferParameters(it->second, scaled_width, scaled_height, 1, true, true, true, true);
            info.applied_width = scaled_width;
            info.applied_height = scaled_height;
        }
    }
    return it->second;
}
} // namespace N64c

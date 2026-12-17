// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdint>
#include "f3d_markers.h"

namespace N64c {
// The menu font span (kMenuFontBegin, kMenuFontEnd in f3d_markers.h) tags the menu text draws.
extern thread_local bool g_menu_font;

// Tagged menu font rectangles always point-sample their native CI4 glyph bitmaps so subpixel positions,
// fractional widget scaling, or clipped edges never trigger bilinear or 3-point chroma-key bleed.
inline bool MenuFontUsesPoint(bool menu_font, bool is_rect)
{
    return menu_font && is_rect;
}

inline bool UseLinearFilter(bool rdp_is_point, bool menu_font, bool is_rect, bool rect_uses_point)
{
    return !rdp_is_point && !MenuFontUsesPoint(menu_font, is_rect) && !rect_uses_point;
}

// Snap a clip-space coordinate in [-1, 1] onto an exact integer framebuffer pixel edge for the given
// target extent so nearest-neighbor menu glyphs avoid uneven subpixel jitter while sharing exact seams.
inline float SnapNdcToPixel(float ndc, uint32_t extent)
{
    if (extent == 0)
        return ndc;
    const float pixel = std::round((ndc + 1.0f) * 0.5f * (float)extent);
    return (pixel * 2.0f / (float)extent) - 1.0f;
}
} // namespace N64c

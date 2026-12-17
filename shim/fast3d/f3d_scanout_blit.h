// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace N64c {
// A bilinear read reaches a destination pixel exactly while its footprint covers at most two source texels on each axis.
// A source more than twice the destination on either axis is minified past that: the copy must average the area it covers
// (F3dAreaBlit) and not sample it.
constexpr uint64_t kBilinearMaxMinification = 2;
constexpr bool NeedsAreaAverage(uint64_t source_width, uint64_t source_height, uint64_t dest_width, uint64_t dest_height)
{
    return source_width > kBilinearMaxMinification * dest_width || source_height > kBilinearMaxMinification * dest_height;
}

// The VI copy keeps the raster's integer pixels when it is a plain copy, and interpolates when either axis is resized.
constexpr bool InterpolatesVi(uint64_t source_width, uint64_t source_height, uint64_t dest_width, uint64_t dest_height)
{
    return source_width != dest_width || source_height != dest_height;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Where the RDP reads a tile's texels and where Fast3D's texture import (interpreter.cpp) reads them differently.
// - A tile whose line is 0 (SetTile line field 0) reads the same TMEM row for every t: on the RDP texel (s, t) is at
//   t * line + s. The menu text setup sets tile 1 that way over the text texture it loads at TMEM 0 (ONSCRN.c
//   OnScreen_SetupTextRendering), and every sprite drawn after it with combiner 26 (the red match entry transition,
//   MENU_IMAGE.c Frontend_DrawMenuImage) takes TEXEL1 from it. Fast3D sizes a block load by the tile's line, finds a
//   width of 0, keeps the cache entry it has just made and returns without an upload (ImportTexture), so TEXEL1 samples
//   a texture with no picture or whatever picture an evicted entry left in a recycled texture name. The import here
//   gives such a tile its one row. The key holds the row's byte count and a row flag, so even an equally sized
//   normal load has a separate entry.
// - A texture rectangle stepping one texel per pixel from a whole texel puts every RDP sample on a texel's own
//   coordinate (fraction 0), so the RDP's bilinear and 3-point filters return that texel alone: the cartridge's 2D
//   art drawn at its own size is sharp on the N64. Fast3D draws the rectangle at the target's resolution and filters
//   it there, mixing each texel with its neighbours across the texel. A mostly transparent texture (1-bit alpha,
//   transparent texels black) loses alpha and colour along every thin opaque feature. Such a rectangle samples the
//   texel it covers (point), which is what the RDP shows.
namespace N64c {
// Bits per texel of a SetTile size code (G_IM_SIZ_4b, 8b, 16b, 32b are 0 to 3).
inline uint32_t TileTexelBits(uint32_t siz)
{
    return 4u << (siz & 3u);
}

// Texels across a tile from its SetTileSize corners (10.2 fixed point, both inclusive).
inline uint32_t TileTexels(int32_t ul, int32_t lr)
{
    const int32_t n = (lr - ul + 4) / 4;
    return n > 0 ? (uint32_t)n : 0u;
}

// The TMEM byte (from the tile's tmem) the RDP reads texel (s, t) of a tile from: rows are line bytes apart.
inline uint32_t TmemTexelByte(uint32_t line_bytes, uint32_t siz, uint32_t s, uint32_t t)
{
    return t * line_bytes + s * TileTexelBits(siz) / 8u;
}

// The bytes of the one row a line 0 tile reads (its width from SetTileSize, at most what the load holds); 0 for any
// other tile, which keeps Fast3D's own import.
inline uint32_t RowRepeatBytes(uint32_t line_bytes, uint32_t siz, int32_t uls, int32_t lrs, uint32_t loaded_bytes)
{
    if (line_bytes != 0)
        return 0;
    const uint32_t row = (TileTexels(uls, lrs) * TileTexelBits(siz) + 7u) / 8u;
    return row < loaded_bytes ? row : loaded_bytes;
}

// TextureCacheKey compares this byte as part of its identity. The SetTile palette occupies bits 0 to 3.
// Leave size_bytes available for the host's bounded inspection of the backing texture.
inline uint8_t RowRepeatPaletteKey(uint8_t palette)
{
    constexpr uint8_t row_repeat = 1u << 7;
    return palette | row_repeat;
}

struct TextureLoadSpan {
    uint32_t line_bytes;
    uint32_t size_bytes;
};

struct TextureExtent {
    uint32_t width, height;
    bool operator==(const TextureExtent&) const = default;
};

template <class Tile> TextureExtent TileExtent(const Tile& tile)
{
    return {TileTexels(tile.uls, tile.lrs), TileTexels(tile.ult, tile.lrt)};
}

// The part of a load a draw samples. mip_levels is the level field of the cartridge's latest gSPTexture, the count of
// mip levels below the base: when it is not zero the load holds the pyramid and the draw samples only its base tile, so
// the upload stops at the tile's size. A clamped axis stops there too. An unclamped load with no mip levels is kept
// whole, a window the cartridge scrolls through, whatever its size beside the tile.
inline TextureExtent CropTexture(TextureExtent loaded, TextureExtent tile, bool clamp_s, bool clamp_t,
                                 unsigned mip_levels)
{
    const bool mip_pyramid = mip_levels > 0;
    if ((mip_pyramid || clamp_s) && tile.width > 0 && tile.width < loaded.width)
        loaded.width = tile.width;
    if ((mip_pyramid || clamp_t) && tile.height > 0 && tile.height < loaded.height)
        loaded.height = tile.height;
    return loaded;
}

// A block's line fields describe the whole load when SetTextureImage width is 1.
// Resolve the source pitch before cropping the destination texture.
inline uint32_t TextureSourcePitch(uint32_t source, uint32_t bytes, uint32_t row)
{
    return source == bytes ? row : source;
}

inline uint64_t TextureSourceSpan(uint32_t bytes, uint32_t loaded_bytes, uint32_t row, uint32_t pitch)
{
    if (!row || pitch <= row || pitch == loaded_bytes)
        return bytes;
    const uint32_t rows = bytes / row;
    return rows > 1 ? uint64_t(rows - 1) * pitch + row : bytes;
}

inline bool TextureSourceInBounds(const uint8_t* addr, const uint8_t* lo, const uint8_t* hi, uint32_t size_bytes,
                                  uint32_t loaded_bytes, uint32_t loaded_line, uint32_t source_pitch, size_t& out_len)
{
    if (!lo || addr < lo || addr >= hi)
        return false;
    const uint64_t span = TextureSourceSpan(size_bytes, loaded_bytes, loaded_line, source_pitch);
    const uint64_t avail = (uint64_t)(hi - addr);
    out_len = (size_t)(span < avail ? span : avail);
    return true;
}

// Two independent 64-bit hashes of a texture's RDRAM source bytes for once-per-task cache validation
// without scanning unused cache entries or duplicating every texture's bytes on the heap.
struct TextureContentHash {
    uint64_t lo = 0, hi = 0;
    bool operator==(const TextureContentHash&) const = default;
};

inline TextureContentHash HashTextureBytes(const uint8_t* ptr, size_t len)
{
    uint64_t h1 = 0xcbf29ce484222325ull ^ (uint64_t)len;
    uint64_t h2 = 0x9e3779b97f4a7c15ull ^ ((uint64_t)len * 0xbf58476d1ce4e5b9ull);
    size_t i = 0;
    for (; i + 8 <= len; i += 8) {
        uint64_t w;
        std::memcpy(&w, ptr + i, sizeof w);
        h1 = (h1 ^ w) * 0x100000001b3ull;
        h2 = (h2 ^ (w + 0x9e3779b97f4a7c15ull)) * 0x94d049bb133111ebull;
        h2 ^= h2 >> 31;
    }
    if (i < len) {
        uint64_t tail = 0;
        std::memcpy(&tail, ptr + i, len - i);
        h1 = (h1 ^ tail) * 0x100000001b3ull;
        h2 = (h2 ^ (tail + 0x9e3779b97f4a7c15ull)) * 0x94d049bb133111ebull;
        h2 ^= h2 >> 31;
    }
    h1 ^= h1 >> 33;
    h1 *= 0xff51afd7ed558ccdull;
    h1 ^= h1 >> 33;
    h2 ^= h2 >> 30;
    h2 *= 0xbf58476d1ce4e5b9ull;
    h2 ^= h2 >> 27;
    return {h1, h2};
}

inline std::array<uint8_t, 4> DecodeTlutEntry(const uint8_t* entry, bool ia)
{
    if (ia)
        return {entry[0], entry[0], entry[0], entry[1]};
    const uint16_t color = uint16_t(entry[0]) << 8 | entry[1];
    const auto expand = [](unsigned channel) { return uint8_t((channel << 3) | (channel >> 2)); };
    return {expand(color >> 11), expand(color >> 6 & 31), expand(color >> 1 & 31), uint8_t((color & 1) * 255)};
}

struct LoadTileMetrics {
    uint32_t offset_x_bytes;
    uint32_t tile_line_bytes;
    uint32_t full_image_line_bytes;
    uint32_t size_bytes;
    uint32_t start_offset_bytes;
    bool operator==(const LoadTileMetrics&) const = default;
};

// Byte offsets and strides for G_LOADTILE from 10.2 tile coordinates and the SetTextureImage width and size code.
// G_IM_SIZ_4b packs two texels per byte; 8b, 16b and 32b occupy 1, 2 and 4 bytes per texel.
inline LoadTileMetrics ComputeLoadTileMetrics(uint32_t siz, uint32_t uls, uint32_t ult, uint32_t lrs, uint32_t lrt,
                                              uint32_t full_image_width)
{
    uint32_t full_image_line_bytes = 0;
    switch (siz) {
    case 0: // G_IM_SIZ_4b
        full_image_line_bytes = (full_image_width + 1u) >> 1u;
        break;
    case 2: // G_IM_SIZ_16b
        full_image_line_bytes = full_image_width << 1u;
        break;
    case 3: // G_IM_SIZ_32b
        full_image_line_bytes = full_image_width << 2u;
        break;
    default: // G_IM_SIZ_8b
        full_image_line_bytes = full_image_width;
        break;
    }
    if (lrs < uls || lrt < ult)
        return {0u, 0u, full_image_line_bytes, 0u, 0u};

    const uint32_t offset_x = uls >> 2u;
    const uint32_t offset_y = ult >> 2u;
    const uint32_t tile_width = ((lrs - uls) >> 2u) + 1u;
    const uint32_t tile_height = ((lrt - ult) >> 2u) + 1u;
    uint32_t offset_x_bytes = 0;
    uint32_t tile_line_bytes = 0;
    switch (siz) {
    case 0: // G_IM_SIZ_4b
        offset_x_bytes = offset_x >> 1u;
        tile_line_bytes = (tile_width + 1u) >> 1u;
        break;
    case 2: // G_IM_SIZ_16b
        offset_x_bytes = offset_x << 1u;
        tile_line_bytes = tile_width << 1u;
        break;
    case 3: // G_IM_SIZ_32b
        offset_x_bytes = offset_x << 2u;
        tile_line_bytes = tile_width << 2u;
        break;
    default: // G_IM_SIZ_8b
        offset_x_bytes = offset_x;
        tile_line_bytes = tile_width;
        break;
    }
    const uint32_t size_bytes = tile_line_bytes * tile_height;
    const uint32_t start_offset_bytes = full_image_line_bytes * offset_y + offset_x_bytes;
    return {offset_x_bytes, tile_line_bytes, full_image_line_bytes, size_bytes, start_offset_bytes};
}

inline void DecodeCi8(const uint8_t* source, uint32_t pitch, TextureExtent extent, const uint8_t* const* palettes,
                      bool ia, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t index = source[y * pitch + x];
            const auto rgba = DecodeTlutEntry(palettes[index / 128] + (index % 128) * 2, ia);
            for (const uint8_t channel : rgba)
                *destination++ = channel;
        }
    }
}

inline void DecodeCi4(const uint8_t* source, uint32_t pitch, TextureExtent extent, const uint8_t* palette, bool ia,
                      uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t index = (row[x >> 1] >> (4u - ((x & 1u) << 2))) & 0xfu;
            const auto rgba = DecodeTlutEntry(palette + index * 2, ia);
            for (const uint8_t channel : rgba)
                *destination++ = channel;
        }
    }
}

inline void DecodeIa4(const uint8_t* source, uint32_t pitch, TextureExtent extent, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t part = (row[x >> 1] >> (4u - ((x & 1u) << 2))) & 0xfu;
            const uint8_t intensity = uint8_t((part >> 1) * 0x24u);
            const uint8_t alpha = (part & 1u) ? 255u : 0u;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = alpha;
        }
    }
}

inline void DecodeIa8(const uint8_t* source, uint32_t pitch, TextureExtent extent, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t byte = row[x];
            const uint8_t intensity = uint8_t((byte >> 4) * 0x11u);
            const uint8_t alpha = uint8_t((byte & 0xfu) * 0x11u);
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = alpha;
        }
    }
}

inline void DecodeIa16(const uint8_t* source, uint32_t pitch, TextureExtent extent, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t intensity = row[(size_t)x * 2];
            const uint8_t alpha = row[(size_t)x * 2 + 1];
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = alpha;
        }
    }
}

inline void DecodeI4(const uint8_t* source, uint32_t pitch, TextureExtent extent, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t intensity = uint8_t(((row[x >> 1] >> (4u - ((x & 1u) << 2))) & 0xfu) * 0x11u);
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
        }
    }
}

inline void DecodeI8(const uint8_t* source, uint32_t pitch, TextureExtent extent, uint8_t* destination)
{
    for (uint32_t y = 0; y < extent.height; ++y) {
        const uint8_t* row = source + (size_t)y * pitch;
        for (uint32_t x = 0; x < extent.width; ++x) {
            const uint8_t intensity = row[x];
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
            *destination++ = intensity;
        }
    }
}

template <class Tile, class Loaded>
TextureLoadSpan DrawTextureLoadSpan(const Tile& tile, const Loaded& loaded)
{
    const uint32_t row = RowRepeatBytes(tile.line_size_bytes, tile.siz, tile.uls, tile.lrs, loaded.size_bytes);
    if (row != 0)
        return { row, row };

    if ((loaded.line_size_bytes != loaded.size_bytes || loaded.full_image_line_size_bytes != loaded.size_bytes) &&
        loaded.line_size_bytes > 0)
        return { loaded.line_size_bytes, loaded.size_bytes };

    // RGBA32's tile stride is interleaved in TMEM. The texture contains both banks.
    const uint32_t line = tile.siz == 3 ? 2 * tile.line_size_bytes : tile.line_size_bytes;
    return { line != 0 ? line : 1, loaded.orig_size_bytes };
}

// For one import of a line 0 tile, the loaded texture reads as one row of row bytes: Fast3D's importers then take a
// width of row bytes and a height of 1 (an image line distinct from the load, so they use it), the texture every t
// of the tile samples. The load's own sizes come back when the import ends.
template <class Loaded> struct RowRepeatLoad {
    Loaded& loaded;
    const uint32_t line, full, size;
    const bool active;
    RowRepeatLoad(Loaded& l, uint32_t row)
        : loaded(l), line(l.line_size_bytes), full(l.full_image_line_size_bytes), size(l.size_bytes), active(row != 0)
    {
        if (!active)
            return;
        l.line_size_bytes = row;
        l.full_image_line_size_bytes = 0;
        l.size_bytes = row;
    }
    ~RowRepeatLoad()
    {
        if (!active)
            return;
        loaded.line_size_bytes = line;
        loaded.full_image_line_size_bytes = full;
        loaded.size_bytes = size;
    }
    RowRepeatLoad(const RowRepeatLoad&) = delete;
    RowRepeatLoad& operator=(const RowRepeatLoad&) = delete;
};

// S and T start in S10.5, their steps are S5.10, and the tile origin is U10.2.
inline bool WholeTexelAxis(int start, int step, int origin, unsigned shift)
{
    const int divisor = shift <= 10 ? 1 << shift : 1;
    const int scale = shift > 10 ? 1 << (16 - shift) : 1;
    const int unit_step = 1024 * divisor;
    return (start * scale - origin * 8 * divisor) % (32 * divisor) == 0 &&
           (step * scale == unit_step || step * scale == -unit_step);
}

struct RectSampling {
    int x, y, s, t, ds, dt;

    template <class Tile> bool WholeTexels(const Tile& tile) const
    {
        return x % 4 == 0 && y % 4 == 0 &&
               WholeTexelAxis(s, ds, tile.uls, tile.shifts) &&
               WholeTexelAxis(t, dt, tile.ult, tile.shiftt);
    }
};

inline unsigned SampledTile(unsigned first, unsigned slot)
{
    return first >= 2 ? first : first + slot;
}

template <class Tiles>
bool RectUsesPoint(bool bilerp, const RectSampling* rect, unsigned first, const bool* used, const Tiles& tiles)
{
    if (!bilerp || !rect || !(used[0] || used[1]))
        return false;
    for (unsigned slot = 0; slot < 2; ++slot)
        if (used[slot] && !rect->WholeTexels(tiles[SampledTile(first, slot)]))
            return false;
    return true;
}

inline thread_local const RectSampling* active_rect_sampling = nullptr;
} // namespace N64c

// SPDX-License-Identifier: GPL-3.0-or-later
// The TMEM reads of f3d_tmem.h against the RDP, driven the way the patched Fast3D interpreter drives them: a block load
// imported through Fast3D's line size rule (interpreter.cpp GetEffectiveLineSize, ImportTextureI4), and a texture
// rectangle drawn at its own size sampled at the target's pixels.
#include "../fast3d/f3d_tmem.h"
#include "../fast3d/f3d_upload_buffer.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

// The loaded texture fields Fast3D's importers read (interpreter.h LoadedTexture).
struct Loaded {
    uint32_t line_size_bytes, full_image_line_size_bytes, size_bytes;
    uint32_t orig_size_bytes;
};
struct Tile {
    uint32_t line_size_bytes, siz, uls, lrs;
};
// A LoadBlock: Fast3D sets the line and the image line to the whole load (GfxDpLoadBlock, SetTextureImage width 1).
Loaded block_load(uint32_t bytes) { return { bytes, bytes, bytes, bytes }; }

// interpreter.cpp GetEffectiveLineSize and the I4 importer's loop (ImportTextureI4), as pinned.
uint32_t effective_line(uint32_t line, uint32_t full, uint32_t size, uint32_t tile_line)
{
    if ((line != size || full != size) && line > 0)
        return line;
    return tile_line;
}
struct Image {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> texels; // 4-bit intensities
};
Image import_i4(const Loaded& loaded, const uint8_t* addr, uint32_t tile_line)
{
    Image image;
    const uint32_t width_bytes =
        effective_line(loaded.line_size_bytes, loaded.full_image_line_size_bytes, loaded.size_bytes, tile_line);
    image.width = width_bytes * 2;
    image.height = width_bytes > 0 ? loaded.size_bytes / width_bytes : 0;
    uint32_t full = loaded.full_image_line_size_bytes;
    if (full == loaded.size_bytes)
        full = image.width / 2;
    for (uint32_t y = 0; y < image.height; y++)
        for (uint32_t x = 0; x < image.width; x++) {
            const uint32_t index = y * (full * 2) + x;
            image.texels.push_back((addr[index / 2] >> (4 - (index % 2) * 4)) & 0xf);
        }
    return image;
}
// The texel the RDP reads for (s, t) of a 4-bit tile.
uint8_t rdp_i4(const uint8_t* tmem, uint32_t line_bytes, uint32_t s, uint32_t t)
{
    const uint32_t byte = N64c::TmemTexelByte(line_bytes, 0, s, t);
    return (tmem[byte] >> ((s & 1) ? 0 : 4)) & 0xf;
}

// The menu text setup (ONSCRN.c OnScreen_SetupTextRendering): the text texture loaded at TMEM 0 by a block of 144
// 16-bit words (288 bytes), tile 0 reading it with a line of 2 (16 bytes), tile 1 with a line of 0 over 16x16 texels.
void line_zero_tile_reads_its_first_row()
{
    uint8_t tmem[288];
    for (uint32_t i = 0; i < sizeof tmem; i++)
        tmem[i] = (uint8_t)(i * 37 + 11);
    const uint32_t siz_4b = 0, uls = 0, lrs = 60, tile1_line = 0, tile0_line = 16;
    Loaded loaded = block_load(sizeof tmem);

    // Fast3D as pinned: the line 0 tile has a width of 0, so its import uploads nothing.
    check(import_i4(loaded, tmem, tile1_line).width == 0, "pinned Fast3D finds no picture in a line 0 tile");

    const uint32_t row = N64c::RowRepeatBytes(tile1_line, siz_4b, uls, lrs, loaded.size_bytes);
    check(row == 8, "a 16 texel 4-bit row is 8 bytes");
    check(N64c::RowRepeatBytes(tile0_line, siz_4b, 0, 92, loaded.size_bytes) == 0, "a tile with a line keeps Fast3D's import");
    check(N64c::RowRepeatBytes(0, siz_4b, 0, 4092, 100) == 100, "a row never reaches past the load");
    for (uint8_t palette = 0; palette < 16; ++palette) {
        const uint8_t row_key = N64c::RowRepeatPaletteKey(palette);
        check(row_key >= 16 && (row_key & 15) == palette,
              "an equally sized normal load cannot share a row key");
    }

    const Tile repeated{ tile1_line, siz_4b, uls, lrs };
    const Tile normal{ tile0_line, siz_4b, uls, 92 };
    const Loaded shaped{ 32, 64, sizeof tmem, sizeof tmem };
    const auto repeated_span = N64c::DrawTextureLoadSpan(repeated, shaped);
    check(repeated_span.line_bytes == row && repeated_span.size_bytes == row,
          "the repeated row precedes the shaped stride in draw dimensions");
    const auto normal_span = N64c::DrawTextureLoadSpan(normal, shaped);
    check(normal_span.line_bytes == shaped.line_size_bytes && normal_span.size_bytes == shaped.size_bytes,
          "a normal tile keeps the shaped stride");
    const auto rgba32 = N64c::DrawTextureLoadSpan(Tile{ 16, 3, 0, 92 }, loaded);
    check(rgba32.line_bytes == 32 && rgba32.size_bytes == loaded.orig_size_bytes,
          "the ordinary RGBA32 tile stride still counts both TMEM banks");

    Image image;
    {
        N64c::RowRepeatLoad<Loaded> scope(loaded, row);
        image = import_i4(loaded, tmem, tile1_line);
    }
    check(image.width == 16 && image.height == 1, "the line 0 tile imports one row as wide as the tile");
    bool same = image.texels.size() == 16;
    for (uint32_t t = 0; same && t < 16; t++)
        for (uint32_t s = 0; s < 16; s++)
            same &= image.texels[s] == rdp_i4(tmem, tile1_line, s, t);
    check(same, "every t of the line 0 tile samples the RDP's row");
    check(loaded.line_size_bytes == 288 && loaded.full_image_line_size_bytes == 288 && loaded.size_bytes == 288,
          "the load's own sizes come back after the import");

    // Tile 0 still imports the whole load as the RDP lays it out (32 texels a row).
    const Image tile0 = import_i4(loaded, tmem, tile0_line);
    bool tile0_same = tile0.width == 32 && tile0.height == 18;
    for (uint32_t t = 0; tile0_same && t < 18; t++)
        for (uint32_t s = 0; s < 32; s++)
            tile0_same &= tile0.texels[t * 32 + s] == rdp_i4(tmem, tile0_line, s, t);
    check(tile0_same, "a tile with a line keeps its whole picture");
}

void crop_preserves_source_pitch()
{
    const auto cropped = N64c::CropTexture({16, 6}, {13, 4}, true, true, 0);
    check(cropped == N64c::TextureExtent{13, 4}, "a clamped upload removes row and column padding");
    check(N64c::TextureSourcePitch(192, 192, 32) == 32, "RGBA16 keeps 16 source texels per row after a crop");
    check(N64c::TextureSourcePitch(384, 384, 64) == 64, "RGBA32 keeps 16 source texels per row after a crop");
    check(N64c::TextureSourcePitch(64, 48, 16) == 64, "LoadTile keeps the source image stride");
    check(N64c::TextureSourceSpan(48, 48, 16, 64) == 144, "the cache watches the last pitched row in RDRAM");
    check(N64c::TextureSourceSpan(32, 32, 32, 32) == 32, "a block uses all its contiguous bytes");
    check(N64c::TextureSourceSpan(8, 48, 16, 64) == 8, "one repeated row watches only its own bytes");
    check(N64c::CropTexture({32, 42}, {32, 32}, false, false, 3) == N64c::TextureExtent{32, 32},
          "the upload excludes the packed mip rows below the base tile");
    check(N64c::CropTexture({32, 64}, {32, 20}, false, false, 0) == N64c::TextureExtent{32, 64},
          "an unclamped scrolling tile keeps the complete load");
    // The pyramid is told by the cartridge's mip level count, never by how big the load is beside its tile.
    check(N64c::CropTexture({32, 38}, {32, 32}, false, false, 0) == N64c::TextureExtent{32, 38},
          "a padded load 1.2 times its tile with no mip levels is not cropped like a pyramid");
    check(N64c::CropTexture({16, 7}, {16, 4}, false, false, 2) == N64c::TextureExtent{16, 4},
          "a pyramid of three rows' worth of levels, 1.75 times its tile, is cropped to its base");
    check(N64c::CropTexture({32, 64}, {32, 20}, false, false, 1) == N64c::TextureExtent{32, 20},
          "any load with mip levels stops at the base tile");
}

void texture_content_hash_detects_in_place_writes()
{
    std::array<uint8_t, 131> rdram{};
    for (size_t i = 0; i < rdram.size(); ++i)
        rdram[i] = (uint8_t)(i * 19 + 7);
    const uint8_t* lo = rdram.data();
    const uint8_t* hi = rdram.data() + rdram.size();
    size_t len = 0;
    check(N64c::TextureSourceInBounds(lo + 16, lo, hi, 64, 64, 64, 64, len) && len == 64,
          "in-bounds texture span keeps its full byte length");
    check(N64c::TextureSourceInBounds(lo + 100, lo, hi, 64, 64, 64, 64, len) && len == 31,
          "span near end of RDRAM clamps to remaining bytes");
    check(!N64c::TextureSourceInBounds(lo - 1, lo, hi, 16, 16, 16, 16, len),
          "pointer before RDRAM is not tracked");
    check(!N64c::TextureSourceInBounds(hi, lo, hi, 16, 16, 16, 16, len),
          "pointer at end of RDRAM is not tracked");

    const auto base = N64c::HashTextureBytes(lo + 3, 125); // unaligned pointer and non-multiple-of-8 tail
    check(base == N64c::HashTextureBytes(lo + 3, 125), "identical bytes produce identical hash");
    for (size_t pos : {size_t(3), size_t(4), size_t(64), size_t(127)}) {
        rdram[pos] ^= 0x01u;
        check(!(N64c::HashTextureBytes(lo + 3, 125) == base), "single-bit write changes texture hash");
        rdram[pos] ^= 0x01u;
    }
    check(!(N64c::HashTextureBytes(lo + 3, 124) == base), "length change changes texture hash");
}

void indexed_rows_use_the_active_palette_format()
{
    std::array<uint8_t, 256> lower{}, upper{};
    lower[0] = 0xf8;
    lower[1] = 0x01;
    lower[254] = 0x07;
    lower[255] = 0xc1;
    upper[0] = 0x00;
    upper[1] = 0x3f;
    upper[254] = 0xff;
    upper[255] = 0xfe;
    const uint8_t* palettes[] = {lower.data(), upper.data()};
    const uint8_t source[] = {0, 127, 44, 45, 128, 255, 46, 47};
    std::array<uint8_t, 20> actual{};
    actual.back() = 0xcb;
    N64c::DecodeCi8(source, 4, {2, 2}, palettes, false, actual.data());
    check(actual == std::array<uint8_t, 20>{255, 0, 0, 255, 0, 255, 0, 255,
                                            0, 0, 255, 255, 255, 255, 255, 0, 0, 0, 0, 0xcb},
          "CI8 compacts only visible texels, preserving both palette banks and alpha bits");
    N64c::DecodeCi8(source, 4, {2, 2}, palettes, true, actual.data());
    check(actual == std::array<uint8_t, 20>{248, 248, 248, 1, 7, 7, 7, 193,
                                            0, 0, 0, 63, 255, 255, 255, 254, 0, 0, 0, 0xcb},
          "IA16 TLUT entries use both bytes for independent intensity and alpha");
    check(N64c::DecodeTlutEntry(upper.data() + 254, true) == std::array<uint8_t, 4>{255, 255, 255, 254},
          "CI4 uses the same IA decode at the end of palette 15");

    // CI4 with cropped odd width (3 of 4 loaded texels per row) and pitched rows (stride 4 bytes = 8 texels).
    std::array<uint8_t, 32> ci4_pal{};
    // entry 0: red (0xf801), entry 1: green (0x07c1), entry 2: blue (0x003f), entry 15: white transparent (0xfffe)
    ci4_pal[0] = 0xf8; ci4_pal[1] = 0x01;
    ci4_pal[2] = 0x07; ci4_pal[3] = 0xc1;
    ci4_pal[4] = 0x00; ci4_pal[5] = 0x3f;
    ci4_pal[30] = 0xff; ci4_pal[31] = 0xfe;
    // Two rows with pitch 4 bytes; bytes 2..3 of each row are padding outside the cropped 3x2 window.
    const uint8_t ci4_src[] = {
        0x01, 0x2f, 0xaa, 0xbb,
        0xf2, 0x10, 0xcc, 0xdd,
    };
    const auto ci4_extent = N64c::CropTexture({8, 4}, {3, 2}, true, true, 0);
    check(ci4_extent == N64c::TextureExtent{3, 2}, "CI4 clamped crop removes odd-width and row padding");
    check(N64c::CropTexture({16, 7}, {16, 4}, false, false, 2) == N64c::TextureExtent{16, 4},
          "CI4 mip pyramid crops to base tile regardless of ratio");
    std::array<uint8_t, 25> ci4_out{};
    ci4_out.back() = 0x5a;
    N64c::DecodeCi4(ci4_src, N64c::TextureSourcePitch(4, 16, 2), ci4_extent, ci4_pal.data(), false, ci4_out.data());
    check(ci4_out == std::array<uint8_t, 25>{
                         255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255,
                         255, 255, 255, 0, 0, 0, 255, 255, 0, 255, 0, 255, 0x5a},
          "CI4 decodes cropped pitched RGBA16 palette rows without touching padding or sentinel");

    // IA16 palette mode on CI4.
    N64c::DecodeCi4(ci4_src, 4, {2, 1}, ci4_pal.data(), true, ci4_out.data());
    check(ci4_out[0] == 248 && ci4_out[1] == 248 && ci4_out[2] == 248 && ci4_out[3] == 1 &&
              ci4_out[4] == 7 && ci4_out[5] == 7 && ci4_out[6] == 7 && ci4_out[7] == 193,
          "CI4 IA16 palette mode decodes intensity and alpha bytes");
}

void intensity_importers_crop_preserve_pitch_and_grow_upload_buffer()
{
    // IA4: 2 texels per byte (3-bit intensity * 0x24, 1-bit alpha).
    // Padded LoadBlock: 4 bytes/row (8 texels), 3 rows (12 bytes total), clamped crop to 3x2.
    const uint8_t ia4_src[] = {
        0xf0, 0x9e, 0x55, 0x66, // row 0: (7,1), (0,0), (4,1), [skip (7,0) + padding]
        0x3a, 0x21, 0x77, 0x88, // row 1: (1,1), (5,0), (1,0), [skip (0,1) + padding]
        0xff, 0xff, 0xff, 0xff, // row 2: cropped out
    };
    const uint32_t ia4_pitch = N64c::TextureSourcePitch(12, 12, 4);
    check(ia4_pitch == 4, "IA4 LoadBlock preserves pre-crop row pitch");
    const auto ia4_extent = N64c::CropTexture({8, 3}, {3, 2}, true, true, 0);
    std::array<uint8_t, 25> ia4_out{};
    ia4_out.back() = 0xa5;
    N64c::DecodeIa4(ia4_src, ia4_pitch, ia4_extent, ia4_out.data());
    check(ia4_out == std::array<uint8_t, 25>{
                         252, 252, 252, 255, 0, 0, 0, 0, 144, 144, 144, 255,
                         36, 36, 36, 255, 180, 180, 180, 0, 36, 36, 36, 0, 0xa5},
          "IA4 crops width/height and preserves source pitch");

    // IA8: 1 byte per texel (4-bit intensity * 0x11, 4-bit alpha * 0x11), pitched LoadTile stride 4, crop 2x2.
    const uint8_t ia8_src[] = {
        0xf0, 0x8a, 0x11, 0x22,
        0x0f, 0x3c, 0x33, 0x44,
        0xee, 0xee, 0xee, 0xee,
    };
    const uint32_t ia8_pitch = N64c::TextureSourcePitch(4, 9, 3);
    check(ia8_pitch == 4, "IA8 LoadTile preserves source image stride");
    const auto ia8_extent = N64c::CropTexture({3, 3}, {2, 2}, false, false, 1);
    std::array<uint8_t, 17> ia8_out{};
    ia8_out.back() = 0xb6;
    N64c::DecodeIa8(ia8_src, ia8_pitch, ia8_extent, ia8_out.data());
    check(ia8_out == std::array<uint8_t, 17>{
                         0xff, 0xff, 0xff, 0x00, 0x88, 0x88, 0x88, 0xaa,
                         0x00, 0x00, 0x00, 0xff, 0x33, 0x33, 0x33, 0xcc, 0xb6},
          "IA8 mip-pyramid crop preserves LoadTile stride");

    // IA16: 2 bytes per texel (intensity, alpha), LoadBlock full == size (24 bytes, 8 bytes/row = 4 texels), crop 2x2.
    const uint8_t ia16_src[] = {
        10, 20, 30, 40, 99, 99, 99, 99,
        50, 60, 70, 80, 88, 88, 88, 88,
        11, 12, 13, 14, 15, 16, 17, 18,
    };
    const uint32_t ia16_pitch = N64c::TextureSourcePitch(24, 24, 8);
    check(ia16_pitch == 8, "IA16 LoadBlock preserves pre-crop byte pitch");
    const auto ia16_extent = N64c::CropTexture({4, 3}, {2, 2}, true, true, 0);
    std::array<uint8_t, 17> ia16_out{};
    ia16_out.back() = 0xc7;
    N64c::DecodeIa16(ia16_src, ia16_pitch, ia16_extent, ia16_out.data());
    check(ia16_out == std::array<uint8_t, 17>{
                          10, 10, 10, 20, 30, 30, 30, 40,
                          50, 50, 50, 60, 70, 70, 70, 80, 0xc7},
          "IA16 crops cleanly without skewing rows");

    // I4: 2 texels per byte (4-bit intensity replicated to RGBA), LoadTile stride 4, crop 3x2.
    const uint8_t i4_src[] = {
        0x1f, 0x80, 0xaa, 0xbb,
        0x07, 0xc3, 0xcc, 0xdd,
    };
    const auto i4_extent = N64c::CropTexture({6, 2}, {3, 2}, true, false, 0);
    std::array<uint8_t, 25> i4_out{};
    i4_out.back() = 0xd8;
    N64c::DecodeI4(i4_src, N64c::TextureSourcePitch(4, 6, 3), i4_extent, i4_out.data());
    check(i4_out == std::array<uint8_t, 25>{
                        0x11, 0x11, 0x11, 0x11, 0xff, 0xff, 0xff, 0xff, 0x88, 0x88, 0x88, 0x88,
                        0x00, 0x00, 0x00, 0x00, 0x77, 0x77, 0x77, 0x77, 0xcc, 0xcc, 0xcc, 0xcc, 0xd8},
          "I4 crops odd width with pitched LoadTile rows");

    // I8: 1 byte per texel (intensity replicated to RGBA), LoadBlock 6 bytes/row * 3 rows, crop 2x2.
    const uint8_t i8_src[] = {
        12, 34, 99, 99, 99, 99,
        56, 78, 88, 88, 88, 88,
        90, 91, 92, 93, 94, 95,
    };
    const auto i8_extent = N64c::CropTexture({6, 3}, {2, 2}, true, true, 0);
    std::array<uint8_t, 17> i8_out{};
    i8_out.back() = 0xe9;
    N64c::DecodeI8(i8_src, N64c::TextureSourcePitch(18, 18, 6), i8_extent, i8_out.data());
    check(i8_out == std::array<uint8_t, 17>{
                        12, 12, 12, 12, 34, 34, 34, 34,
                        56, 56, 56, 56, 78, 78, 78, 78, 0xe9},
          "I8 crops cleanly and preserves pre-crop pitch");

    // TexUploadBuffer::Span grows dynamically for oversized I/IA uploads (beyond a single 4 KiB page).
    N64c::TexUploadBuffer buf;
    const uint32_t big_w = 128, big_h = 64;
    std::vector<uint8_t> big_i8(big_w * big_h, 0xab);
    uint8_t* dst = buf.Span((size_t)big_w * big_h * 4);
    N64c::DecodeI8(big_i8.data(), big_w, {big_w, big_h}, dst);
    check(buf.Size() >= (size_t)big_w * big_h * 4 &&
              dst[((size_t)big_w * big_h - 1) * 4 + 3] == 0xab,
          "TexUploadBuffer::Span grows cleanly for oversized I/IA decodes");
}

void load_tile_computes_4b_and_wide_byte_metrics()
{
    // G_IM_SIZ_4b: 64-texel-wide source image (32 bytes/row), loading 32x16 sub-tile at (16, 8).
    // RDP byte start: ((8 * 64 + 16) << 0) >> 1 = 264.
    const auto m4 = N64c::ComputeLoadTileMetrics(0, 16u << 2, 8u << 2, 47u << 2, 23u << 2, 64);
    check(m4 == N64c::LoadTileMetrics{8, 16, 32, 256, 264},
          "G_LOADTILE G_IM_SIZ_4b halves texel offsets, row width and full image stride");

    // G_IM_SIZ_4b odd tile width (13 texels -> 7 bytes) and 1x1 edge case (never zero).
    const auto m4_odd = N64c::ComputeLoadTileMetrics(0, 0, 0, 12u << 2, 7u << 2, 32);
    check(m4_odd == N64c::LoadTileMetrics{0, 7, 16, 56, 0},
          "G_LOADTILE G_IM_SIZ_4b rounds odd tile widths up to whole bytes");
    const auto m4_one = N64c::ComputeLoadTileMetrics(0, 0, 0, 0, 0, 1);
    check(m4_one == N64c::LoadTileMetrics{0, 1, 1, 1, 0},
          "G_LOADTILE G_IM_SIZ_4b 1x1 tile keeps non-zero byte stride");

    // G_IM_SIZ_8b (also used by gDPLoadTextureTile_4b with pre-halved coordinates and width).
    const auto m8 = N64c::ComputeLoadTileMetrics(1, 8u << 2, 4u << 2, 23u << 2, 11u << 2, 32);
    check(m8 == N64c::LoadTileMetrics{8, 16, 32, 128, 136},
          "G_LOADTILE G_IM_SIZ_8b keeps 1 byte per texel");

    // G_IM_SIZ_16b: 2 bytes per texel.
    const auto m16 = N64c::ComputeLoadTileMetrics(2, 4u << 2, 2u << 2, 11u << 2, 5u << 2, 16);
    check(m16 == N64c::LoadTileMetrics{8, 16, 32, 64, 72},
          "G_LOADTILE G_IM_SIZ_16b doubles texel offsets and strides");

    // G_IM_SIZ_32b: 4 bytes per texel.
    const auto m32 = N64c::ComputeLoadTileMetrics(3, 2u << 2, 1u << 2, 5u << 2, 4u << 2, 8);
    check(m32 == N64c::LoadTileMetrics{8, 16, 32, 64, 40},
          "G_LOADTILE G_IM_SIZ_32b quadruples texel offsets and strides");

    // Inverted bounds produce an empty load rather than unsigned wraparound.
    const auto inverted = N64c::ComputeLoadTileMetrics(0, 16u << 2, 0, 8u << 2, 4u << 2, 64);
    check(inverted.size_bytes == 0 && inverted.tile_line_bytes == 0,
          "G_LOADTILE inverted bounds return an empty load");
}

// Sampling one row of texels (alpha, black where transparent) the way each side does.
// RDP bilinear at s (texel i at s = i): the fraction weighs texel i + 1.
float rdp_bilinear(const std::vector<float>& t, float s)
{
    const int i = (int)std::floor(s);
    const float f = s - (float)i;
    auto at = [&](int k) { return t[(size_t)(k < 0 ? 0 : k >= (int)t.size() ? (int)t.size() - 1 : k)]; };
    return at(i) * (1.0f - f) + at(i + 1) * f;
}
// GL linear at u in texels (texel i centred at i + 0.5), clamped to the edge.
float host_linear(const std::vector<float>& t, float u) { return rdp_bilinear(t, u - 0.5f); }
float host_nearest(const std::vector<float>& t, float u) { return t[(size_t)std::floor(u)]; }

// The trial catalogue widget (WIDGET_DRAWTEXTWIDGET.c Widget_DrawImageWidget, RECT.c Rect_EmitTextureRect): the
// image drawn at its own size from s = t = 0, one texel per pixel.
void own_size_rectangle_samples_whole_texels()
{
    const int32_t widget_step = (64 << 10) / 64;
    struct Tile { int uls, ult; unsigned shifts, shiftt; };
    Tile tiles[8]{};
    const bool texel0[2]{true, false};
    const bool both[2]{true, true};
    const N64c::RectSampling widget{0, 0, 0, 0, widget_step, widget_step};
    check(N64c::RectUsesPoint(true, &widget, 0, both, tiles), "both widget tiles sample whole texels");
    check(!N64c::RectUsesPoint(false, &widget, 0, both, tiles), "average filtering stays enabled");
    check(!N64c::RectUsesPoint(true, nullptr, 0, both, tiles), "non-rectangles keep their filter");
    const N64c::RectSampling flipped{0, 0, 5 << 5, 3 << 5, -1024, 1024};
    check(flipped.WholeTexels(tiles[0]), "a flipped whole texel rectangle");
    const N64c::RectSampling half_start{0, 0, 16, 0, 1024, 1024};
    check(!half_start.WholeTexels(tiles[0]), "a half texel start is filtered");
    const N64c::RectSampling quarter_pixel{1, 0, 0, 0, 1024, 1024};
    check(!quarter_pixel.WholeTexels(tiles[0]), "a fractional pixel origin is filtered");

    tiles[1].shifts = 1;
    check(!N64c::RectUsesPoint(true, &widget, 0, both, tiles), "the second tile reduces the step to half");
    check(N64c::RectUsesPoint(true, &widget, 0, texel0, tiles), "an unused tile cannot veto point");
    tiles[1] = {1, 0, 0, 0};
    check(!N64c::RectUsesPoint(true, &widget, 0, both, tiles), "a fractional tile origin is filtered");
    const N64c::RectSampling compensated{0, 0, 16, 0, 2048, 1024};
    tiles[1].shifts = 1;
    check(compensated.WholeTexels(tiles[1]), "shift and tile origin can recover whole sampling");
    const N64c::RectSampling doubled{0, 0, 0, 0, 512, 1024};
    tiles[2].shifts = 15;
    check(N64c::RectUsesPoint(true, &doubled, 2, both, tiles), "both mip slots use the base tile");
    // The match entry transition (MENU_IMAGE.c, ONSCREEN_DRAWSCALEDMASKEDIMAGE.c) stretches each tile 9 by 4.
    const N64c::RectSampling stretched{0, 0, 0, 0, 1024 / 9, 1024 / 4};
    check(!stretched.WholeTexels(tiles[0]),
          "a stretched sprite keeps the host filter");

    // A one texel opaque line between transparent texels, drawn at 4 target pixels per native pixel.
    const std::vector<float> alpha = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
    const int k = 4, line = 2;
    float linear_alpha = 0.0f, linear_light = 0.0f, nearest_alpha = 0.0f;
    bool nearest_is_rdp = true;
    for (int x = 0; x < (int)alpha.size() * k; x++) {
        const float u = ((float)x + 0.5f) / (float)k;
        const float rdp = rdp_bilinear(alpha, (float)(x / k)); // the native pixel's own sample
        nearest_is_rdp &= host_nearest(alpha, u) == rdp;
        if (x / k == line) {
            const float a = host_linear(alpha, u);
            linear_alpha += a / (float)k;
            linear_light += a * a / (float)k; // colour (white mixed with black) times alpha
            nearest_alpha += host_nearest(alpha, u) / (float)k;
        }
    }
    check(rdp_bilinear(alpha, (float)line) == 1.0f, "the RDP draws the line at full alpha");
    check(nearest_is_rdp && nearest_alpha == 1.0f, "point sampling the rectangle shows the RDP's pixels");
    check(std::fabs(linear_alpha - 0.75f) < 1e-6f, "host bilinear leaves the line three quarters of its alpha");
    check(std::fabs(linear_light - 0.578125f) < 1e-6f, "and a little over half its light");
}
} // namespace

int main()
{
    line_zero_tile_reads_its_first_row();
    crop_preserves_source_pitch();
    texture_content_hash_detects_in_place_writes();
    indexed_rows_use_the_active_palette_format();
    intensity_importers_crop_preserve_pitch_and_grow_upload_buffer();
    load_tile_computes_4b_and_wide_byte_metrics();
    own_size_rectangle_samples_whole_texels();
    if (failures)
        return 1;
    std::puts("TMEM contract: repeated rows, source pitch, indexed palettes and rectangle sampling passed");
    return 0;
}

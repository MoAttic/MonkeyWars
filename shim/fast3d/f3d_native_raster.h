// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "f3d_native_preset21.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace N64c {
using RdpRgb = std::array<uint8_t, 3>;

struct NativeRect {
    unsigned left, top, right, bottom;
    constexpr bool operator==(const NativeRect&) const = default;
};

struct Preset21Draw {
    NativeRect rectangle; // unclipped U10.2 bounds
    NativeRect scissor;   // non-interlaced U10.2 scissor
    uintptr_t color_image;
    unsigned image_width, image_height, tile;
    int16_t s, t, ds, dt;
};

struct RdpCombinerSample {
    RdpRgb rgb;
    uint8_t alpha; // before alpha dither
};

struct RdpMemorySample {
    uint16_t rgba16;
    uint8_t hidden_coverage;

    constexpr bool FullCoverage() const { return (rgba16 & 1) && hidden_coverage == 3; }
    constexpr bool operator==(const RdpMemorySample&) const = default;
};

struct Preset21Packet {
    // The shadow owner supplies the complete, clipped span of writes. All rows have
    // the same bounds and cover every pixel with no alpha or depth rejection.
    NativeRect pixels; // half-open native pixel coordinates, row zero at the top
    bool reverse_x;
    std::span<const RdpCombinerSample> source;
    std::span<const RdpMemorySample> destination; // immutable pre-draw samples
    // Includes the inherited read for row zero and the last native read before
    // each later row. The edge walker can read beyond a row's last write.
    std::span<const RdpMemorySample> span_head_prior;
};

// Fast3D's packed form of the RDP combiner words 00511bff and 3ffdfe38.
constexpr uint64_t kPreset21Combine = 0x001ff1ffff796235ull;

// The state a task's shadow replay is asked to serve: the cartridge's words for the replay of the task and Fast3D's packed
// combiner for the draw. The requester names both, and the replay and the draw each serve exactly that state.
struct ShadowRequest {
    N64cShadowState cartridge;
    uint64_t combine;
};
inline constexpr ShadowRequest kPreset21Request{N64C_PRESET21_STATE, kPreset21Combine};

// Whether a draw is in the requested state, from Fast3D's OtherMode words and packed combiner. The low high-word
// nibble is reserved and differs between the cartridge stream and GBI.
constexpr bool Serves(const ShadowRequest& request, uint32_t mode_h, uint32_t mode_l, uint64_t combine)
{
    return (mode_h >> 4) == request.cartridge.mode_h_high && mode_l == request.cartridge.mode_l &&
           combine == request.combine;
}

constexpr RdpRgb RdpMemoryRgb(uint16_t rgba16)
{
    return {uint8_t((rgba16 >> 11) << 3), uint8_t(((rgba16 >> 6) & 31) << 3),
            uint8_t(((rgba16 >> 1) & 31) << 3)};
}

constexpr uint8_t Preset21Dither(unsigned x, unsigned y)
{
    constexpr uint8_t magic[4][4] = {{0, 6, 1, 7}, {4, 2, 5, 3}, {3, 5, 2, 4}, {7, 1, 6, 0}};
    return magic[y % 4][x % 4];
}

constexpr uint16_t BlendPreset21(unsigned x, unsigned y, RdpCombinerSample source,
                                 RdpMemorySample prior, RdpMemorySample destination)
{
    const unsigned threshold = Preset21Dither(x, y);
    const unsigned dithered_alpha = source.alpha + 7 - threshold;
    const unsigned alpha = dithered_alpha > 255 ? 255 : dithered_alpha;
    const unsigned a = alpha >> 3, b = 32 - a;
    const RdpRgb old = RdpMemoryRgb(prior.rgba16), current = RdpMemoryRgb(destination.rgba16);
    uint16_t packed = 0;
    for (unsigned channel = 0; channel < source.rgb.size(); ++channel) {
        const unsigned first = (a * source.rgb[channel] + b * old[channel]) >> 5;
        const unsigned second = alpha == 255 ? first : (a * first + b * current[channel]) >> 5;
        const unsigned rgb5 = (second >> 3) + ((second & 7) > threshold && second < 248);
        packed = (packed << 5) | rgb5;
    }
    // ZAP writes coverage 7. Bit zero is visible and the two hidden bits are 3.
    return (packed << 1) | 1;
}

constexpr unsigned Preset21PixelCount(NativeRect rect)
{
    if (rect.left >= rect.right || rect.top >= rect.bottom || rect.right > 1024 || rect.bottom > 1024)
        return 0;
    return (rect.right - rect.left) * (rect.bottom - rect.top);
}

struct Preset21NativePixel {
    unsigned x, y;
    RdpCombinerSample source;
    RdpMemorySample prior, destination;
};

// Convert native raster observations in write order into a detached packet.
// A gap or a differing read within a row means this rectangular packet cannot
// represent the draw. The backend supplies each row's actual incoming read.
class Preset21PacketStorage {
  public:
    bool Build(NativeRect bounds, bool reverse_x, std::span<const Preset21NativePixel> native, Preset21Packet& packet)
    {
        packet = {};
        const unsigned count = Preset21PixelCount(bounds);
        if (!count || native.size() != count) return false;
        const unsigned width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
        source.resize(count);
        destination.resize(count);
        heads.resize(height);
        for (unsigned row = 0; row < height; ++row) {
            const unsigned offset = row * width;
            auto prior = native[offset].prior;
            heads[row] = prior;
            for (unsigned i = 0; i < width; ++i) {
                const unsigned x = reverse_x ? width - 1 - i : i;
                const auto& pixel = native[offset + i];
                if (pixel.x != bounds.left + x || pixel.y != bounds.top + row || pixel.prior != prior ||
                    !pixel.prior.FullCoverage() || !pixel.destination.FullCoverage())
                    return false;
                source[offset + x] = pixel.source;
                destination[offset + x] = pixel.destination;
                prior = pixel.destination;
            }
        }
        packet = {bounds, reverse_x, source, destination, heads};
        return true;
    }

  private:
    std::vector<RdpCombinerSample> source;
    std::vector<RdpMemorySample> destination, heads;
};

inline bool ResolvePreset21(const Preset21Packet& packet, std::span<uint16_t> result)
{
    const auto [left, top, right, bottom] = packet.pixels;
    const unsigned count = Preset21PixelCount(packet.pixels);
    if (!count)
        return false;
    const unsigned width = right - left, height = bottom - top;
    if (packet.source.size() != count || packet.destination.size() != count ||
        packet.span_head_prior.size() != height || result.size() != count)
        return false;
    for (unsigned y = 0; y < height; ++y) {
        const unsigned row = y * width;
        auto prior = packet.span_head_prior[y];
        if (!prior.FullCoverage()) return false;
        for (unsigned i = 0; i < width; ++i) {
            const unsigned x = packet.reverse_x ? width - 1 - i : i;
            const unsigned index = row + x;
            const auto current = packet.destination[index];
            if (!current.FullCoverage()) return false;
            result[index] = BlendPreset21(left + x, top + y, packet.source[index], prior, current);
            prior = current;
        }
    }
    return true;
}

struct RasterViewport {
    int x, y, width, height;
    float left, top, right, bottom; // clipped rectangle in GL clip space
};

// A shadow owner must derive packets from the ordered native stream for this
// task. It owns TMEM, coverage and the read register across all draws. The GL
// backends consume a resolved write without treating a host pixel as RDP memory.
class Preset21RasterSource {
  public:
    virtual ~Preset21RasterSource() = default;
    virtual bool Read(const Preset21Draw& draw, Preset21Packet& packet) = 0;
};

struct Preset21RasterPass {
    ShadowRequest request;
    Preset21RasterSource& source;
    void* context;
    bool (*present)(void* context, const Preset21Packet& packet, std::span<const uint16_t> pixels,
                    const RasterViewport& viewport);
    std::vector<uint16_t> pixels;
};

inline NativeRect Preset21WriteBounds(const Preset21Draw& draw)
{
    const auto& r = draw.rectangle;
    const auto& s = draw.scissor;
    if ((r.left | r.top | r.right | r.bottom | s.left | s.top | s.right | s.bottom) & 3)
        return {}; // fractional edges require a native coverage mask
    return {std::max(r.left, s.left) / 4, std::max(r.top, s.top) / 4,
            std::min({r.right / 4, s.right / 4, draw.image_width}),
            std::min({r.bottom / 4, s.bottom / 4, draw.image_height})};
}
} // namespace N64c

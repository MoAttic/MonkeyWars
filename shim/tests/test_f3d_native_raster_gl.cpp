// SPDX-License-Identifier: GPL-3.0-or-later
#include "f3d_native_raster.h"
#include "n64c_f3d.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>

using namespace N64c;

constexpr unsigned native_width = 284, native_height = 222;
constexpr unsigned host_width = 296, host_height = 222;
constexpr unsigned draw_width = 283;
constexpr uint32_t list_address = 0x100, tex_address = 0x1000, color_address = 0x10000;

static void check(bool condition, const char* message)
{
    if (condition) return;
    std::fprintf(stderr, "%s\n", message);
    std::exit(1);
}

struct OracleDraw {
    std::vector<RdpCombinerSample> source;
    std::vector<RdpMemorySample> destination, heads;
    std::vector<uint16_t> expected;

    void Load(std::istream& input, unsigned height)
    {
        const auto word = [&] {
            const int hi = input.get(), lo = input.get();
            check(input.good(), "truncated oracle reference");
            return uint16_t((hi << 8) | lo);
        };
        source.resize(draw_width * height);
        destination.resize(source.size());
        heads.resize(height);
        expected.resize(source.size());
        for (auto& s : source) {
            for (auto& channel : s.rgb) channel = uint8_t(input.get());
            s.alpha = uint8_t(input.get());
        }
        for (auto& d : destination) d = {word(), 3};
        for (auto& h : heads) h = {word(), 3};
        for (auto& p : expected) p = word();
    }
};

class OracleSource final : public Preset21RasterSource {
  public:
    explicit OracleSource(const char* path)
    {
        std::ifstream input(path, std::ios::binary);
        check(input.good(), "cannot open poll 7850 packets");
        draws[0].Load(input, 128);
        draws[1].Load(input, 93);
        check(input.peek() == EOF, "extra oracle reference data");
    }

    bool Read(const Preset21Draw& draw, Preset21Packet& packet) override
    {
        check(calls < draws.size(), "a clipped or unrelated rectangle requested a native packet");
        const unsigned top = calls * 128;
        check(draw.rectangle == NativeRect{0, top * 4, 288 * 4, (top + 128) * 4} &&
              draw.scissor == NativeRect{0, 0, draw_width * 4, 221 * 4} && draw.image_width == native_width &&
              draw.s == 0 && draw.t == 0 && draw.ds == 0x71 && draw.dt == 0x100 && draw.tile == 0,
              "native packet request differs from the cartridge draw");
        const auto& data = draws[calls++];
        packet = {Preset21WriteBounds(draw), false, data.source, data.destination, data.heads};
        return true;
    }

    std::array<OracleDraw, 2> draws;
    unsigned calls = 0;
};

static void WriteList(std::vector<uint32_t>& ram, bool whoosh)
{
    auto out = ram.begin() + list_address / 4;
    const auto emit = [&](uint32_t first, uint32_t second) { *out++ = first; *out++ = second; };
    const auto coords = [](unsigned x, unsigned y) { return (x << 14) | (y << 2); };
    const auto rectangle = [&](unsigned x, unsigned y, unsigned right, unsigned bottom) {
        emit(0xe4000000 | coords(right, bottom), coords(x, y));
        emit(0xe1000000, 0);
        emit(0xf1000000, 0x00710100);
    };
    emit(0xed000000, coords(native_width, native_height));
    emit(0xff100000 | (native_width - 1), color_address);
    emit(0xed000000, coords(native_width, native_height));
    emit(0xef300000, 0);
    emit(0xf7000000, 0x003f003f);
    emit(0xf6000000 | coords(native_width - 1, native_height - 1), 0);
    if (whoosh) {
        emit(0xed000000, coords(draw_width, 221));
        // The two fully clipped rectangles still pass through ordinary Fast3D.
        // Provide a valid I4 row for their texture bindings.
        emit(0xfd900003, tex_address);
        emit(0xf5900000, 0x07000000);
        emit(0xf3000000, 0x07003000);
        for (unsigned tile = 0; tile < 2; ++tile) {
            emit(0xf5800200, tile << 24);
            emit(0xf2000000, (tile << 24) | coords(15, 0));
        }
        emit(0xef102c10, 0x00504240);
        emit(0xfc511bff, 0x3ffdfe38);
        rectangle(0, 0, 288, 128);
        rectangle(288, 0, 576, 128);
        rectangle(0, 128, 288, 256);
        rectangle(288, 128, 576, 256);
    }
    // Ordinary two-cycle texture rectangle with both combiner cycles outputting primitive color.
    emit(0xed000000, coords(native_width, native_height));
    emit(0xef102c10, 0);
    emit(0xfc000000, 0x000186c3);
    emit(0xfa000000, 0x20e020ff);
    rectangle(0, 221, native_width, native_height);
    emit(0xdf000000, 0);
}

static uint16_t Rgba5551(uint32_t rgba)
{
    return ((rgba >> 3 & 31) << 11) | ((rgba >> 11 & 31) << 6) | ((rgba >> 19 & 31) << 1) | (rgba >> 31);
}

int main(int argc, char** argv)
{
    if (argc != 4) return 2;
    OracleSource oracle(argv[1]);
    const int msaa = std::atoi(argv[3]);
    const N64cF3dConfig config{nullptr, argv[2], host_width, host_height, native_width, native_height, 1, 1, 0};
    const std::unique_ptr<N64cF3d, decltype(&n64c_f3d_close)> f3d(n64c_f3d_open(&config), n64c_f3d_close);
    check(bool(f3d), "cannot open offscreen Fast3D");
#if RAGE_NATIVE_SETTINGS
    if (msaa > 1) {
        check(n64c_f3d_msaa_supported(f3d.get(), msaa), "requested MSAA unavailable");
        n64c_f3d_advanced_video(f3d.get(), 0, msaa, 0);
    }
#else
    check(msaa == 1, "MSAA test needs native settings");
#endif
    std::vector<uint32_t> ram(1u << 18);
    const N64cGfxMem mem{reinterpret_cast<uint8_t*>(ram.data()), uint32_t(ram.size() * sizeof(uint32_t) - 1), 0};
    std::vector<uint32_t> baseline(host_width * host_height), actual(baseline.size());
    N64cDlStats stats{};

    WriteList(ram, false);
    check(n64c_f3d_run(f3d.get(), &mem, list_address, &stats) > 0 && !stats.bad, "baseline list failed");
    check(n64c_f3d_read(f3d.get(), color_address, baseline.data(), host_width, host_height, 0), "baseline read failed");
    check((baseline[baseline.size() - 1] & 0x00ffffff) == 0x0021e721, "ordinary two-cycle draw did not execute");

    WriteList(ram, true);
    check(n64c_f3d_run_native(f3d.get(), &mem, list_address, &stats, oracle, N64c::kPreset21Request) > 0 && !stats.bad, "native list failed");
    check(oracle.calls == 2, "expected two clipped write packets");
    check(n64c_f3d_read(f3d.get(), color_address, actual.data(), host_width, host_height, 0), "native read failed");

    unsigned compared = 0, outside = 0;
    for (unsigned y = 0; y < host_height; ++y) {
        for (unsigned x = 0; x < host_width; ++x) {
            const unsigned index = y * host_width + x;
            const unsigned native_x = (2 * x + 1) * native_width / (2 * host_width);
            if (native_x >= draw_width || y >= 221) {
                check(baseline[index] == actual[index], "write outside the guarded rectangles changed");
                ++outside;
                continue;
            }
            const uint16_t expected = oracle.draws[y / 128].expected[(y % 128) * draw_width + native_x];
            const uint16_t output = Rgba5551(actual[index]);
            if (output != expected) {
                std::fprintf(stderr, "(%u, %u) with %dx MSAA. RGB5551 %04x, expected %04x.\n", x, y, msaa, output, expected);
                return 1;
            }
            ++compared;
        }
    }
    std::printf("%s. %dx MSAA. %u projected RGB5551 pixels match the cartridge. %u outside pixels match baseline.\n",
                n64c_f3d_renderer(f3d.get()), msaa, compared, outside);
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "../fast3d/f3d_native_raster.h"
#include <cstdio>
#include <string_view>

using namespace N64c;

struct OracleWindow {
    NativeRect bounds;
    std::array<uint8_t, 15> alpha;
    std::array<uint16_t, 15> destination;
    std::array<uint16_t, 3> heads;
    std::array<uint16_t, 15> expected;
};

// CakeTaste64 match movie, USA Rev 1, poll 7850, Angrylion 9c8b9ed3 texture
// rectangle 7. These two 5 x 3 windows retain pre-draw RGBA16, each native
// span's incoming memory for the window, raw alpha and packed RDP writes.
constexpr OracleWindow flat{
    {84, 214, 89, 217},
    {111, 111, 111, 109, 107, 115, 113, 111, 109, 107, 115, 113, 111, 109, 107},
    {0x0801, 0x0801, 0x0801, 0x0801, 0x0801, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {0x0801, 1, 1},
    {0x0801, 0x0801, 0x0801, 0x0801, 0x0801, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
};

constexpr OracleWindow split{
    {106, 196, 111, 199},
    {56, 55, 53, 51, 51, 56, 55, 55, 55, 55, 60, 60, 60, 60, 60},
    {0x4983, 0x4183, 0x5207, 0x4185, 0x5a49, 0x3945, 0x3945, 0x3147, 0x3187, 0x2907,
     0x5a05, 0x51c5, 0x5a07, 0x4a07, 0x6a89},
    {0x4183, 0x3945, 0x5a05},
    {0x4983, 0x3941, 0x5207, 0x4185, 0x5209, 0x3145, 0x3945, 0x3147, 0x3187, 0x2907,
     0x5205, 0x51c5, 0x51c7, 0x49c7, 0x6249},
};

static_assert(Serves(kPreset21Request, 0x102c10, 0x00504240, kPreset21Combine));
static_assert(Serves(kPreset21Request, 0x102c1f, 0x00504240, kPreset21Combine));
static_assert(!Serves(kPreset21Request, 0x002c10, 0x00504240, kPreset21Combine));
static_assert(!Serves(kPreset21Request, 0x102c10, 0x00504200, kPreset21Combine));
static_assert(!Serves(kPreset21Request, 0x102c10, 0x00504241, kPreset21Combine));
static_assert(!Serves(kPreset21Request, 0x102c10, 0x00504240, kPreset21Combine ^ 1));

// A request serves the state it names and no other: another request arms another state, and preset 21 is not armed by it.
constexpr ShadowRequest kOther{{0x20001u, 0x00000c00u, 0x111111u, 0x222222u}, 0x00ff00ff00ff00ffull};
static_assert(Serves(kOther, 0x200010, 0x00000c00, 0x00ff00ff00ff00ffull));
static_assert(!Serves(kOther, 0x102c10, 0x00504240, kPreset21Combine));
static_assert(!Serves(kPreset21Request, 0x200010, 0x00000c00, 0x00ff00ff00ff00ffull));

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const bool flat_case = std::string_view(argv[1]) == "flat";
    if (!flat_case && std::string_view(argv[1]) != "split") return 2;
    const auto& oracle = flat_case ? flat : split;
    std::array<RdpCombinerSample, 15> source;
    std::array<RdpMemorySample, 15> destination;
    std::array<RdpMemorySample, 3> heads;
    for (unsigned i = 0; i < source.size(); ++i) {
        source[i] = {{1, 0, 0}, oracle.alpha[i]};
        destination[i] = {oracle.destination[i], 3};
    }
    for (unsigned row = 0; row < heads.size(); ++row)
        heads[row] = {oracle.heads[row], 3};

    std::array<Preset21NativePixel, 15> native;
    for (unsigned i = 0; i < native.size(); ++i) {
        const auto prior = i % 5 == 0 ? heads[i / 5] : destination[i - 1];
        native[i] = {oracle.bounds.left + i % 5, oracle.bounds.top + i / 5, source[i], prior, destination[i]};
    }
    Preset21PacketStorage storage;
    Preset21Packet packet;
    if (!storage.Build(oracle.bounds, false, native, packet)) return 1;
    std::array<uint16_t, 15> output{};
    if (!ResolvePreset21(packet, output)) return 1;
    unsigned different_inputs = 0, aliased_outputs = 0;
    for (unsigned i = 0; i < output.size(); ++i) {
        const auto current = destination[i];
        const auto prior = i % 5 == 0 ? heads[i / 5] : destination[i - 1];
        different_inputs += prior.rgba16 != current.rgba16;
        aliased_outputs += BlendPreset21(oracle.bounds.left + i % 5, oracle.bounds.top + i / 5, source[i], current,
                                        current) != oracle.expected[i];
        if (output[i] != oracle.expected[i]) {
            std::fprintf(stderr, "%s pixel %u gave %04x, expected %04x\n", argv[1], i, output[i], oracle.expected[i]);
            return 1;
        }
    }
    if (flat_case ? different_inputs != 0 || aliased_outputs != 0 : different_inputs == 0 || aliased_outputs == 0)
        return 1;

    native[1].prior.rgba16 ^= 0x800;
    if (storage.Build(oracle.bounds, false, native, packet)) return 1;
    native[1].prior = native[0].destination;
    if (!storage.Build(oracle.bounds, false, native, packet)) return 1;
    packet.span_head_prior = {};
    if (ResolvePreset21(packet, output)) return 1;
    std::printf("%s destination. %zu cartridge RGB5551 pixels. %u mismatches when both cycles use current memory.\n",
                argv[1], output.size(), aliased_outputs);
}

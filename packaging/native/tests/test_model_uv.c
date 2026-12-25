/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The texture coordinate rules of a ROM model part (packaging/native/inst_model_uv.h): the gSPTexture scale, the tile
 * sized default and its shift bytes, the s10.5 normalization, and the clamp, mirror and repeat addressing, with the
 * arena's floor, ramp and pillar quads as worked cases. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "../../../tests/test_check.h"
#include "packaging/native/inst_model_uv.h"

static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-5f;
}

/** One corner of a quad in s10.5 texels, and the glTF coordinate it must land on. */
typedef struct {
    int16_t s, t;
    float u, v;
} Corner;

/** Runs the corners of a part through the rules and checks every one. */
static void check_quad(const char *what, uint32_t flags, uint32_t scale_s, uint32_t scale_t, unsigned shift_s,
                       unsigned shift_t, uint32_t width, uint32_t height, const Corner corners[4])
{
    const uint32_t eff_s = inst_uv_scale(flags, scale_s, shift_s), eff_t = inst_uv_scale(flags, scale_t, shift_t);
    for (int k = 0; k < 4; ++k) {
        Test_Check(near(inst_uv_coord(corners[k].s, eff_s, width), corners[k].u), what);
        Test_Check(near(inst_uv_coord(corners[k].t, eff_t, height), corners[k].v), what);
    }
}

int main(void)
{
    /* The scale is the material halves when they are set, whatever the flags say. */
    Test_Check(inst_uv_scale(0, 0x8000, 5) == 0x8000, "a material scale is the scale");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0x4000, 5) == 0x4000,
               "the draw's material scale beats the tile sized default");
    Test_Check(inst_uv_scale(0, 0xFFFF, 5) == 0xFFFF, "0xFFFF stays 0xFFFF");
    /* The tile sized default is 1 << (shift + 6) with the shift of the info byte, for every legal tile size. */
    for (unsigned shift = 0; shift < 10; ++shift)
        Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, shift) == 1u << (shift + 6u), "tile sized scale per shift");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 5) == 2048u && inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 6) == 4096u,
               "a 32 texel tile scales by 2048 and a 64 texel tile by 4096");
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 10) == 0, "a shift past the u0.16 range has no scale");
    Test_Check(inst_uv_scale(0, 0, 5) == 0, "no scale and no tile size flag is a zero scale");
    Test_Check(inst_uv_scale((uint32_t)INST_UV_FLAG_CLAMP | (uint32_t)INST_UV_FLAG_MIRROR, 0, 5) == 0,
               "the addressing bits set no scale");
    /* Oversized and corrupt inputs. */
    Test_Check(inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, UINT32_MAX) == 0, "a corrupt shift has no scale");
    Test_Check(inst_uv_scale(0, 0x18000u, 5) == 0x8000u, "a material scale keeps its u0.16 bits");
    Test_Check(isfinite(inst_uv_coord(INT16_MIN, UINT32_MAX, 1)) && isfinite(inst_uv_coord(INT16_MAX, 65536u, UINT32_MAX)),
               "extreme coordinates, scales and sizes stay finite");

    /* s10.5 texels become image units: 32 raw units are one texel. */
    Test_Check(near(inst_uv_coord(32, 65536u, 32), 1.0f / 32.0f), "one texel of a 32 texel tile");
    Test_Check(near(inst_uv_coord(1024, 65536u, 32), 1.0f), "32 texels span a 32 texel tile once");
    Test_Check(near(inst_uv_coord(-1024, 65536u, 32), -1.0f), "a negative coordinate goes negative");
    Test_Check(near(inst_uv_coord(1024, 0x8000u, 16), 1.0f), "the 16 texel mask under scale 0x8000 spans one tile");
    Test_Check(near(inst_uv_coord(0, 0xFFFF, 64), 0.0f), "the tile origin is 0");
    /* A zero scale or an untextured part never leaks raw texel counts into the coordinate. */
    Test_Check(inst_uv_coord(30000, 0, 32) == 0.0f, "a zero scale maps every coordinate to texel 0");
    Test_Check(inst_uv_coord(30000, 65536u, 0) == 0.0f, "an untextured part has no coordinate");
    /* Non square tiles scale each axis alone. */
    Test_Check(near(inst_uv_coord(1024, 65536u, 64), 0.5f) && near(inst_uv_coord(1024, 65536u, 16), 2.0f),
               "the axes divide by their own size");

    /* Addressing: clamp wins, then mirror, otherwise repeat, on both axes alike. */
    uint32_t s = 0, t = 0;
    inst_uv_wrap(0, &s, &t);
    Test_Check(s == INST_GLB_REPEAT && t == INST_GLB_REPEAT, "no bit repeats");
    inst_uv_wrap(INST_UV_FLAG_CLAMP, &s, &t);
    Test_Check(s == INST_GLB_CLAMP && t == INST_GLB_CLAMP, "the clamp bit clamps both axes");
    inst_uv_wrap(INST_UV_FLAG_MIRROR, &s, &t);
    Test_Check(s == INST_GLB_MIRROR && t == INST_GLB_MIRROR, "the mirror bit mirrors both axes");
    inst_uv_wrap((uint32_t)INST_UV_FLAG_MIRROR | (uint32_t)INST_UV_FLAG_CLAMP, &s, &t);
    Test_Check(s == INST_GLB_CLAMP && t == INST_GLB_CLAMP, "clamp and mirror together clamp, the mask is 0");
    inst_uv_wrap((uint32_t)INST_UV_FLAG_TILE_SIZED | 0x2u | 0x40u, &s, &t);
    Test_Check(s == INST_GLB_REPEAT && t == INST_GLB_REPEAT, "the other flag bits leave a part repeating");

    /* The arena floor: a 32 texel tile, tile sized material. The vertices run 0 to 32767 and cover the tile once, so the
     * floor shows its tile where the coordinate is not a grey blur of a hundred repeats. */
    const Corner floor_quad[4] = {{0, 0, 0.0f, 0.0f}, {32767, 0, 32767.0f / 32768.0f, 0.0f},
                                  {32767, 32767, 32767.0f / 32768.0f, 32767.0f / 32768.0f}, {0, 32767, 0.0f, 32767.0f / 32768.0f}};
    check_quad("floor quad on a 32 texel tile", INST_UV_FLAG_TILE_SIZED, 0, 0, 5, 5, 32, 32, floor_quad);
    for (int k = 0; k < 4; ++k) {
        const float u = inst_uv_coord(floor_quad[k].s, inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 5), 32);
        Test_Check(u >= 0.0f && u < 1.0f, "a tile sized floor stays inside one tile, never a hundred repeats");
    }
    /* The same floor on a 64 texel tile covers it once too: the shift byte, not the image, picks the scale. */
    check_quad("floor quad on a 64 texel tile", INST_UV_FLAG_TILE_SIZED, 0, 0, 6, 6, 64, 64, floor_quad);
    /* A mip texture whose info byte differs from its exported size keeps the game's scale, not the image's. */
    Test_Check(near(inst_uv_coord(16384, inst_uv_scale(INST_UV_FLAG_TILE_SIZED, 0, 6), 32), 1.0f),
               "a 32 texel image under shift 6 spans two tiles over half the range, as the cartridge draws it");

    /* A ramp: a diagonal quad, s and t scaled apart. Each axis keeps its own scale, so the stripes keep their slope. */
    const Corner ramp[4] = {{0, 0, 0.0f, 0.0f}, {1024, 512, 1.0f, 0.25f}, {2048, 1024, 2.0f, 0.5f}, {1024, 512, 1.0f, 0.25f}};
    check_quad("ramp quad", 0, 0x8000, 0x4000, 5, 5, 16, 16, ramp);
    {
        const uint32_t es = inst_uv_scale(0, 0x8000, 5), et = inst_uv_scale(0, 0x4000, 5);
        const float du = inst_uv_coord(2048, es, 16) - inst_uv_coord(0, es, 16);
        const float dv = inst_uv_coord(1024, et, 16) - inst_uv_coord(0, et, 16);
        Test_Check(near(du, 4.0f * dv), "the ramp's s runs four times as fast as its t, so stripes keep their slope");
    }

    /* A pillar: tall in t. The t scale is its own, so a tall pillar repeats its tile instead of stretching one texel row. */
    const uint32_t pillar_t = inst_uv_scale(0, 0xFFFF, 5);
    Test_Check(near(inst_uv_coord(32 * 32 * 4, pillar_t, 32), 4.0f * (float)pillar_t / 65536.0f),
               "four tile heights of a pillar are four tile heights of coordinate");
    Test_Check(inst_uv_coord(32 * 32 * 4, pillar_t, 32) > 3.99f, "a pillar repeats its tile along its height");

    /* A replacement s and t (G_MWO_POINT_ST) is final s10.5: scale 0x10000, not the part's scale a second time. */
    Test_Check(near(inst_uv_coord(2048, 65536u, 32), 2.0f), "a replacement coordinate takes the tile size only");
    return 0;
}

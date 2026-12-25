/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The look of one model part (code/game/include/RENDER/GEOMETRY_PART_LOOK.H): each row gives the mix, the fill and the
 * colours the cartridge's material setup gives a part of those flags under that tint. */
#include "game/include/RENDER/GEOMETRY_PART_LOOK.H"

#include "test_check.h"

static constexpr uint32_t LIT = 0x08u, UNSHADED = PACK_PART_UNSHADED, SIGNAL = PACK_PART_SIGNAL,
                          DUO = (uint32_t)PACK_PART_DUOTONE | (uint32_t)PACK_PART_FADES;

/* prim 90, 60, 30 and env 30, 0, 0: the monochrome view turns them into blue 60 and blue 10 */
#define PRIM {90, 60, 30, 200}
#define ENV {30, 0, 0, 7}
#define FILL {10.0f, 300.0f, -5.0f, 128.0f, 64.0f}
#define FILL_ENV {10, 255, 0, 128}

static const struct {
    const char *what;
    uint32_t flags;
    bool textured;
    GeometryTint tint;
    GeometryLook want;
} rows[] = {
    {"a lit textured part shows its texel", LIT, true, {0}, {R_MIX_TEXEL_LIT, R_FILL_NONE, PRIM, {0}}},
    {"an unshaded textured part shows its texel", UNSHADED, true, {0}, {R_MIX_TEXEL, R_FILL_NONE, PRIM, {0}}},
    {"a two colour part takes both colours", DUO | UNSHADED, true, {0}, {R_MIX_DUOTONE, R_FILL_NONE, PRIM, ENV}},
    {"a shaded two colour part is lit", DUO, true, {0}, {R_MIX_DUOTONE_LIT, R_FILL_NONE, PRIM, ENV}},
    {"a two colour part takes no fill", DUO, true, {.fill = GEOMETRY_FILL_TINT, .fill_color = FILL},
     {R_MIX_DUOTONE_LIT, R_FILL_NONE, PRIM, ENV}},
    {"a part with no texture shows its colour", LIT, false, {0}, {R_MIX_FLAT_LIT, R_FILL_NONE, PRIM, {0}}},
    {"an unshaded part with no texture is flat", UNSHADED, false, {0}, {R_MIX_FLAT, R_FILL_NONE, PRIM, {0}}},
    {"a flat part takes no fill", UNSHADED, false, {.fill = GEOMETRY_FILL_FADE, .fill_color = FILL},
     {R_MIX_FLAT, R_FILL_NONE, PRIM, {0}}},
    {"a fade scales the alpha", LIT, true, {.fill = GEOMETRY_FILL_FADE, .fill_color = FILL},
     {R_MIX_TEXEL_LIT, R_FILL_FADE, PRIM, FILL_ENV}},
    {"a tint moves the colour", UNSHADED, true, {.fill = GEOMETRY_FILL_TINT, .fill_color = FILL},
     {R_MIX_TEXEL, R_FILL_TINT, PRIM, FILL_ENV}},
    {"a tint fade brings its own alpha", LIT, false, {.fill = GEOMETRY_FILL_TINT_FADE, .fill_color = FILL},
     {R_MIX_FLAT_LIT, R_FILL_TINT_FADE, {90, 60, 30, 64}, FILL_ENV}},
    {"the overrides leave a textured part alone", LIT, true,
     {.color_override = true, .color = {1, 2, 3}, .alpha_override = true, .alpha = 32},
     {R_MIX_TEXEL_LIT, R_FILL_NONE, PRIM, {0}}},
    {"the alpha override fades a part with no texture", LIT, false, {.alpha_override = true, .alpha = 32},
     {R_MIX_FLAT_LIT, R_FILL_NONE, {90, 60, 30, 32}, {0}}},
    {"the colour override paints a part with no texture", LIT, false, {.color_override = true, .color = {1, 2, 3}},
     {R_MIX_FLAT_LIT, R_FILL_NONE, {1, 2, 3, 200}, {0}}},
    {"the monochrome view turns both colours blue and drops the shade", DUO, true, {.monochrome = true},
     {R_MIX_DUOTONE, R_FILL_NONE, {0, 0, 60, 200}, {0, 0, 10, 7}}},
    {"the monochrome view shows a signal part in yellow with no texture", SIGNAL, true, {.monochrome = true},
     {R_MIX_FLAT_LIT, R_FILL_NONE, {255, 255, 0, 200}, {0}}},
    {"the monochrome view shows a signal part the game lights in red", SIGNAL | (uint32_t)PACK_PART_CPU_LIT, true,
     {.monochrome = true}, {R_MIX_FLAT, R_FILL_NONE, {255, 0, 0, 200}, {0}}},
};

int main(void)
{
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        const GeometrySurface surface = {.flags = rows[i].flags, .textured = rows[i].textured, .prim = PRIM, .env = ENV};
        GeometryLook look;
        Test_Check(Geometry_PartLook(&surface, &rows[i].tint, &look) == GEOMETRY_LOOK_DRAW &&
                       look.mix == rows[i].want.mix && look.fill == rows[i].want.fill &&
                       !memcmp(look.prim, rows[i].want.prim, 4) && !memcmp(look.env, rows[i].want.env, 4),
                   rows[i].what);
    }
    GeometryLook look;
    const GeometryTint none = {0};
    GeometrySurface gone = {.flags = PACK_PART_FADES, .textured = true, .prim = {255, 255, 255, 0}};
    Test_Check(Geometry_PartLook(&gone, &none, &look) == GEOMETRY_LOOK_SKIP, "a part that faded out is not drawn");
    gone.flags = 0;
    Test_Check(Geometry_PartLook(&gone, &none, &look) == GEOMETRY_LOOK_DRAW, "only a part that fades is ever skipped");
    static const int unknown[] = {-1, 2, 4, 5, 7};
    for (size_t i = 0; i < sizeof unknown / sizeof *unknown; ++i)
        Test_Check(Geometry_PartLook(&gone, &(GeometryTint){.fill = unknown[i]}, &look) == GEOMETRY_LOOK_REFUSED,
                   "a fill the game never sets is refused");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw state a material carries: combiner, blend, alpha compare, tile shift and fog mix. The registry keeps two
 * materials apart when any of them differs, and the validators refuse values the backends cannot draw. */
#include "renderer/r_draw.h"
#include "renderer/r_public.h"
#include "test_check.h"
#include <math.h>

int main(void) {
    R_MaterialDef base = R_MaterialDefault(R_TEXTURE_NONE);
    Test_Check(R_ValidateDrawState(&base.state), "the default state is valid");
    const R_MaterialHandle first = R_RegisterMaterial(&base);
    Test_Check(first != R_MATERIAL_NONE, "the default material registers");
    Test_Check(R_RegisterMaterial(&base) == first, "an equal definition gives the same handle");

    R_MaterialDef shifted = base;
    shifted.state.tile_shift_s = 3;
    Test_Check(R_ValidateDrawState(&shifted.state), "a tile shift of 3 is valid");
    const R_MaterialHandle shifted_handle = R_RegisterMaterial(&shifted);
    Test_Check(shifted_handle != R_MATERIAL_NONE && shifted_handle != first, "a tile shift makes another material");
    shifted.state.tile_shift_t = 12;
    Test_Check(R_ValidateDrawState(&shifted.state), "a left shift of 4 (value 12) is valid");
    shifted.state.tile_shift_t = 16;
    Test_Check(!R_ValidateDrawState(&shifted.state), "a tile shift past 15 is refused");

    for (uint32_t blend = R_BLEND_NONE; blend <= R_BLEND_SCREEN; ++blend) {
        R_MaterialDef def = base;
        def.state.blend_mode = blend;
        Test_Check(R_ValidateDrawState(&def.state), "every blend mode up to screen is valid");
    }
    R_MaterialDef bad = base;
    bad.state.blend_mode = R_BLEND_SCREEN + 1;
    Test_Check(!R_ValidateDrawState(&bad.state), "a blend mode past screen is refused");

    for (uint32_t compare = R_ALPHA_COMPARE_NONE; compare <= R_ALPHA_COMPARE_DITHER; ++compare) {
        R_MaterialDef def = base;
        def.state.alpha_compare = compare;
        Test_Check(R_ValidateDrawState(&def.state), "every alpha compare is valid");
    }
    bad = base;
    bad.state.alpha_compare = R_ALPHA_COMPARE_DITHER + 1;
    Test_Check(!R_ValidateDrawState(&bad.state), "an alpha compare past dither is refused");

    R_MaterialDef legacy = base;
    legacy.state.combiner_mode = R_COMBINER_GUEST;
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_TEXEL;
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 1)] = R_CI_ZERO;
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 2)] = R_CI_SHADE;
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 3)] = R_CI_ZERO;
    Test_Check(R_ValidateDrawState(&legacy.state), "a legacy combiner is valid");
    const R_MaterialHandle legacy_handle = R_RegisterMaterial(&legacy);
    Test_Check(legacy_handle != R_MATERIAL_NONE && legacy_handle != first, "the combiner mode makes another material");
    R_MaterialDef legacy_prim = legacy;
    legacy_prim.state.prim_color[0] = 0.5f;
    Test_Check(R_RegisterMaterial(&legacy_prim) != legacy_handle, "a primitive colour makes another material");
    R_MaterialDef legacy_sel = legacy;
    legacy_sel.state.combine[R_COMBINE_SLOT(1, 1, 3)] = R_CI_ENV_ALPHA;
    Test_Check(R_RegisterMaterial(&legacy_sel) != legacy_handle, "a selector makes another material");
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_COUNT;
    Test_Check(!R_ValidateDrawState(&legacy.state), "a selector past the inputs is refused");
    legacy.state.combine[R_COMBINE_SLOT(0, 0, 0)] = R_CI_TEXEL;
    legacy.state.env_color[2] = NAN;
    Test_Check(!R_ValidateDrawState(&legacy.state), "a non finite environment colour is refused");
    Test_Check(R_COMBINE_SLOT(1, 1, 3) == R_COMBINE_SLOTS - 1u, "the last selector is the last slot");

    R_FogState fog = {.enabled = true, .color = {0.5f, 0.5f, 0.5f, 1.0f}, .near_plane = 0.1f, .far_plane = 0.9f};
    for (uint32_t mix = R_FOG_MIX_COLOR; mix <= R_FOG_MIX_ALPHA; ++mix) {
        fog.mix = mix;
        Test_Check(R_ValidateFog(&fog), "every fog mix is valid");
    }
    fog.mix = R_FOG_MIX_ALPHA + 1;
    Test_Check(!R_ValidateFog(&fog), "a fog mix past alpha is refused");
    R_RegistryClear();
    return 0;
}

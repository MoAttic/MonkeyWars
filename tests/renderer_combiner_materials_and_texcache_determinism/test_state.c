/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Combiner and render state: material alpha modes, every mux selector in every slot, cycle modes,
 * blend, cull, alpha compare, fog levels and their edges, and per draw colour overrides. */
#include "renderer/r_draw.h"
#include "test_check.h"
#include <math.h>
#include <string.h>

static void test_alpha_modes(void) {
    R_Material material = {.texture_index = 3,
                           .wrap_u = R_WRAP_CLAMP,
                           .wrap_v = R_WRAP_MIRROR,
                           .filter = R_FILTER_LINEAR,
                           .alpha_cutoff = 0.5f};
    R_DrawState state = R_DrawStateFromMaterial(&material);
    Test_Check(state.combiner_mode == R_COMBINER_MODULATE && state.blend_mode == R_BLEND_NONE &&
                   state.depth_write && state.alpha_compare == R_ALPHA_COMPARE_NONE,
               "opaque writes depth and compares no alpha");
    Test_Check(state.sampler.wrap_u == R_WRAP_CLAMP && state.sampler.wrap_v == R_WRAP_MIRROR &&
                   state.sampler.filter == R_FILTER_LINEAR && state.alpha_cutoff == 0.5f,
               "the sampler and cutoff follow the material");
    material.alpha_mode = R_ALPHA_MASK;
    state = R_DrawStateFromMaterial(&material);
    Test_Check(state.alpha_compare == R_ALPHA_COMPARE_THRESHOLD && state.depth_write &&
                   state.blend_mode == R_BLEND_NONE,
               "mask compares against the cutoff");
    material.alpha_mode = R_ALPHA_BLEND;
    state = R_DrawStateFromMaterial(&material);
    Test_Check(state.blend_mode == R_BLEND_ALPHA && !state.depth_write && state.depth_test,
               "blend tests depth without writing it");
    material.texture_index = R_TEXTURE_NONE;
    Test_Check(R_DrawStateFromMaterial(&material).combiner_mode == R_COMBINER_UNTEXTURED,
               "no texture is untextured");
    state = R_DrawStateFromMaterial(NULL);
    Test_Check(R_ValidateDrawState(&state) && state.combiner_mode == R_COMBINER_MODULATE,
               "no material answers the default state");
    Test_Check(!R_ValidateDrawState(NULL), "no state is refused");
}

static void test_mux_selectors(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.combiner_mode = R_COMBINER_GUEST;
    R_MaterialHandle handles[R_COMBINE_SLOTS][R_CI_COUNT];
    for (uint32_t two = 0; two < 2; ++two) {
        def.state.two_cycle = two != 0;
        for (uint32_t slot = 0; slot < R_COMBINE_SLOTS; ++slot) {
            for (uint32_t input = 0; input < R_CI_COUNT; ++input) {
                R_MaterialSpec one = def;
                one.state.combine[slot] = input;
                Test_Check(R_ValidateDrawState(&one.state), "every input is valid in every slot");
                const R_MaterialHandle handle = R_RegisterMaterial(&one);
                Test_Check(handle != R_MATERIAL_NONE && R_RegisterMaterial(&one) == handle,
                           "a selector registers once");
                R_MaterialSpec back;
                Test_Check(R_MaterialFromHandle(handle, &back) &&
                               back.state.combine[slot] == input &&
                               back.state.two_cycle == (two != 0),
                           "the selectors and cycle mode are kept");
                handles[slot][input] = handle;
                /* Input 0 in any slot is the same all zero combine. */
                Test_Check(input != 0 || handle == handles[0][0] || slot == 0,
                           "an all zero combine is one material");
                for (uint32_t other = 0; other < input; ++other)
                    Test_Check(handles[slot][other] != handle, "inputs give distinct keys");
            }
            R_MaterialSpec bad = def;
            bad.state.combine[slot] = R_CI_COUNT;
            Test_Check(!R_ValidateDrawState(&bad.state) &&
                           R_RegisterMaterial(&bad) == R_MATERIAL_NONE,
                       "an input past the last is refused");
            bad.state.combine[slot] = UINT32_MAX;
            Test_Check(!R_ValidateDrawState(&bad.state), "the largest selector is refused");
        }
        /* One shared all zero combine and 11 more inputs in each of 16 slots, per cycle mode. */
        Test_Check(R_RegistryMaterialCount() == (size_t)(two + 1u) * (1u + R_COMBINE_SLOTS * 11u),
                   "the material count is exact");
    }
    R_RegistryClear();
}

static void test_enum_edges(void) {
    const R_DrawState base = R_DrawStateFromMaterial(NULL);
    for (uint32_t blend = 0; blend <= R_BLEND_SCREEN + 1u; ++blend) {
        R_DrawState state = base;
        state.blend_mode = blend;
        Test_Check(R_ValidateDrawState(&state) == (blend <= R_BLEND_SCREEN), "blend range");
    }
    for (uint32_t value = 0; value < 18; ++value) {
        R_DrawState cull = base, compare = base, combiner = base, shift = base, wrap = base,
                    filter = base;
        cull.cull_mode = value;
        compare.alpha_compare = value;
        combiner.combiner_mode = value;
        shift.tile_shift_s = shift.tile_shift_t = value;
        wrap.sampler.wrap_v = value;
        filter.sampler.filter = value;
        Test_Check(R_ValidateDrawState(&cull) == (value <= R_CULL_BACK), "cull range");
        Test_Check(R_ValidateDrawState(&compare) == (value <= R_ALPHA_COMPARE_DITHER),
                   "alpha compare range");
        Test_Check(R_ValidateDrawState(&combiner) == (value <= R_COMBINER_GUEST), "combiner range");
        Test_Check(R_ValidateDrawState(&shift) == (value <= 15), "tile shift range");
        Test_Check(R_ValidateDrawState(&wrap) == (value <= R_WRAP_MIRROR), "wrap range");
        Test_Check(R_ValidateDrawState(&filter) == (value <= R_FILTER_LINEAR), "filter range");
    }
    static const float unit_good[] = {0.0f, -0.0f, 1e-45f, 1.0f};
    static const float unit_bad[] = {-1e-45f, 1.0000002f, INFINITY, -INFINITY, NAN};
    for (size_t i = 0; i < sizeof unit_good / sizeof unit_good[0]; ++i) {
        R_DrawState state = base;
        state.alpha_cutoff = state.tint_amount = state.glyph_shadow_strength = unit_good[i];
        Test_Check(R_ValidateDrawState(&state), "unit values are valid");
    }
    for (size_t i = 0; i < sizeof unit_bad / sizeof unit_bad[0]; ++i) {
        R_DrawState cutoff = base, tint = base, glyph = base;
        cutoff.alpha_cutoff = tint.tint_amount = glyph.glyph_shadow_strength = unit_bad[i];
        Test_Check(!R_ValidateDrawState(&cutoff) && !R_ValidateDrawState(&tint) &&
                       !R_ValidateDrawState(&glyph),
                   "values outside 0 to 1 are refused");
    }
    R_DrawState state = base;
    state.prim_color[3] = NAN;
    Test_Check(!R_ValidateDrawState(&state), "a primitive colour must be finite");
    state = base;
    state.env_color[0] = INFINITY;
    Test_Check(!R_ValidateDrawState(&state), "an environment colour must be finite");
    state = base;
    state.tint_color[2] = -INFINITY;
    Test_Check(!R_ValidateDrawState(&state), "a tint colour must be finite");
}

static R_FogState linear_fog(void) {
    return (R_FogState){.enabled = true,
                        .color = {0.25f, 0.5f, 0.75f, 1.0f},
                        .near_plane = 0.25f,
                        .far_plane = 0.75f,
                        .mix = R_FOG_MIX_TO_BLACK};
}

static void test_fog(void) {
    Test_Check(!R_FogSetLevel(-1) && !R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC + 1) &&
                   R_FogGetLevel() == R_FOG_LEVEL_OFF,
               "a level out of range is refused and the level starts off");
    for (int level = R_FOG_LEVEL_OFF; level <= R_FOG_LEVEL_VOLUMETRIC; ++level) {
        Test_Check(R_FogSetLevel(level) && R_FogGetLevel() == level, "the level is stored");
        for (uint32_t mode = R_FOG_LINEAR_DEPTH; mode <= R_FOG_VOLUMETRIC; ++mode) {
            for (int enabled = 0; enabled < 2; ++enabled) {
                R_FogState fog = linear_fog();
                fog.mode = mode;
                fog.enabled = enabled != 0;
                const R_FogState got = R_FogResolve(&fog);
                const bool drawn = enabled && level != R_FOG_LEVEL_OFF &&
                                   !(level == R_FOG_LEVEL_LINEAR && mode == R_FOG_VOLUMETRIC);
                const bool turned =
                    drawn && level == R_FOG_LEVEL_VOLUMETRIC && mode == R_FOG_LINEAR_DEPTH;
                Test_Check(got.enabled == drawn && got.mode == (turned ? R_FOG_VOLUMETRIC : mode) &&
                               got.mix == fog.mix && got.color[0] == fog.color[0] &&
                               got.color[1] == fog.color[1] && got.color[2] == fog.color[2] &&
                               got.color[3] == fog.color[3],
                           "the level decides whether and how fog draws");
                Test_Check(turned ? got.near_plane == 450e-6f && got.far_plane == 1500e-6f
                                  : got.near_plane == 0.25f && got.far_plane == 0.75f,
                           "only converted fog takes the volumetric density");
                Test_Check(R_ValidateFog(&got), "a resolved fog is valid");
            }
        }
    }
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "restore the level");

    R_FogState fog = linear_fog();
    fog.far_plane = fog.near_plane;
    Test_Check(!R_ValidateFog(&fog), "an empty linear range is refused");
    fog.mode = R_FOG_VOLUMETRIC;
    Test_Check(R_ValidateFog(&fog), "volumetric density and falloff need no order");
    fog.near_plane = -1e-45f;
    Test_Check(!R_ValidateFog(&fog), "a negative density is refused");
    fog = linear_fog();
    fog.color[1] = 1.0000002f;
    Test_Check(!R_ValidateFog(&fog), "a colour past one is refused");
    fog.color[1] = NAN;
    Test_Check(!R_ValidateFog(&fog), "a colour must be finite");
    fog.enabled = false;
    Test_Check(R_ValidateFog(&fog), "a disabled fog reads no colour");
    fog.mode = R_FOG_VOLUMETRIC + 1;
    Test_Check(!R_ValidateFog(&fog), "a bad mode is refused even disabled");
    fog = (R_FogState){.mix = R_FOG_MIX_ALPHA + 1};
    Test_Check(!R_ValidateFog(&fog) && !R_ValidateFog(NULL), "a bad mix or no fog is refused");
}

static void test_override_colors(void) {
    R_RegistryClear();
    R_MaterialSpec def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = def.state.depth_write = false;
    def.state.prim_color[0] = 0.25f;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    const R_DrawQuad quad = {.width = 8, .height = 8, .color = {1, 1, 1, 1}};
    R_Draw *plain = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, NULL);
    R_Draw *tinted = R_DrawFromQuads(&quad, 1, material, 320.0f, 240.0f, NULL);
    Test_Check(plain && tinted, "draws");
    tinted->override_colors = true;
    tinted->prim_color[0] = 0.75f;
    tinted->env_color[1] = 0.5f;
    tinted->tint_color[2] = 1.0f;
    tinted->tint_amount = 0.5f;
    const R_Draw *draws[3] = {plain, tinted, plain};
    R_CommandList list = {0};
    R_Build build = {0};
    Test_Check(R_BuildPasses(&list, &build, draws, 3, 640, 480, NULL, R_TEXFILTER_POINT) &&
                   R_Validate(&list),
               "the draws build");
    Test_Check(list.pass_count == 1 && list.passes[0].mesh.batch_count == 3 &&
                   list.passes[0].texture_filter == R_TEXFILTER_POINT,
               "an override starts its own batch and the order stays");
    const R_DrawState *states = list.passes[0].draw_states;
    Test_Check(states[0].prim_color[0] == 0.25f && states[1].prim_color[0] == 0.75f &&
                   states[1].env_color[1] == 0.5f && states[1].tint_amount == 0.5f &&
                   states[2].prim_color[0] == 0.25f && states[2].tint_amount == 0.0f,
               "the override reaches its own draw only");
    Test_Check(R_RegistryMaterialCount() == 1, "an override registers no material");
    tinted->tint_amount = 2.0f;
    Test_Check(!R_ValidateDraw(tinted), "an override amount past one is refused");
    tinted->tint_amount = 0.5f;
    tinted->env_color[3] = NAN;
    Test_Check(!R_ValidateDraw(tinted), "an override colour must be finite");
    R_Free(&list);
    Test_Check(!R_BuildPasses(&list, &build, draws, 3, 640, 480, NULL, R_TEXFILTER_POINT) &&
                   list.pass_count == 0,
               "one invalid draw refuses the whole build");
    Test_Check(!R_BuildPasses(&list, &build, draws, 1, 0, 480, NULL, R_TEXFILTER_HARDWARE) &&
                   !R_BuildPasses(&list, &build, draws, 1, 640, 0, NULL, R_TEXFILTER_HARDWARE) &&
                   !R_BuildPasses(&list, &build, draws, 1, 640, 480, NULL, R_TEXFILTER_POINT + 1u),
               "a zero target or a bad filter is refused");
    R_Free(&list);
    R_BuildRelease(&build);
    R_DrawFree(plain);
    R_DrawFree(tinted);
    R_RegistryClear();
}

int main(void) {
    test_alpha_modes();
    test_mux_selectors();
    test_enum_edges();
    test_fog();
    test_override_colors();
    return 0;
}

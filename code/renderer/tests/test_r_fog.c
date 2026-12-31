/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the fog level: it starts Off, each level resolves a submitted fog as it should, a level outside the three is
 * refused, resolving never changes the fog colour and mix, and both lighting modes give the devices the fog of the level
 * on screen for each of the three levels. */
#include "renderer/r_public.h"
#include "renderer/r_rig.h"
#include "sys/sys_gpu_light.h"

#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

static R_FogState cartridge_fog(void)
{
    return (R_FogState){.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .color = {0.1f, 0.2f, 0.4f, 1.0f},
                        .near_plane = 0.5f, .far_plane = 1.0f, .mix = R_FOG_MIX_TO_BLACK};
}

static void test_starts_off(void)
{
    CHECK(R_FogGetLevel() == R_FOG_LEVEL_OFF);
    const R_FogState submitted = cartridge_fog();
    const R_FogState resolved = R_FogResolve(&submitted);
    CHECK(!resolved.enabled);
    CHECK(R_ValidateFog(&resolved));
}

static void test_levels(void)
{
    const R_FogState submitted = cartridge_fog();

    CHECK(R_FogSetLevel(R_FOG_LEVEL_LINEAR) && R_FogGetLevel() == R_FOG_LEVEL_LINEAR);
    R_FogState on = R_FogResolve(&submitted);
    CHECK(on.enabled && on.mode == R_FOG_LINEAR_DEPTH && on.near_plane == 0.5f && on.far_plane == 1.0f);
    CHECK(R_ValidateFog(&on));

    CHECK(R_FogSetLevel(R_FOG_LEVEL_ENHANCED) && R_FogGetLevel() == R_FOG_LEVEL_ENHANCED);
    R_FogState smooth = R_FogResolve(&submitted);
    CHECK(smooth.enabled && smooth.mode == R_FOG_ENHANCED && smooth.near_plane == 0.5f && smooth.far_plane == 1.0f);
    CHECK(smooth.color[0] == submitted.color[0] && smooth.color[1] == submitted.color[1] &&
          smooth.color[2] == submitted.color[2] && smooth.mix == submitted.mix);
    CHECK(R_ValidateFog(&smooth));

    CHECK(R_FogSetLevel(R_FOG_LEVEL_OFF));
    R_FogState off = R_FogResolve(&submitted);
    CHECK(!off.enabled);
    CHECK(off.color[2] == submitted.color[2] && off.mix == submitted.mix);

    /* A draw that submitted no fog stays without fog at every level. */
    const R_FogState none = {0};
    for (int level = R_FOG_LEVEL_OFF; level <= R_FOG_LEVEL_ENHANCED; ++level) {
        CHECK(R_FogSetLevel(level));
        CHECK(!R_FogResolve(&none).enabled);
    }
}

static void test_refuses_other_levels(void)
{
    CHECK(R_FogSetLevel(R_FOG_LEVEL_LINEAR));
    CHECK(!R_FogSetLevel(-1));
    CHECK(!R_FogSetLevel(R_FOG_LEVEL_ENHANCED + 1));
    CHECK(R_FogGetLevel() == R_FOG_LEVEL_LINEAR);
    R_FogSetLevel(R_FOG_LEVEL_OFF);
}

typedef struct Fog {
    float near_at, far_at, color[3], mode;
} Fog;

/* What a device uploads for a pass that submitted the cartridge fog: rig is Dynamic lighting, else Authentic. */
static Fog uploaded(bool rig, const R_LightSet *set) {
    const R_FogState submitted = cartridge_fog();
    const R_Pass pass = {.fog = R_FogResolve(&submitted), .lit = true, .rig = rig};
    float out[SYS_MATERIAL_FLOATS] = {0};
    Sys_GpuFogUniforms(out, &pass, set);
    return (Fog){out[2], out[3], {out[4], out[5], out[6]}, out[7]};
}

static void test_both_lightings_follow_the_level(void)
{
    static const R_Rig levels[] = {{.fog_color = {0.5f, 0.6f, 0.7f}, .fog_near = 500, .fog_far = 3000},
                                   {.fog_color = {0.9f, 0.3f, 0.1f}, .fog_near = 1950, .fog_far = 9850}};
    const R_FogState cartridge = cartridge_fog();
    for (size_t i = 0; i < sizeof levels / sizeof *levels; ++i) {
        const R_Rig *level = &levels[i];
        R_RigSet(level);
        const R_LightSet set = {.rig_fog_color = {level->fog_color[0], level->fog_color[1], level->fog_color[2]},
                                .rig_fog_near = level->fog_near,
                                .rig_fog_far = level->fog_far};

        CHECK(R_FogSetLevel(R_FOG_LEVEL_OFF));
        CHECK(uploaded(false, &set).mode == 0.0f);
        CHECK(uploaded(true, &set).mode == 0.0f);

        CHECK(R_FogSetLevel(R_FOG_LEVEL_LINEAR));
        const Fog authentic = uploaded(false, &set), dynamic = uploaded(true, &set);
        CHECK(authentic.mode == 1.0f && authentic.near_at == cartridge.near_plane && authentic.far_at == cartridge.far_plane);
        CHECK(authentic.color[2] == cartridge.color[2]);
        CHECK(dynamic.mode == 4.0f && dynamic.near_at == level->fog_near && dynamic.far_at == level->fog_far);
        CHECK(dynamic.color[0] == level->fog_color[0] && dynamic.color[2] == level->fog_color[2]);

        CHECK(R_FogSetLevel(R_FOG_LEVEL_ENHANCED));
        const Fog auth_enh = uploaded(false, &set), dyn_enh = uploaded(true, &set);
        CHECK(auth_enh.mode == 5.0f && auth_enh.near_at == cartridge.near_plane && auth_enh.far_at == cartridge.far_plane);
        CHECK(auth_enh.color[2] == cartridge.color[2]);
        CHECK(dyn_enh.mode == 3.0f && dyn_enh.near_at == level->fog_near && dyn_enh.far_at == level->fog_far);
        CHECK(dyn_enh.color[0] == level->fog_color[0] && dyn_enh.color[2] == level->fog_color[2]);
    }

    /* A level without an atmosphere has no fog under its rig. */
    const R_LightSet bare = {0};
    R_RigClear();
    for (int level = R_FOG_LEVEL_OFF; level <= R_FOG_LEVEL_ENHANCED; ++level) {
        CHECK(R_FogSetLevel(level));
        CHECK(uploaded(true, &bare).mode == 0.0f);
    }
    R_FogSetLevel(R_FOG_LEVEL_OFF);
}

int main(void)
{
    test_starts_off();
    test_levels();
    test_refuses_other_levels();
    test_both_lightings_follow_the_level();
    if (failures) {
        (void)fprintf(stderr, "test_r_fog: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_r_fog: PASS\n");
    return 0;
}

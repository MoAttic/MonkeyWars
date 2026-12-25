/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the fog level: it starts Off, each level resolves a submitted fog as it should, a level outside the three is
 * refused, and the fog colour and mix, which carry the screen and underwater tints, are never changed. */
#include "renderer/r_public.h"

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

    CHECK(R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC) && R_FogGetLevel() == R_FOG_LEVEL_VOLUMETRIC);
    R_FogState smooth = R_FogResolve(&submitted);
    CHECK(smooth.enabled && smooth.mode == R_FOG_VOLUMETRIC && smooth.near_plane > 0.0f && smooth.far_plane > 0.0f);
    CHECK(smooth.color[0] == submitted.color[0] && smooth.color[1] == submitted.color[1] &&
          smooth.color[2] == submitted.color[2] && smooth.mix == submitted.mix);
    CHECK(R_ValidateFog(&smooth));

    CHECK(R_FogSetLevel(R_FOG_LEVEL_OFF));
    R_FogState off = R_FogResolve(&submitted);
    CHECK(!off.enabled);
    CHECK(off.color[2] == submitted.color[2] && off.mix == submitted.mix);

    /* A draw that submitted no fog stays without fog at every level. */
    const R_FogState none = {0};
    for (int level = R_FOG_LEVEL_OFF; level <= R_FOG_LEVEL_VOLUMETRIC; ++level) {
        CHECK(R_FogSetLevel(level));
        CHECK(!R_FogResolve(&none).enabled);
    }
}

static void test_refuses_other_levels(void)
{
    CHECK(R_FogSetLevel(R_FOG_LEVEL_LINEAR));
    CHECK(!R_FogSetLevel(-1));
    CHECK(!R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC + 1));
    CHECK(R_FogGetLevel() == R_FOG_LEVEL_LINEAR);
    R_FogSetLevel(R_FOG_LEVEL_OFF);
}

int main(void)
{
    test_starts_off();
    test_levels();
    test_refuses_other_levels();
    if (failures) {
        (void)fprintf(stderr, "test_r_fog: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_r_fog: PASS\n");
    return 0;
}

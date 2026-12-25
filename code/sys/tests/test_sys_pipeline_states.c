/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prewarm states, the sampler slots and the seal's copy region (sys/sys_pipeline_states.h), each branch. */
#include "renderer/r_public.h"
#include "sys/sys_pipeline_states.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static bool has_state(uint32_t combiner, bool test, bool write, uint32_t blend) {
    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState s;
        if (sys_pipeline_state(i, &s) && s.combiner == combiner && s.depth_test == test && s.depth_write == write &&
            s.cull == R_CULL_NONE && s.blend == blend)
            return true;
    }
    return false;
}

static bool region_is(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t w, uint32_t h, SysCopyRegion want) {
    SysCopyRegion got;
    return sys_seal_copy_region(x0, y0, x1, y1, w, h, &got) && got.x == want.x && got.y == want.y &&
           got.width == want.width && got.height == want.height;
}

int main(void) {
    _Static_assert(SYS_PIPELINE_CULL_MODES == R_CULL_BACK + 1, "every cull mode has a row");
    _Static_assert(SYS_PIPELINE_BLEND_MODES == R_BLEND_SCREEN + 1, "every blend mode has a row");

    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState a;
        check(sys_pipeline_state(i, &a), "an index inside the table has a state");
        check(a.combiner <= R_COMBINER_GUEST && a.cull <= R_CULL_BACK && a.blend <= R_BLEND_SCREEN,
              "a state is made of valid modes");
        check(a.depth_test || !a.depth_write, "no state writes depth without testing it");
        for (uint32_t j = 0; j < i; ++j) {
            SysPipelineState b;
            check(sys_pipeline_state(j, &b) && (a.combiner != b.combiner || a.depth_test != b.depth_test ||
                                                a.depth_write != b.depth_write || a.cull != b.cull || a.blend != b.blend),
                  "no state is built twice");
        }
    }
    check(has_state(R_COMBINER_GUEST, true, true, R_BLEND_NONE), "opaque combiner program world draws are built");
    check(has_state(R_COMBINER_GUEST, true, false, R_BLEND_ALPHA), "blended combiner program world draws are built");
    check(has_state(R_COMBINER_MODULATE, true, true, R_BLEND_NONE), "opaque modulate draws are built");
    check(has_state(R_COMBINER_MODULATE, true, false, R_BLEND_ALPHA), "blended modulate draws are built");
    check(has_state(R_COMBINER_MODULATE, false, false, R_BLEND_ALPHA), "HUD images are built");
    check(has_state(R_COMBINER_GLYPH, false, false, R_BLEND_PREMULTIPLIED), "glyphs are built");
    check(has_state(R_COMBINER_MODULATE, false, false, R_BLEND_NONE), "the loading bar is built");

    SysPipelineState state = {.combiner = 9, .cull = 9, .blend = 9};
    check(!sys_pipeline_state(SYS_PIPELINE_STATES, &state) && state.combiner == 9 && state.blend == 9,
          "an index past the table has no state");
    check(!sys_pipeline_state(UINT32_MAX, &state), "the largest index has no state");

    uint32_t seen = 0;
    for (uint32_t u = 0; u <= R_WRAP_MIRROR; ++u)
        for (uint32_t v = 0; v <= R_WRAP_MIRROR; ++v)
            for (uint32_t filter = 0; filter <= R_FILTER_LINEAR; ++filter) {
                const uint32_t slot = sys_sampler_slot(u, v, filter);
                check(slot < SYS_PIPELINE_SAMPLERS && !(seen & (1u << slot)), "each sampler has a slot of its own");
                seen |= 1u << slot;
            }
    check(seen == (1u << (uint32_t)SYS_PIPELINE_SAMPLERS) - 1u, "the slots have no gap");

    /* four players on a 20000 by 10984 target: each run copies its own panel and the seal's reach, not the whole target */
    check(region_is(0, 0, 10000, 5492, 20000, 10984, (SysCopyRegion){0, 0, 10002, 5494}), "the top left panel");
    check(region_is(10000, 5492, 20000, 10984, 20000, 10984, (SysCopyRegion){9998, 5490, 10002, 5494}),
          "the bottom right panel");
    check(region_is(0, 0, 1337, 777, 1337, 777, (SysCopyRegion){0, 0, 1337, 777}), "a whole target run is the target");
    check(region_is(100, 200, 101, 201, 419, 1999, (SysCopyRegion){98, 198, 5, 5}), "one pixel and its reach");
    check(region_is(INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX, 419, 1999, (SysCopyRegion){0, 0, 419, 1999}),
          "edges at the integer limits are cut to the target");
    SysCopyRegion region = {7, 7, 7, 7};
    check(!sys_seal_copy_region(500, 0, 600, 10, 419, 1999, &region) && region.x == 7, "a run right of the target");
    check(!sys_seal_copy_region(0, 3000, 10, 3010, 419, 1999, &region), "a run below the target");
    check(!sys_seal_copy_region(0, 0, 10, 10, 0, 0, &region), "an empty target");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_pipeline_states: ok");
    return EXIT_SUCCESS;
}

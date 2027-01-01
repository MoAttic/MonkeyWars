/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prewarm states and the sampler slots (sys/sys_pipeline_states.h), each branch. */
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

/* Whether one of the first `count` states is this one. */
static bool among(uint32_t count, uint32_t combiner, bool test, bool write, uint32_t cull, uint32_t blend, bool lit) {
    for (uint32_t i = 0; i < count; ++i) {
        SysPipelineState s;
        if (sys_pipeline_state(i, &s) && s.combiner == combiner && s.depth_test == test && s.depth_write == write &&
            s.cull == cull && s.blend == blend && s.lit == lit)
            return true;
    }
    return false;
}

static bool has_state(uint32_t combiner, bool test, bool write, uint32_t cull, uint32_t blend, bool lit) {
    return among(SYS_PIPELINE_STATES, combiner, test, write, cull, blend, lit);
}

/* What the log of a match on a 256 MiB board named as made in play, each of which stopped it past the hang limit. */
static void test_match_states(void) {
    enum { FIRST = SYS_PIPELINE_STATES_FIRST };
    check(among(FIRST, R_COMBINER_GUEST, true, true, R_CULL_BACK, R_BLEND_NONE, true),
          "every start builds lit walls of a program");
    check(among(FIRST, R_COMBINER_MODULATE, true, true, R_CULL_BACK, R_BLEND_NONE, true),
          "every start builds the lit level");
    check(among(FIRST, R_COMBINER_GUEST, false, false, R_CULL_NONE, R_BLEND_ALPHA, false),
          "every start builds mixed pictures");
    bool filtered = false, by_point = false;
    for (uint32_t i = 0; i < FIRST; ++i) {
        SysPipelineState s = {0};
        check(sys_pipeline_state(i, &s), "a first state is in the table");
        const bool flat = !s.depth_test && s.blend == R_BLEND_ALPHA;
        const bool picture = flat && s.combiner == R_COMBINER_MODULATE;
        filtered = filtered || (picture && s.filtered);
        by_point = by_point || (picture && !s.filtered);
        check(!s.depth_test || s.filtered, "the world asks for the filter of the player");
    }
    check(filtered && by_point, "every start builds pictures with the filter of the player and by point");
}

int main(void) {
    test_match_states();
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
                                                a.depth_write != b.depth_write || a.cull != b.cull || a.blend != b.blend ||
                                                a.lit != b.lit || a.filtered != b.filtered),
                  "no state is built twice");
        }
    }
    for (int lit = 0; lit <= 1; ++lit) {
        check(has_state(R_COMBINER_GUEST, true, true, R_CULL_NONE, R_BLEND_NONE, lit), "opaque combiner program world draws are built");
        check(has_state(R_COMBINER_GUEST, true, false, R_CULL_NONE, R_BLEND_ALPHA, lit), "blended combiner program world draws are built");
    }
    check(has_state(R_COMBINER_MODULATE, true, true, R_CULL_NONE, R_BLEND_NONE, false), "opaque modulate draws are built");
    check(has_state(R_COMBINER_MODULATE, true, false, R_CULL_NONE, R_BLEND_ALPHA, false), "blended modulate draws are built");
    check(has_state(R_COMBINER_MODULATE, false, false, R_CULL_NONE, R_BLEND_ALPHA, false), "HUD images are built");
    check(has_state(R_COMBINER_GLYPH, false, false, R_CULL_NONE, R_BLEND_PREMULTIPLIED, false), "glyphs are built");
    check(has_state(R_COMBINER_MODULATE, false, false, R_CULL_NONE, R_BLEND_NONE, false), "the loading bar is built");
    check(has_state(R_COMBINER_MODULATE, true, true, R_CULL_BACK, R_BLEND_NONE, true), "the lit level is built");
    check(has_state(R_COMBINER_GUEST, true, false, R_CULL_NONE, R_BLEND_ADDITIVE, false), "the additive effects are built");
    /* What the previews of character select and of the arena page draw with, each of which stopped a picture before. */
    check(has_state(R_COMBINER_MODULATE, true, true, R_CULL_NONE, R_BLEND_NONE, true), "the lit fighters are built");
    check(has_state(R_COMBINER_MODULATE, true, false, R_CULL_BACK, R_BLEND_ALPHA, true), "their blended parts are built");
    check(has_state(R_COMBINER_GUEST, true, true, R_CULL_BACK, R_BLEND_NONE, true), "the lit walls of a program are built");
    check(has_state(R_COMBINER_GUEST, true, false, R_CULL_BACK, R_BLEND_ALPHA, true), "their blended parts are built");
    check(has_state(R_COMBINER_MODULATE, true, true, R_CULL_BACK, R_BLEND_NONE, false), "the level without lights is built");

    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i)
        check(sys_pipeline_state_name(i) && sys_pipeline_state_name(i)[0], "every state has a name to show");
    check(!sys_pipeline_state_name(SYS_PIPELINE_STATES), "an index past the table has no name");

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

    if (failures)
        return EXIT_FAILURE;
    puts("sys_pipeline_states: ok");
    return EXIT_SUCCESS;
}

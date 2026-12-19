/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prewarm's table of pipeline states (sys/sys_pipeline_states.h) covers the whole valid state space exactly once, in a
 * fixed order, and its counts are the renderer's. */
#include "renderer/r_public.h"
#include "sys/sys_pipeline_states.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    /* The table's axes are the renderer's enums: a mode added there without a row here fails the build of this test. */
    _Static_assert(SYS_PIPELINE_CULL_MODES == R_CULL_BACK + 1, "every cull mode has a row");
    _Static_assert(SYS_PIPELINE_BLEND_MODES == R_BLEND_SCREEN + 1, "every blend mode has a row");
    _Static_assert(SYS_PIPELINE_DEPTH_MODES == 4, "depth test and depth write are two bits");
    _Static_assert(SYS_PIPELINE_STATES == 84, "4 depth modes by 3 cull modes by 7 blend modes");

    /* every combination of the valid values is in the table exactly once */
    unsigned seen[2][2][SYS_PIPELINE_CULL_MODES][SYS_PIPELINE_BLEND_MODES];
    memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState state;
        check(sys_pipeline_state(i, &state), "an index inside the table has a state");
        check(state.cull <= R_CULL_BACK && state.blend <= R_BLEND_SCREEN, "a state is made of valid modes");
        if (state.cull <= R_CULL_BACK && state.blend <= R_BLEND_SCREEN)
            ++seen[state.depth_test][state.depth_write][state.cull][state.blend];
    }
    unsigned covered = 0;
    for (int test = 0; test < 2; ++test)
        for (int write = 0; write < 2; ++write)
            for (int cull = 0; cull <= R_CULL_BACK; ++cull)
                for (int blend = 0; blend <= R_BLEND_SCREEN; ++blend) {
                    check(seen[test][write][cull][blend] == 1, "each valid state is in the table once");
                    covered += seen[test][write][cull][blend];
                }
    check(covered == SYS_PIPELINE_STATES, "the table is the whole state space and nothing else");

    /* the order is fixed, the likeliest first: the depth mode runs fastest, then the blend mode, then the cull mode */
    SysPipelineState state;
    check(sys_pipeline_state(0, &state) && state.depth_test && state.depth_write && state.cull == R_CULL_NONE &&
              state.blend == 0,
          "the table starts at depth test and write, no cull, no blend");
    check(sys_pipeline_state(1, &state) && !state.depth_test && !state.depth_write && state.blend == 0,
          "the second state has no depth at all");
    check(sys_pipeline_state(2, &state) && state.depth_test && !state.depth_write, "the third is depth test only");
    check(sys_pipeline_state(3, &state) && !state.depth_test && state.depth_write, "the fourth is depth write only");
    check(sys_pipeline_state(SYS_PIPELINE_DEPTH_MODES, &state) && state.depth_test && state.depth_write &&
              state.blend == 1 && state.cull == R_CULL_NONE,
          "the blend mode follows the depth modes");
    check(sys_pipeline_state(SYS_PIPELINE_DEPTH_MODES * SYS_PIPELINE_BLEND_MODES, &state) && state.blend == 0 &&
              state.cull == R_CULL_BACK,
          "back cull comes after every state without cull");
    check(sys_pipeline_state(2 * SYS_PIPELINE_DEPTH_MODES * SYS_PIPELINE_BLEND_MODES, &state) && state.cull == R_CULL_FRONT,
          "front cull comes last");
    check(sys_pipeline_state(SYS_PIPELINE_STATES - 1, &state) && state.cull == R_CULL_FRONT &&
              state.blend == R_BLEND_SCREEN && !state.depth_test && state.depth_write,
          "the table ends at front cull, screen blend and depth write only");

    /* past the end there is no state, and the out value is left alone */
    state = (SysPipelineState){true, true, 9, 9};
    check(!sys_pipeline_state(SYS_PIPELINE_STATES, &state) && state.cull == 9 && state.blend == 9,
          "an index past the table has no state");
    check(!sys_pipeline_state(UINT32_MAX, &state), "the largest index has no state");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_pipeline_states: ok");
    return EXIT_SUCCESS;
}

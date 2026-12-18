/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_render.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void check(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
}

int main(void) {
    n64c_native_render_reset();
    check(!n64c_native_render_has_pending(), "starts empty");

    /* Zero alpha overlay must be ignored (matches SetN64_DrawColorRectangle). */
    n64c_native_render_submit_transition_overlay(255, 0, 0, 0, 320, 240);
    check(!n64c_native_render_has_pending(), "zero-alpha transition ignored");

    /* Submit transition overlay and build for 1920x1080 (16:9). */
    n64c_native_render_submit_transition_overlay(255, 64, 32, 128, 320, 240);
    check(n64c_native_render_has_pending() && n64c_native_render_pending_count() == 1,
          "transition queued");

    N64cNativeRenderScratch scratch = {0};
    R_CommandList list;
    R_RenderStats stats;
    check(n64c_native_render_consume_command_list(1920, 1080, &scratch, &list, &stats),
          "consume 1920x1080 transition list");
    check(!n64c_native_render_has_pending(), "queue drained after consume");
    check(R_Validate(&list), "consumed list is valid");
    check(list.pass_count == 1 && list.passes[0].has_mesh, "one overlay pass");
    check(list.passes[0].viewport.enabled && list.passes[0].viewport.width == 1920.0f &&
              list.passes[0].viewport.height == 1080.0f,
          "1920x1080 viewport");
    check(list.passes[0].clear_flags == R_CLEAR_NONE, "overlay composes without clearing");
    check(list.passes[0].draw_state_count == 1 &&
              list.passes[0].draw_states[0].blend_mode == R_BLEND_ALPHA &&
              !list.passes[0].draw_states[0].depth_test,
          "alpha blend without depth test");
    check(stats.pass_count == 1 && stats.batch_count == 1 && stats.triangle_count == 2 &&
              stats.retired_gbi_commands == 0,
          "telemetry counters exact and zero retired GBI");

    R_RenderStats recorded;
    check(n64c_native_render_last_stats(&recorded) && recorded.triangle_count == 2 &&
              recorded.retired_gbi_commands == 0,
          "last stats snapshot recorded");

    /* Submit two stacked overlays and build for 640x480 (4:3). */
    n64c_native_render_submit_transition_overlay(0, 0, 0, 200, 320, 240);
    n64c_native_render_submit_color_rect(255, 255, 255, 100, 80, 60, 240, 180, 320, 240);
    check(n64c_native_render_pending_count() == 2, "two overlays queued");
    check(n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats),
          "consume 640x480 multi-overlay list");
    check(R_Validate(&list) && stats.pass_count == 1 && stats.triangle_count == 4 &&
              stats.retired_gbi_commands == 0,
          "640x480 multi-overlay stats exact");

    /* Empty consume returns false cleanly. */
    check(!n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats),
          "empty consume returns false");

    /* A reference size that is not positive is refused and counted: it never becomes a 320 by 240 overlay. */
    n64c_native_render_reset();
    check(n64c_native_render_refused_count() == 0, "no refusal yet");
    n64c_native_render_submit_transition_overlay(0, 0, 0, 255, 0, 240);
    n64c_native_render_submit_transition_overlay(0, 0, 0, 255, 320, 0);
    n64c_native_render_submit_color_rect(0, 0, 0, 255, 0, 0, 10, 10, -1, 240);
    check(!n64c_native_render_has_pending() && n64c_native_render_refused_count() == 3,
          "a zero or negative reference size is refused, not defaulted");
    /* An empty rectangle and a zero alpha draw nothing and are no error. */
    n64c_native_render_submit_color_rect(0, 0, 0, 255, 10, 10, 10, 20, 320, 240);
    n64c_native_render_submit_color_rect(0, 0, 0, 0, 0, 0, 10, 10, 320, 240);
    check(n64c_native_render_refused_count() == 3 && n64c_native_render_dropped_count() == 0,
          "nothing to draw is not counted");

    /* The queue has no fixed size (ruling 2143): a frame of thousands of overlays keeps every one, in order, and the
     * list built from them draws every one. */
    enum { MANY = 5000 };
    for (int i = 0; i < MANY; ++i)
        n64c_native_render_submit_color_rect(255, 255, 255, 255, i, 0, i + 1, 10, 8192, 240);
    check(n64c_native_render_pending_count() == MANY, "every overlay of a large frame is queued");
    check(n64c_native_render_dropped_count() == 0, "a large frame drops nothing");
    check(n64c_native_render_consume_command_list(1920, 1080, &scratch, &list, &stats),
          "consume a frame of thousands of overlays");
    check(R_Validate(&list) && stats.triangle_count == MANY * 2 && stats.retired_gbi_commands == 0,
          "the list holds two triangles per queued overlay");
    check(scratch.capacity >= MANY && !n64c_native_render_has_pending(), "scratch grew and the queue drained");

    /* The next frame reuses the grown storage and keeps working at a smaller size. */
    for (int i = 0; i < 3; ++i)
        n64c_native_render_submit_color_rect(10, 20, 30, 255, 0, 0, 10, 10, 320, 240);
    check(n64c_native_render_pending_count() == 3, "the next frame starts empty");
    check(n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats) &&
              stats.triangle_count == 6,
          "a small frame after a large one");
    /* Past the renderer's bound for one list the rest stays queued and the next call draws it: no overlay is lost. */
    enum { HUGE_FRAME = R_MAX_VERTICES / 4 + 1000 };
    for (int i = 0; i < HUGE_FRAME; ++i)
        n64c_native_render_submit_color_rect(1, 2, 3, 255, 0, 0, 10, 10, 320, 240);
    size_t drawn = 0;
    int lists = 0;
    while (n64c_native_render_consume_command_list(640, 480, &scratch, &list, &stats)) {
        check(R_Validate(&list), "each list of a huge frame is valid");
        drawn += stats.triangle_count / 2;
        ++lists;
    }
    check(lists == 2 && drawn == HUGE_FRAME && !n64c_native_render_has_pending(),
          "a frame past one list draws every overlay in two lists");
    /* A fill tagged in the list draws natively only where it lands where the guest's fill would. */
    n64c_native_render_set_widescreen(false);
    check(n64c_native_render_fill_in_list_exact(0, 0, 320, 240) && n64c_native_render_fill_in_list_exact(10, 20, 30, 40),
          "a fill that fits the list is exact on a 4:3 picture");
    check(!n64c_native_render_fill_in_list_exact(-1, 0, 320, 240) && !n64c_native_render_fill_in_list_exact(0, 0, 1024, 240) &&
              !n64c_native_render_fill_in_list_exact(10, 10, 10, 20) && !n64c_native_render_fill_in_list_exact(10, 10, 20, 5),
          "a fill past the list's 10 bits or with no area stays in guest commands");
    n64c_native_render_set_widescreen(true);
    check(n64c_native_render_fill_in_list_exact(0, 0, 320, 240) && n64c_native_render_fill_in_list_exact(0, 0, 500, 300),
          "a fill over the whole widescreen picture is exact");
    check(!n64c_native_render_fill_in_list_exact(10, 20, 30, 40) && !n64c_native_render_fill_in_list_exact(0, 0, 320, 200),
          "a smaller fill on a widescreen picture keeps the guest's fill");
    n64c_native_render_set_widescreen(false);
    n64c_native_render_scratch_release(&scratch);
    check(scratch.capacity == 0 && !scratch.vertices, "release leaves the scratch zeroed");
    n64c_native_render_reset();

    puts("native_render: transition overlay seam and telemetry verified");
    return 0;
}

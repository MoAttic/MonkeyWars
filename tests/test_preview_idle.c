/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The idle pose step of a menu 3D preview (code/ui/n64c_preview_idle.h). */
#include "ui/n64c_preview_idle.h"
#include "test_check.h"
#include <string.h>

static void game_step_stands(void)
{
    N64cPreviewIdle s;
    memset(&s, 0, sizeof s);
    Test_Check(n64c_preview_idle_step(&s, 1, 100, 0.5f) == 0.5f, "a step the game holds is used as it is");
    Test_Check(n64c_preview_idle_step(&s, 1, 100, 2.0f) == 2.0f, "the game's step stands even inside one tick");
    Test_Check(n64c_preview_idle_step(NULL, 1, 100, 0.0f) == 0.0f && n64c_preview_idle_step(NULL, 1, 100, 1.5f) == 1.5f,
               "no state falls back to the game's step");
}

static void paused_menu_still_breathes(void)
{
    N64cPreviewIdle s;
    memset(&s, 0, sizeof s);
    /* A paused world and the frontend hold no elapsed time: the first draw advances one tick, then one per tick. */
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 1000, 0.0f) == 1.0f, "the first draw of a preview advances one tick");
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 1000, 0.0f) == 0.0f, "a second draw inside the same tick never doubles it");
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 1001, 0.0f) == 1.0f, "the next tick advances one");
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 1003, 0.0f) == 2.0f, "ticks that passed between two draws all count");
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 1003 + 500, 0.0f) == N64C_PREVIEW_IDLE_STEP_MAX,
               "a stalled window never jumps the idle loop");
    Test_Check(n64c_preview_idle_step(&s, 0xA0, 10, 0.0f) == 0.0f, "a counter that went back advances nothing");
}

static void each_preview_keeps_its_own_clock(void)
{
    N64cPreviewIdle s;
    memset(&s, 0, sizeof s);
    /* A four player split draws four busts in one tick: each advances once. */
    for (uintptr_t bust = 1; bust <= 4; ++bust)
        Test_Check(n64c_preview_idle_step(&s, bust, 50, 0.0f) == 1.0f, "every bust of the first tick advances");
    for (uintptr_t bust = 1; bust <= 4; ++bust)
        Test_Check(n64c_preview_idle_step(&s, bust, 51, 0.0f) == 1.0f, "every bust of the next tick advances");
    /* More previews than slots: the oldest is let go and comes back as a fresh one. */
    for (uintptr_t bust = 100; bust < 100 + N64C_PREVIEW_IDLE_SLOTS; ++bust) n64c_preview_idle_step(&s, bust, 52, 0.0f);
    Test_Check(n64c_preview_idle_step(&s, 1, 52, 0.0f) == 1.0f, "a preview that lost its slot starts again with one tick");
}

static void flag_lets_the_pose_run(void)
{
    Test_Check(n64c_preview_idle_flags(0x40000u) == (0x40000u | 0x2000u), "the menu mode flag is added to the actor's flags");
    Test_Check(n64c_preview_idle_flags(0x2000u) == 0x2000u, "the flag is added once");
}

int main(void)
{
    game_step_stands();
    paused_menu_still_breathes();
    each_preview_keeps_its_own_clock();
    flag_lets_the_pose_run();
    return 0;
}

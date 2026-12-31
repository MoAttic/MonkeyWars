/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The health and ammo counters of a match in target pixels. The reference viewport is 480 by 360 in the match video mode
 * and 284 by 222 in the small one, and both must draw the same cluster beside the left edge. The expected places are the
 * ones of a native frame at 1920 by 1080: health at 97, the ammo icon at 275 and the ammo number at 365 pixels across,
 * ammo digits two thirds as tall as the health digits. */
#include "PORT/HUD_COUNTER.H"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/HUD_FIT.H"
#include "../test_check.h"
#include "../source_tree.h"

/** The cartridge's own numbers: the slots of the three ammo counters and of the health counter on the match grid. */
static const HudAmmoMetrics k_metrics = {10.0f, 32.0f, 8.0f, 6.0f, 4.0f};
static const float k_slots[3] = {120.0f, 190.0f, 260.0f};
enum { SLOT_Y = -46, HEALTH_X = 28, HEALTH_INSET = 3, DIGIT_W = 13, ICON_PX = 74 };

/** How far a counter may stand from the measured native frame, whose picture is cropped by its border. */
static const float k_measured_slack = 24.0f;

typedef struct Grid {
    float width, height;
} Grid;

static const Grid k_grids[] = {{480.0f, 360.0f}, {284.0f, 222.0f}};

static int near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

static int source_has(const char *path, const char *needle) {
    static char text[1U << 20U];
    FILE *file = fopen(Test_SourcePath(path), "rb");
    if (!file) {
        return -1;
    }
    const size_t length = fread(text, 1, sizeof text - 1, file);
    text[length] = '\0';
    Test_Check(fclose(file) == 0, "the file closes");
    return strstr(text, needle) != NULL;
}

/** The view of a full screen, or of one quarter of it, on a grid and a target. */
static HudCounterView view_of(Grid grid, float share, float target_w, float target_h) {
    const float square = Hud_FitSquareWidth(target_w / grid.width, target_h / grid.height);
    return (HudCounterView){0.0f, 0.0f, grid.width * share, grid.height * share, grid.width, grid.height, square};
}

/** Every grid lands on the same pixels, and on the measured native frame. */
static void check_full_view(void) {
    for (size_t g = 0; g < sizeof k_grids / sizeof k_grids[0]; ++g) {
        const Grid grid = k_grids[g];
        const HudCounterView view = view_of(grid, 1.0f, 1920.0f, 1080.0f);
        const float px = 1920.0f / grid.width, py = 1080.0f / grid.height;
        const HudAmmoPlace first = Hud_AmmoPlace(&view, &k_metrics, k_slots[0], (float)SLOT_Y);
        Test_Check(near_to(first.iconX * px, 294.0f, 0.5f) && near_to(first.numberX * px, 372.0f, 0.5f),
                   "the first counter stands at the same pixels on every grid");
        Test_Check(near_to(first.iconX * px, 275.0f, k_measured_slack) && near_to(first.numberX * px, 365.0f, k_measured_slack),
                   "the first counter stands at its native place");
        Test_Check(near_to(first.iconY * py, 1080.0f - 54.0f * 3.0f, 0.5f) && near_to(first.numberY * py, 1080.0f - 50.0f * 3.0f, 0.5f),
                   "the counter keeps its height over the bottom edge");
        Test_Check(near_to(first.scale * py, 3.0f, 0.001f), "one grid unit covers three pixels at 1080 lines");
        for (int slot = 1; slot < 3; ++slot) {
            const HudAmmoPlace next = Hud_AmmoPlace(&view, &k_metrics, k_slots[slot], (float)SLOT_Y);
            Test_Check(near_to((next.iconX - first.iconX) * px, 210.0f * (float)slot, 0.5f),
                       "the counters stand 70 grid units apart, never spread over the wide target");
        }

        /* The health counter draws at one and a half grid units and ends before the ammo icon. */
        const float health = Hud_CounterScale(&view) * 1.5f;
        const float left = Hud_CounterLeft(0.0f, (float)(HEALTH_X - HEALTH_INSET), health, view.square);
        const float wide = 2.7f * (float)DIGIT_W * health * view.square;
        Test_Check(near_to(left * px, 97.0f, k_measured_slack), "the health counter stands at its native place");
        Test_Check((left + wide) * px < first.iconX * px && first.iconX * px + (float)ICON_PX < first.numberX * px + 8.0f,
                   "health, icon and number stand side by side");
        Test_Check(near_to(first.scale / health, 2.0f / 3.0f, 0.001f), "ammo digits are two thirds of the health digits");
    }
}

/** A quarter view halves the art on both grids, and a 4:3 target has the factor one. */
static void check_shares(void) {
    for (size_t g = 0; g < sizeof k_grids / sizeof k_grids[0]; ++g) {
        const HudCounterView quarter = view_of(k_grids[g], 0.5f, 1920.0f, 1080.0f);
        const HudCounterView full = view_of(k_grids[g], 1.0f, 1920.0f, 1080.0f);
        Test_Check(near_to(Hud_CounterScale(&quarter) * 2.0f, Hud_CounterScale(&full), 0.0001f), "a quarter view draws half the size");
    }
    const HudCounterView square = view_of(k_grids[0], 1.0f, 1440.0f, 1080.0f);
    const HudAmmoPlace place = Hud_AmmoPlace(&square, &k_metrics, k_slots[0], (float)SLOT_Y);
    Test_Check(near_to(square.square, 1.0f, 0.0001f) && near_to(place.iconX, 98.0f, 0.001f) && near_to(place.numberX, 124.0f, 0.001f),
               "a 4:3 target draws the cartridge's own offsets");
}

/**
 * The kill counter of a full view keeps the native right margin. A right counter moves into the pillar of a
 * wide target with its 4:3 offsets, so its first digit stands 46 grid units, 138 pixels at 1080 lines, from the right edge of
 * a 16:9 frame and of a 4:3 frame. The skull starts 86 units from that edge.
 */
static void check_kill_counter(void) {
    static const float widths[] = {1920.0f, 1440.0f, 2560.0f};
    for (size_t g = 0; g < sizeof k_grids / sizeof k_grids[0]; ++g) {
        for (size_t w = 0; w < sizeof widths / sizeof widths[0]; ++w) {
            const Grid grid = k_grids[g];
            const HudCounterView view = view_of(grid, 1.0f, widths[w], 1080.0f);
            const float px = widths[w] / grid.width, py = 1080.0f / grid.height;
            const HudScorePlace place = Hud_ScorePlace(&view, -82.0f, 16.0f);
            Test_Check(near_to(widths[w] - (place.x + 48.0f * place.across) * px, 138.0f, 0.5f),
                       "the kills stand 138 pixels from the right edge");
            Test_Check(near_to(widths[w] - (place.x + 8.0f * place.across) * px, 258.0f, 0.5f),
                       "the skull stands 258 pixels from the right edge");
            Test_Check(near_to(place.y * py, 48.0f, 0.5f) && near_to(place.scale * py, 3.0f, 0.001f),
                       "the counter keeps its height and its size");
        }
    }
}

int main(void) {
    check_full_view();
    check_shares();
    check_kill_counter();
    Test_Check(source_has("code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c", "Hud_ScorePlace") == 1,
               "the kill counter draws at this layout");
    Test_Check(source_has("code/game/src/AI/PLAYER/PLAYERAI_DRAWAMMOCOUNTERS.c", "Hud_AmmoPlace") == 1,
               "the ammo counters draw at this layout");
    Test_Check(source_has("code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c", "Hud_CounterLeft") == 1,
               "the health counter draws at this layout");
    puts("hud_counter: the counters stand beside the left and the right edge on both grids");
    return 0;
}

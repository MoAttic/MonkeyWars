/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container layout & procedural Rev 4 shader tests (code/ui/n64c_menu_layout.c). */
#include "ui/n64c_menu_layout.h"
#include "ui/n64c_design.h"
#include "ui/n64c_shade.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static int near_f(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static void test_rock_contained_in_glass(void)
{
    const float shapes[][2] = {{1440, 1080}, {1920, 1080}, {2560, 1080}, {3840, 540},
                               {400, 1422},  {7680, 4320}, {100000, 56250}};
    const int kinds[] = {N64C_SCREEN_CONTAINER_FLOATING_PANEL, N64C_SCREEN_CONTAINER_SPLIT_RAIL,
                         N64C_SCREEN_CONTAINER_THREE_COLUMN};
    for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; ++s) {
        for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
            N64cMenuLayout l;
            Test_Check(n64c_menu_layout_solve(&l, kinds[k], shapes[s][0], shapes[s][1]), "layout solves");
            float rect[4] = {0.0f, 18.0f * (240.0f / 222.0f), 320.0f, 201.0f * (240.0f / 222.0f)};
            float uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
            Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_ROCK, true, 320.0f, 240.0f, rect, uv),
                       "rock places");
            /* Rock stays strictly inside layout.glass: zero outer rock slabs bleed to window edges. */
            Test_Check(near_f(rect[0], l.glass[0], 0.01f) && near_f(rect[1], l.glass[1], 0.01f) &&
                           near_f(rect[2], l.glass[2], 0.01f) && near_f(rect[3], l.glass[3], 0.01f),
                       "rock lands strictly inside glass");
            Test_Check(rect[0] > 0.0f && rect[2] < shapes[s][0], "rock never bleeds to outer window left/right");
            Test_Check(uv[0] >= -1e-4f && uv[2] <= 1.0001f && uv[1] >= -1e-4f && uv[3] <= 1.0001f &&
                           uv[2] > uv[0] && uv[3] > uv[1],
                       "rock cover UVs stay valid and non-empty");
        }
    }
}

static void test_landscape_rails_and_portrait_reflow(void)
{
    N64cMenuLayout wide;
    Test_Check(n64c_menu_layout_solve(&wide, N64C_SCREEN_CONTAINER_THREE_COLUMN, 3840.0f, 540.0f), "64:9 solves");
    Test_Check(!wide.container.portrait, "64:9 is landscape");
    /* Console caps at 16:9 centered inside obsidian backdrop. */
    const float cw = wide.console[2] - wide.console[0];
    const float ch = wide.console[3] - wide.console[1];
    Test_Check(near_f(cw / ch, (float)N64C_CONTAINER_MAX_ASPECT, 0.01f), "64:9 console caps at 16:9");
    Test_Check(wide.console[0] > 1000.0f && wide.console[2] < 2840.0f, "64:9 console centers in obsidian backdrop");
    float lr[4] = {0, 0, 100, 240}, rr[4] = {220, 0, 320, 240};
    Test_Check(n64c_menu_layout_place_2d(&wide, N64C_MENU_ROLE_RAIL_LEFT, false, 320, 240, lr, NULL), "left rail places");
    Test_Check(n64c_menu_layout_place_2d(&wide, N64C_MENU_ROLE_RAIL_RIGHT, false, 320, 240, rr, NULL), "right rail places");
    Test_Check(near_f(lr[2], wide.glass[0], 0.01f) && near_f(rr[0], wide.glass[2], 0.01f),
               "rails meet glass cleanly with no gap");

    /* Portrait 9:32 hides vertical side rails and reflows bays into top strip above glass. */
    N64cMenuLayout port;
    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400.0f, 1422.0f), "9:32 solves");
    Test_Check(port.container.portrait, "9:32 is portrait");
    float plr[4] = {0, 0, 100, 240}, prr[4] = {290, 0, 320, 240};
    Test_Check(!n64c_menu_layout_place_2d(&port, N64C_MENU_ROLE_RAIL_LEFT, false, 320, 240, plr, NULL),
               "portrait hides left rail");
    Test_Check(!n64c_menu_layout_place_2d(&port, N64C_MENU_ROLE_RAIL_RIGHT, false, 320, 240, prr, NULL),
               "portrait hides right rail");
    Test_Check(port.upper_bay[3] <= port.medallion_bar[1] + 0.5f && port.medallion_bar[3] <= port.glass[1] + 0.5f,
               "portrait stacks bays, medallion bar, and glass vertically");
}

static void test_preview_bays_align_with_rails(void)
{
    /* Character Select 3-column at 16:9: P1 (upper-left) and P2 (upper-right) scissors land strictly inside rail cutouts. */
    N64cMenuLayout l;
    Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_THREE_COLUMN, 1920.0f, 1080.0f), "16:9 3-col solves");
    const float ref_w = 1136.0f, ref_h = 888.0f; /* 284x222 * 4 quarter-pixels */
    const float p1_clip[4] = {18.0f * 4.0f, 15.0f * 4.0f, 34.0f * 4.0f, 79.0f * 4.0f};
    const float p2_clip[4] = {232.0f * 4.0f, 15.0f * 4.0f, 35.0f * 4.0f, 79.0f * 4.0f};
    float fb1[4], fb2[4];
    Test_Check(n64c_menu_layout_preview_frame_box(&l, ref_w, ref_h, p1_clip, fb1), "P1 frame box solves");
    Test_Check(n64c_menu_layout_preview_frame_box(&l, ref_w, ref_h, p2_clip, fb2), "P2 frame box solves");
    const float p1_x0 = fb1[0] + p1_clip[0] * (fb1[2] / ref_w);
    const float p1_x1 = fb1[0] + (p1_clip[0] + p1_clip[2]) * (fb1[2] / ref_w);
    const float p2_x0 = fb2[0] + p2_clip[0] * (fb2[2] / ref_w);
    const float p2_x1 = fb2[0] + (p2_clip[0] + p2_clip[2]) * (fb2[2] / ref_w);
    Test_Check(p1_x0 >= l.left_rail[0] && p1_x1 <= l.left_rail[2], "P1 preview stays inside left rail");
    Test_Check(p2_x0 >= l.right_rail[0] && p2_x1 <= l.right_rail[2], "P2 preview stays inside right rail");

    /* Portrait 9:32: upper and lower bays land inside the top strip and expand 50/50 across safe width. */
    N64cMenuLayout p;
    Test_Check(n64c_menu_layout_solve(&p, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400.0f, 1422.0f), "9:32 split solves");
    float fbp[4];
    Test_Check(n64c_menu_layout_preview_frame_box(&p, ref_w, ref_h, p1_clip, fbp), "portrait preview solves");
    const float px0 = fbp[0] + p1_clip[0] * (fbp[2] / ref_w);
    const float px1 = fbp[0] + (p1_clip[0] + p1_clip[2]) * (fbp[2] / ref_w);
    const float py0 = fbp[1] + p1_clip[1] * (fbp[3] / ref_h);
    const float py1 = fbp[1] + (p1_clip[1] + p1_clip[3]) * (fbp[3] / ref_h);
    Test_Check(px0 >= p.upper_bay[0] - 2.0f && px1 <= p.upper_bay[2] + 2.0f &&
                   py0 >= p.upper_bay[1] - 2.0f && py1 <= p.upper_bay[3] + 4.0f,
               "portrait preview stays inside top strip bay");
    /* Full bay cutout expands to fill 100% of upper_bay width (50% of safe width, zero black flanks). */
    const float left_end = 320.0f * ((float)N64C_DESIGN_RAIL_W / (float)N64C_DESIGN_MENU_W);
    float bay_cutout[4] = {left_end * N64C_DESIGN_LEFT_BAY_X0, 240.0f * N64C_DESIGN_UPPER_BAY_Y0,
                           left_end * N64C_DESIGN_LEFT_BAY_X1, 240.0f * N64C_DESIGN_UPPER_BAY_Y1};
    Test_Check(n64c_menu_layout_place_2d(&p, N64C_MENU_ROLE_NONE, false, 320.0f, 240.0f, bay_cutout, NULL),
               "portrait bay cutout places");
    Test_Check(near_f(bay_cutout[0], p.upper_bay[0], 0.5f) && near_f(bay_cutout[2], p.upper_bay[2], 0.5f) &&
                   near_f(bay_cutout[3], p.upper_bay[3], 0.5f),
               "portrait upper bay fills 50/50 safe width flush over medallion bar");
}

static void test_floating_panel_single_box_fit(void)
{
    /* Main Menu content box (centered in 320x240) refines glass snugly on landscape and fills safe width on portrait. */
    const float content[4] = {105.0f, 75.0f, 215.0f, 165.0f};
    N64cMenuLayout land, port;
    Test_Check(n64c_menu_layout_solve(&land, N64C_SCREEN_CONTAINER_FLOATING_PANEL, 1920.0f, 1080.0f), "16:9 solves");
    const float orig_w = land.glass[2] - land.glass[0];
    n64c_menu_layout_fit_floating_content(&land, content, 320.0f, 240.0f);
    Test_Check(land.has_floating_src && (land.glass[2] - land.glass[0]) < orig_w,
               "landscape floating panel hugs content instead of leaving an oversized outer slab");
    float stripe[4] = {90.0f, 70.0f, 230.0f, 78.0f};
    Test_Check(!n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_GLASS_PANEL, false, 320.0f, 240.0f, stripe, NULL),
               "floating panel suppresses inner glass panel stripes");

    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_FLOATING_PANEL, 400.0f, 1422.0f), "9:32 solves");
    n64c_menu_layout_fit_floating_content(&port, content, 320.0f, 240.0f);
    float item[4] = {105.0f, 110.0f, 215.0f, 125.0f};
    Test_Check(n64c_menu_layout_place_2d(&port, N64C_MENU_ROLE_NONE, false, 320.0f, 240.0f, item, NULL),
               "portrait floating text places");
    const float safe_w = (float)((port.container.safe.x1 - port.container.safe.x0) * 400.0);
    Test_Check((item[2] - item[0]) > safe_w * 0.55f, "portrait 9:32 text scales cleanly across safe width");
}

static void test_procedural_shaders(void)
{
    uint8_t bg[32 * 32 * 4];
    n64c_menu_layout_backdrop_rgba(bg, 32, 32);
    /* Deep obsidian black: dark corners, slightly warmer center, never bright. */
    const uint8_t *corner = bg;
    const uint8_t *center = bg + (16 * 32 + 16) * 4;
    Test_Check(corner[0] < 16 && center[0] > corner[0] && center[0] <= 26 && center[3] == 255,
               "backdrop is obsidian black with subtle center vignette");

    uint8_t scan[128 * 4];
    n64c_menu_layout_scan_mul_rgba(scan, 128, 800.0);
    uint8_t min_s = 255, max_s = 0;
    for (int i = 0; i < 128; ++i) {
        if (scan[i * 4] < min_s) min_s = scan[i * 4];
        if (scan[i * 4] > max_s) max_s = scan[i * 4];
    }
    Test_Check(min_s >= 135 && min_s <= 148 && max_s >= 250, "scanline multiply oscillates between 0.55 and 1.0");

    uint8_t amber[16 * 64 * 4];
    n64c_menu_layout_amber_add_rgba(amber, 16, 64, 800.0);
    int warm_seen = 0;
    for (int i = 0; i < 16 * 64; ++i)
        if (amber[i * 4] > amber[i * 4 + 1] && amber[i * 4 + 1] > amber[i * 4 + 2]) warm_seen = 1;
    Test_Check(warm_seen, "amber add glow is warm amber (R > G > B)");

    uint8_t sheen[32 * 32 * 4], med[32 * 32 * 4];
    n64c_menu_layout_sheen_rgba(sheen, 32, 32, 0.5);
    n64c_menu_layout_medallion_rgba(med, 32);
    Test_Check(med[(16 * 32 + 16) * 4] > 100 && med[0] == 0, "medallion glow peaks at center and fades to 0 at corners");
}

static void test_glass_panel_flush_and_portrait_hide(void)
{
    N64cMenuLayout land, port;
    Test_Check(n64c_menu_layout_solve(&land, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920, 1080), "solve 16:9 split rail");
    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400, 1422), "solve 9:32 split rail");
    const float left_end = 320.0f * (100.0f / 284.0f);
    float strip[4] = {left_end, 20.0f, left_end + 22.0f, 203.0f};
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_GLASS_PANEL, false, 320, 240, strip, NULL),
               "curved glass strip places on landscape");
    Test_Check(fabsf(strip[0] - land.glass[0]) < 1.5f, "curved glass strip hugs left rail edge flush");
    float pstrip[4] = {left_end, 20.0f, left_end + 22.0f, 203.0f};
    Test_Check(!n64c_menu_layout_place_2d(&port, N64C_MENU_ROLE_GLASS_PANEL, false, 320, 240, pstrip, NULL),
               "curved glass strip hides on 9:32 portrait");
    /* Full-width horizontal glass scanline strip meets the curved bezel flush on both left and right edges. */
    float band[4] = {126.2f, 20.0f, 287.2f, 28.5f};
    float left_strip[4] = {101.5f, 20.0f, 126.2f, 217.2f};
    float right_strip[4] = {287.2f, 20.0f, 312.0f, 217.2f};
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_GLASS_PANEL, false, 320, 240, left_strip, NULL),
               "left bezel places");
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_GLASS_PANEL, false, 320, 240, right_strip, NULL),
               "right bezel places");
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_NONE, false, 320, 240, band, NULL),
               "horizontal glass scanline strip places");
    Test_Check(fabsf(band[0] - left_strip[2]) < 1.0f && fabsf(band[2] - right_strip[0]) < 1.0f,
               "scanline strip meets left and right glass bezels with zero seam");
}

static void test_player_stats_split_rail_footer_and_trophy(void)
{
    N64cMenuLayout land;
    Test_Check(n64c_menu_layout_solve(&land, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920, 1080), "16:9 split rail solves");
    /* Footer glyphs near the right edge of Player Stats stay contiguous inside glass instead of jumping to right_rail. */
    float glyph_n[4] = {252.0f, 200.0f, 259.0f, 212.0f};
    float glyph_d[4] = {260.0f, 200.0f, 267.0f, 212.0f};
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_NONE, false, 284.0f, 222.0f, glyph_n, NULL),
               "glyph N places");
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_NONE, false, 284.0f, 222.0f, glyph_d, NULL),
               "glyph D past right_start places in glass");
    Test_Check(fabsf(glyph_d[0] - glyph_n[2]) < 10.0f && glyph_d[2] <= land.glass[2] + 1.0f,
               "Player Stats footer glyph stays contiguous inside glass");
    /* Full-screen 3D trophy preview clip on SPLIT_RAIL maps onto left_rail, never right_rail. */
    const float full_clip[4] = {0.0f, 0.0f, 284.0f, 222.0f};
    float box[4];
    Test_Check(n64c_menu_layout_preview_frame_box(&land, 284.0f, 222.0f, full_clip, box),
               "full-screen clip on SPLIT_RAIL solves");
    Test_Check(fabsf(box[0] - land.left_rail[0]) < 1.0f, "SPLIT_RAIL trophy maps to left_rail origin");
}

static void test_refusals(void)
{
    N64cMenuLayout l;
    Test_Check(!n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_NONE, 1920, 1080), "NONE refuses");
    Test_Check(!n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 0, 1080), "zero width refuses");
    Test_Check(!n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920, NAN), "NaN height refuses");
    float r[4] = {0, 0, 10, 10};
    Test_Check(!n64c_menu_layout_place_2d(&l, 0, false, 320, 240, r, NULL), "inactive layout refuses placement");
}

int main(void)
{
    test_rock_contained_in_glass();
    test_landscape_rails_and_portrait_reflow();
    test_preview_bays_align_with_rails();
    test_floating_panel_single_box_fit();
    test_glass_panel_flush_and_portrait_hide();
    test_player_stats_split_rail_footer_and_trophy();
    test_procedural_shaders();
    test_refusals();
    return 0;
}

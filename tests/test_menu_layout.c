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
    const int kinds[] = {N64C_SCREEN_CONTAINER_SPLIT_RAIL, N64C_SCREEN_CONTAINER_THREE_COLUMN};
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

/* The cartridge's art on the 320 by 240 page, from its settled surface positions (n64c_design.h). */
static const float k_ref_w = 320.0f, k_ref_h = 240.0f;
static float surf_x(float x) { return x * k_ref_w / (float)N64C_DESIGN_MENU_W; }
static float surf_y(float y) { return y * k_ref_h / (float)N64C_DESIGN_MENU_H; }

/* The rail art drawn over its own rect lands exactly on the rail, and an item drawn over the rail art (bay text, a weapon
 * slot) lands inside it at the same place it holds on the art. */
static void test_rail_items_follow_the_rail_art(void)
{
    N64cMenuLayout l;
    Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920.0f, 1080.0f), "16:9 split rail solves");
    const float rail_x0 = surf_x(N64C_DESIGN_RAIL_X), rail_x1 = surf_x(N64C_DESIGN_RAIL_X + N64C_DESIGN_RAIL_W);
    const float rail_y0 = surf_y(N64C_DESIGN_RAIL_Y), rail_y1 = surf_y(N64C_DESIGN_RAIL_Y + N64C_DESIGN_RAIL_H);
    float art[4] = {rail_x0, rail_y0, rail_x1, rail_y1};
    Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, art, NULL), "art rect places");
    Test_Check(near_f(art[0], l.left_rail[0], 0.01f) && near_f(art[1], l.left_rail[1], 0.01f) &&
                   near_f(art[2], l.left_rail[2], 0.01f) && near_f(art[3], l.left_rail[3], 0.01f),
               "the rail art rect is the rail rect");
    /* PLAYER1 at the top of the upper bay keeps its fraction of the art. */
    const float mid_x = (rail_x0 + rail_x1) * 0.5f, top_y = rail_y0 + (rail_y1 - rail_y0) * N64C_DESIGN_UPPER_BAY_Y0;
    float text[4] = {mid_x - 10.0f, top_y, mid_x + 10.0f, top_y + 8.0f};
    Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, text, NULL), "bay text places");
    const float want_y = l.left_rail[1] + (l.left_rail[3] - l.left_rail[1]) * N64C_DESIGN_UPPER_BAY_Y0;
    Test_Check(near_f((text[0] + text[2]) * 0.5f, (l.left_rail[0] + l.left_rail[2]) * 0.5f, 0.5f) &&
                   near_f(text[1], want_y, 0.5f),
               "bay text keeps its place on the rail art");
}

/* A rail that slides in is cut at the screen edge: its uncut rect comes back from the start texel and step. */
static void test_uncut_rect(void)
{
    const float art_w = (float)N64C_DESIGN_RAIL_W, drawn_w = surf_x(N64C_DESIGN_RAIL_W);
    const float step = art_w / drawn_w, hidden = drawn_w / 2.0f;
    float rect[4] = {0.0f, 2.0f, drawn_w - hidden, 2.0f + drawn_w};
    Test_Check(n64c_menu_layout_uncut_rect(rect, hidden * step, 0.0f, step, step, art_w, art_w), "uncut rect solves");
    Test_Check(near_f(rect[0], -hidden, 0.001f) && near_f(rect[2], drawn_w - hidden, 0.001f),
               "the art reaches past the screen edge by what its start texel hid");
    Test_Check(!n64c_menu_layout_uncut_rect(rect, 0.0f, 0.0f, 0.0f, step, art_w, art_w), "a zero step refuses");
}

/* The art the frame drew replaces the settled sources, and art that would leave no glass between the rails is refused. */
static void test_sources_from_the_frame(void)
{
    N64cMenuLayout l;
    Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920.0f, 1080.0f), "solves");
    const float left[4] = {0.0f, 0.01f, 0.3f, 0.99f}, right[4] = {0.9f, 0.02f, 1.0f, 0.97f}, rows[2] = {0.1f, 0.9f};
    n64c_menu_layout_set_sources(&l, left, right, rows);
    Test_Check(l.src_left[2] == 0.3f && l.src_right[0] == 0.9f && l.src_glass_rows[0] == 0.1f, "the frame's art is taken");
    const float overlap[4] = {0.2f, 0.0f, 0.95f, 1.0f}; /* reaches past the right rail's left edge at 0.9 */
    n64c_menu_layout_set_sources(&l, overlap, NULL, NULL);
    Test_Check(l.src_left[2] == 0.3f, "a left rail past the right one is refused");
    const float bad_rows[2] = {0.5f, 0.5f};
    n64c_menu_layout_set_sources(&l, NULL, NULL, bad_rows);
    Test_Check(l.src_glass_rows[1] == 0.9f, "empty glass rows are refused");
}

/* The scanline rows span the cartridge's glass: stretched they fill the window's glass top to bottom and edge to edge, so
 * no bar of rock without scanlines is left above or below them. */
static void test_glass_rows_fill_the_glass(void)
{
    const int kinds[] = {N64C_SCREEN_CONTAINER_SPLIT_RAIL, N64C_SCREEN_CONTAINER_THREE_COLUMN};
    for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
        N64cMenuLayout l;
        Test_Check(n64c_menu_layout_solve(&l, kinds[k], 1920.0f, 1080.0f), "solves");
        const float g0 = surf_y(N64C_DESIGN_ROCK_Y), g1 = surf_y(N64C_DESIGN_ROCK_Y + N64C_DESIGN_ROCK_H);
        const float row_h = (g1 - g0) / 8.0f;
        float top[4] = {1.0f, g0, k_ref_w - 1.0f, g0 + row_h}, bottom[4] = {1.0f, g1 - row_h, k_ref_w - 1.0f, g1};
        Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, top, NULL) &&
                       n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, bottom, NULL),
                   "scanline rows place");
        Test_Check(near_f(top[1], l.glass[1], 0.01f) && near_f(bottom[3], l.glass[3], 0.01f),
                   "the first and last scanline rows reach the top and bottom of the glass");
        Test_Check(near_f(top[0], l.glass[0], 0.01f) && near_f(top[2], l.glass[2], 0.01f),
                   "a scanline row spans the glass edge to edge and stops at the rails");
    }
}

/* The curved glass strip the cartridge draws over the rail's inner edge keeps straddling that edge, so the rail's cutouts
 * stay filled and no wedge of the backdrop shows between rail and glass. */
static void test_glass_strip_straddles_the_rail_edge(void)
{
    N64cMenuLayout land, port;
    Test_Check(n64c_menu_layout_solve(&land, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920, 1080), "solve 16:9 split rail");
    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400, 1422), "solve 9:32 split rail");
    const float edge = surf_x(N64C_DESIGN_RAIL_X + N64C_DESIGN_RAIL_W), half = surf_x(N64C_DESIGN_RAIL_W) / 8.0f;
    const float g0 = surf_y(N64C_DESIGN_ROCK_Y), g1 = surf_y(N64C_DESIGN_ROCK_Y + N64C_DESIGN_ROCK_H);
    float strip[4] = {edge - half, g0, edge + half, g1};
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_GLASS_PANEL, false, k_ref_w, k_ref_h, strip, NULL),
               "the curved glass strip places on landscape");
    Test_Check(strip[0] < land.glass[0] && strip[2] > land.glass[0], "the strip straddles the rail's inner edge");
    Test_Check(near_f(strip[1], land.glass[1], 0.01f) && near_f(strip[3], land.glass[3], 0.01f),
               "the strip runs the full height of the glass");
    float pstrip[4] = {edge - half, g0, edge + half, g1};
    Test_Check(!n64c_menu_layout_place_2d(&port, N64C_MENU_ROLE_GLASS_PANEL, false, k_ref_w, k_ref_h, pstrip, NULL),
               "the curved glass strip hides on 9:32 portrait");
}

/* Player Stats: footer glyphs stay one contiguous line in the glass, and the bay preview (the trophy) keeps inside the
 * left rail's lower bay, off the divider and the glass. */
static void test_player_stats_footer_and_trophy(void)
{
    N64cMenuLayout land;
    Test_Check(n64c_menu_layout_solve(&land, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920, 1080), "16:9 split rail solves");
    float glyph_n[4] = {252.0f, 200.0f, 259.0f, 212.0f};
    float glyph_d[4] = {259.0f, 200.0f, 266.0f, 212.0f};
    Test_Check(n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_NONE, false, 284.0f, 222.0f, glyph_n, NULL) &&
                   n64c_menu_layout_place_2d(&land, N64C_MENU_ROLE_NONE, false, 284.0f, 222.0f, glyph_d, NULL),
               "footer glyphs place");
    Test_Check(near_f(glyph_d[0], glyph_n[2], 0.01f) && glyph_d[2] <= land.glass[2], "footer glyphs stay contiguous");
    const float ref_w = 1136.0f, ref_h = 888.0f; /* the 284 by 222 surface in quarter pixels */
    const float quarters = 4.0f;
    const float bay_x0 = (N64C_DESIGN_RAIL_X + N64C_DESIGN_RAIL_W * N64C_DESIGN_LEFT_BAY_X0) * quarters;
    const float bay_x1 = (N64C_DESIGN_RAIL_X + N64C_DESIGN_RAIL_W * N64C_DESIGN_LEFT_BAY_X1) * quarters;
    const float bay_y0 = (N64C_DESIGN_RAIL_Y + N64C_DESIGN_RAIL_H * N64C_DESIGN_LOWER_BAY_Y0) * quarters;
    const float bay_y1 = (N64C_DESIGN_RAIL_Y + N64C_DESIGN_RAIL_H * N64C_DESIGN_LOWER_BAY_Y1) * quarters;
    const float clip[4] = {bay_x0, bay_y0, bay_x1 - bay_x0, bay_y1 - bay_y0};
    float box[4];
    Test_Check(n64c_menu_layout_preview_frame_box(&land, ref_w, ref_h, clip, box), "lower bay preview solves");
    const float x0 = box[0] + bay_x0 / ref_w * box[2], x1 = box[0] + bay_x1 / ref_w * box[2];
    const float y0 = box[1] + bay_y0 / ref_h * box[3], y1 = box[1] + bay_y1 / ref_h * box[3];
    Test_Check(near_f(x0, land.lower_bay[0], 0.5f) && near_f(x1, land.lower_bay[2], 0.5f) &&
                   near_f(y0, land.lower_bay[1], 0.5f) && near_f(y1, land.lower_bay[3], 0.5f),
               "the lower bay preview lands on the solved lower bay");
    Test_Check(x1 <= land.left_rail[2], "the trophy never crosses the divider into the glass");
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
    test_rail_items_follow_the_rail_art();
    test_uncut_rect();
    test_sources_from_the_frame();
    test_glass_rows_fill_the_glass();
    test_glass_strip_straddles_the_rail_edge();
    test_player_stats_footer_and_trophy();
    test_procedural_shaders();
    test_refusals();
    return 0;
}

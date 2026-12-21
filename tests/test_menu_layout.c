/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unified menu Container layout & procedural Rev 4 shader tests (code/ui/n64c_menu_layout.c). */
#include "ui/n64c_menu_layout.h"
#include "ui/n64c_menu_pointer.h"
#include "ui/n64c_design.h"
#include "ui/n64c_shade.h"
#include "test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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
            /* Rock fills the glass tucked under the rails: zero outer rock slabs bleed to window edges. */
            Test_Check(near_f(rect[0], l.glass_fill[0], 0.01f) && near_f(rect[1], l.glass_fill[1], 0.01f) &&
                           near_f(rect[2], l.glass_fill[2], 0.01f) && near_f(rect[3], l.glass_fill[3], 0.01f),
                       "rock lands on the filled glass");
            Test_Check(rect[0] >= 0.0f && rect[2] <= shapes[s][0], "rock never leaves the window left or right");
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

/* A rail the cartridge slides in keeps its slide: the rails and their bays move with the art, and a rail that stands (or
 * sits within the dead zone of its place) does not move at all. The glass stays where it is. */
static void test_rails_keep_the_cartridge_slide(void)
{
    const int kinds[] = {N64C_SCREEN_CONTAINER_SPLIT_RAIL, N64C_SCREEN_CONTAINER_THREE_COLUMN};
    for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
        N64cMenuLayout l, settled;
        Test_Check(n64c_menu_layout_solve(&l, kinds[k], 1920.0f, 1080.0f), "solves");
        settled = l;
        /* Standing art, as the frame reports it: the same sources, so nothing moves. */
        n64c_menu_layout_set_sources(&l, l.src_left, l.src_right, NULL);
        Test_Check(l.slide_left[0] == 0.0f && memcmp(l.left_rail, settled.left_rail, sizeof l.left_rail) == 0,
                   "a rail that stands is not moved");
        /* The left rail a third of the page out to the left, the right rail a fifth out to the right. */
        float left[4], right[4];
        memcpy(left, settled.src_left, sizeof left);
        memcpy(right, settled.src_right, sizeof right);
        left[0] -= 0.33f;
        left[2] -= 0.33f;
        right[0] += 0.2f;
        right[2] += 0.2f;
        n64c_menu_layout_set_sources(&l, left, right, NULL);
        const float rail_w = settled.left_rail[2] - settled.left_rail[0];
        const float art_w = settled.src_left[2] - settled.src_left[0];
        const float expect = -0.33f * rail_w / art_w;
        Test_Check(near_f(l.left_rail[0] - settled.left_rail[0], expect, 0.5f) &&
                       near_f(l.left_rail[2] - l.left_rail[0], rail_w, 0.01f),
                   "the left rail keeps the cartridge's slide and its size");
        Test_Check(near_f(l.upper_bay[0] - settled.upper_bay[0], expect, 0.5f) &&
                       near_f(l.lower_bay[0] - settled.lower_bay[0], expect, 0.5f),
                   "the bays slide with the rail");
        Test_Check(l.right_rail[0] > settled.right_rail[0] + 1.0f, "the right rail keeps its slide too");
        Test_Check(memcmp(l.glass, settled.glass, sizeof l.glass) == 0, "the glass does not slide");
        /* The same frame again adds nothing up. */
        const float once = l.left_rail[0];
        n64c_menu_layout_set_sources(&l, left, right, NULL);
        Test_Check(near_f(l.left_rail[0], once, 0.001f), "setting the same sources again does not add the slide up");
        /* Part way in, then settled: the rail comes home. */
        left[0] = settled.src_left[0] - 0.1f;
        left[2] = settled.src_left[2] - 0.1f;
        n64c_menu_layout_set_sources(&l, left, right, NULL);
        Test_Check(near_f(l.left_rail[0] - settled.left_rail[0], -0.1f * rail_w / art_w, 0.5f), "a slide part way in is part way in");
        n64c_menu_layout_set_sources(&l, settled.src_left, settled.src_right, NULL);
        Test_Check(near_f(l.left_rail[0], settled.left_rail[0], 0.001f) && near_f(l.right_rail[0], settled.right_rail[0], 0.001f) &&
                       l.slide_left[0] == 0.0f && l.slide_right[0] == 0.0f,
                   "a rail that has slid home is back at its settled place");
        /* A rail within the dead zone stands. */
        left[0] = settled.src_left[0] + N64C_MENU_SLIDE_DEADZONE * 0.5f;
        left[2] = settled.src_left[2] + N64C_MENU_SLIDE_DEADZONE * 0.5f;
        n64c_menu_layout_set_sources(&l, left, settled.src_right, NULL);
        Test_Check(near_f(l.left_rail[0], settled.left_rail[0], 0.001f), "a rail within the dead zone of its place stands");
    }
    /* A portrait stack has no rails to slide. */
    N64cMenuLayout port, port_settled;
    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400.0f, 1422.0f), "9:32 solves");
    port_settled = port;
    const float far_left[4] = {-0.5f, 0.01f, -0.2f, 0.99f}, far_right[4] = {0.9f, 0.02f, 1.0f, 0.97f};
    n64c_menu_layout_set_sources(&port, far_left, far_right, NULL);
    Test_Check(memcmp(port.left_rail, port_settled.left_rail, sizeof port.left_rail) == 0, "a portrait stack does not slide");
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
        Test_Check(near_f(top[0], l.glass_fill[0], 0.01f) && near_f(top[2], l.glass_fill[2], 0.01f),
                   "a scanline row spans the filled glass edge to edge and ends under the rails");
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

/* The amber feeds flush into the chrome: the filled glass reaches under each rail by its tuck, never past the console, and
 * the portrait stack, which has no rails beside the glass, keeps its glass. */
static void test_glass_tucks_under_the_rails(void)
{
    const int kinds[] = {N64C_SCREEN_CONTAINER_SPLIT_RAIL, N64C_SCREEN_CONTAINER_THREE_COLUMN};
    const float shapes[][2] = {{1920, 1080}, {1440, 1080}, {2560, 1080}, {3840, 540}, {7680, 4320}};
    for (size_t k = 0; k < 2; ++k) {
        for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; ++s) {
            N64cMenuLayout l;
            Test_Check(n64c_menu_layout_solve(&l, kinds[k], shapes[s][0], shapes[s][1]), "solves");
            const float rail_w = l.left_rail[2] - l.left_rail[0];
            Test_Check(near_f(l.glass_fill[0], l.glass[0] - rail_w * N64C_MENU_GLASS_TUCK, 0.01f) &&
                           l.glass_fill[0] < l.glass[0] && l.glass_fill[0] >= l.console[0] - 0.01f,
                       "the glass reaches under the left rail by its tuck");
            Test_Check(l.glass_fill[2] > l.glass[2] && l.glass_fill[2] <= l.console[2] + 0.01f,
                       "the glass reaches under the right rail or bezel");
            Test_Check(near_f(l.glass_fill[1], l.glass[1], 0.01f) && near_f(l.glass_fill[3], l.glass[3], 0.01f),
                       "the tuck changes no row of the glass");
        }
    }
    N64cMenuLayout port;
    Test_Check(n64c_menu_layout_solve(&port, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 400, 1422), "portrait solves");
    Test_Check(near_f(port.glass_fill[0], port.glass[0], 0.01f) && near_f(port.glass_fill[2], port.glass[2], 0.01f),
               "the portrait glass has no rail to tuck under");
}

/* A piece that nearly spans the glass (the dark panel with its margin of amber, a row with a gap) is stretched out to the
 * filled glass edges, so no strip of amber stands between it and a rail. A piece that is not near the span keeps its
 * place. */
static void test_near_span_pieces_reach_the_rails(void)
{
    N64cMenuLayout l;
    Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920.0f, 1080.0f), "solves");
    const float gw = (l.src_right[0] - l.src_left[2]) * k_ref_w;
    const float x0 = l.src_left[2] * k_ref_w, x1 = l.src_right[0] * k_ref_w;
    float panel[4] = {x0 + gw * 0.07f, surf_y(N64C_DESIGN_ROCK_Y), x1 - gw * 0.07f, surf_y(N64C_DESIGN_ROCK_Y + 60)};
    Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, panel, NULL),
               "a nearly spanning panel places");
    Test_Check(near_f(panel[0], l.glass_fill[0], 0.01f) && near_f(panel[2], l.glass_fill[2], 0.01f),
               "a panel that stops short of the rails by a margin reaches both of them");
    float small[4] = {x0 + gw * 0.30f, surf_y(N64C_DESIGN_ROCK_Y + 20), x1 - gw * 0.30f, surf_y(N64C_DESIGN_ROCK_Y + 60)};
    Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, small, NULL),
               "a narrower piece places");
    Test_Check(small[0] > l.glass[0] + 0.1f * (l.glass[2] - l.glass[0]) && small[2] < l.glass[2],
               "a piece well inside the glass keeps its place and is not stretched to the rails");
}

/* The header and footer text sit on black bands across the filled glass, as the cartridge's frames do. */
static void test_header_and_footer_bands(void)
{
    const float shapes[][2] = {{1920, 1080}, {1440, 1080}, {2560, 1080}, {3840, 540}, {400, 1422}};
    for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; ++s) {
        N64cMenuLayout l;
        Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_SPLIT_RAIL, shapes[s][0], shapes[s][1]), "solves");
        const float gh = l.glass[3] - l.glass[1];
        const float band = gh * (N64C_MENU_BAND_SOLID + N64C_MENU_BAND_FADE);
        Test_Check(near_f(l.title_band[1], l.glass[1], 0.01f) && near_f(l.title_band[3] - l.title_band[1], band, 0.05f),
                   "the header band starts at the top of the glass");
        Test_Check(near_f(l.footer_band[3], l.glass[3], 0.01f) && near_f(l.footer_band[3] - l.footer_band[1], band, 0.05f),
                   "the footer band ends at the bottom of the glass");
        Test_Check(near_f(l.title_band[0], l.glass_fill[0], 0.01f) && near_f(l.footer_band[2], l.glass_fill[2], 0.01f),
                   "both bands run across the filled glass");
        Test_Check(l.title_band[3] < l.footer_band[1], "the two bands never meet");
    }
    N64cMenuLayout three, nine;
    Test_Check(n64c_menu_layout_solve(&three, N64C_SCREEN_CONTAINER_THREE_COLUMN, 1920, 1080), "three column solves");
    Test_Check(!(three.title_band[3] > three.title_band[1]) && !(three.footer_band[3] > three.footer_band[1]),
               "a three column page has no header or footer band");
    Test_Check(n64c_menu_layout_solve(&nine, N64C_SCREEN_CONTAINER_NINE_PAGE, 1920, 1080), "nine page solves");
    Test_Check(!(nine.title_band[3] > nine.title_band[1]), "the nine rect page has no band");

    uint8_t title[64 * 4], footer[64 * 4];
    n64c_menu_layout_band_rgba(title, 64, false);
    n64c_menu_layout_band_rgba(footer, 64, true);
    Test_Check(title[0] == 0 && title[1] == 0 && title[2] == 0 && title[3] >= 205 && title[3] <= 212,
               "the header band is black at 0.82 alpha where it is solid");
    Test_Check(title[63 * 4 + 3] <= 4, "the header band softens to clear at its far edge");
    int mirrored = 1, monotone = 1;
    for (int i = 0; i < 64; ++i) {
        mirrored &= title[i * 4 + 3] == footer[(63 - i) * 4 + 3];
        if (i > 0) monotone &= title[i * 4 + 3] <= title[(i - 1) * 4 + 3];
    }
    Test_Check(mirrored, "the footer band is the header band turned over");
    Test_Check(monotone, "the soft edge never brightens again");
    Test_Check(title[(int)(64 * (N64C_MENU_BAND_SOLID / (N64C_MENU_BAND_SOLID + N64C_MENU_BAND_FADE))) * 4 - 4 + 3] ==
                   title[3],
               "the band is flat through its solid part");
}

/* The Controller Pak page as a nine rect: it fills the window, the side columns keep the cartridge's proportion, only the
 * middle takes the extra width, and no glyph is ever stretched. */
static void test_nine_rect_page(void)
{
    N64cMenuLayout l;
    Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_NINE_PAGE, 1920.0f, 1080.0f), "16:9 nine page solves");
    Test_Check(near_f(l.glass_fill[2], 1920.0f, 0.01f) && near_f(l.glass_fill[3], 1080.0f, 0.01f) &&
                   near_f(l.glass_fill[0], 0.0f, 0.01f),
               "the page's stone is the whole window");
    /* The stone covers the window. */
    float rock[4] = {0.0f, 0.0f, k_ref_w, k_ref_h}, uv[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_ROCK, true, k_ref_w, k_ref_h, rock, uv) &&
                   near_f(rock[0], 0.0f, 0.01f) && near_f(rock[2], 1920.0f, 0.01f) && near_f(rock[3], 1080.0f, 0.01f),
               "the stone covers the whole window");
    /* A rail is never drawn on this page. */
    float rail[4] = {2.0f, 2.0f, 100.0f, 200.0f};
    Test_Check(!n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_RAIL_LEFT, false, k_ref_w, k_ref_h, rail, NULL),
               "the nine rect page has no rail art");

    /* Every shape solves and keeps a whole page inside the window. */
    const float shapes[][2] = {{1440, 1080}, {2560, 1080}, {3840, 540}, {400, 1422}, {7680, 4320}, {100000, 56250}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        N64cMenuLayout o;
        float whole[4] = {0.0f, 0.0f, k_ref_w, k_ref_h};
        Test_Check(n64c_menu_layout_solve(&o, N64C_SCREEN_CONTAINER_NINE_PAGE, shapes[i][0], shapes[i][1]) &&
                       n64c_menu_layout_place_2d(&o, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, whole, NULL),
                   "the nine rect page places at every window shape");
        Test_Check(whole[0] >= 0.0f && whole[2] <= shapes[i][0] + 0.01f && whole[1] >= 0.0f &&
                       whole[3] <= shapes[i][1] + 0.01f && whole[2] > whole[0] && whole[3] > whole[1],
                   "the nine rect page stays inside the window");
    }
}

/* The Controller Pak page keeps 28 px (at 1080 lines) of room above its first slot, and its centre well is one panel. */
static void test_pak_top_pad_and_well(void)
{
    const float shapes[][2] = {{1920, 1080}, {2560, 1080}, {1440, 1080}, {3840, 2160}, {1280, 720}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        const float w = shapes[i][0], h = shapes[i][1];
        N64cMenuLayout l;
        Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_NINE_PAGE, w, h), "the nine page solves");
        const float pad = h * 28.0f / 1080.0f;
        Test_Check(near_f(N64C_MENU_NINE_TOP_PAD * h, pad, 0.01f), "the top pad is 28 px at 1080 lines");
        /* A checkbox whose top edge is the top row of the wood: placed, its top edge is the pad down from the window's top. */
        const float wood_top = k_ref_h * N64C_MENU_NINE_WOOD_Y0;
        float box[4] = {20.0f, wood_top, 32.0f, wood_top + 12.0f};
        Test_Check(n64c_menu_layout_nine_place(&l, k_ref_w, k_ref_h, box), "the top checkbox places");
        Test_Check(box[1] >= pad - h * 0.003f && box[1] <= pad + h * 0.003f, "the first slot clears the top edge by the pad");
        /* The last row of the wood still reaches the window's bottom: the pad squeezes, it does not shift the page off. */
        const float wood_bottom = k_ref_h * N64C_MENU_NINE_WOOD_Y1;
        float low[4] = {20.0f, wood_bottom - 12.0f, 32.0f, wood_bottom};
        Test_Check(n64c_menu_layout_nine_place(&l, k_ref_w, k_ref_h, low) && near_f(low[3], h, h * 0.003f),
                   "the bottom row of the page keeps the window's bottom");
        /* One panel fills the well: a rect inside the window that holds the silver frame's whole inner rect, 650 to 1285
         * across and 222 to 852 down at 1920 by 1080, scaled to the window. */
        float well[4];
        Test_Check(n64c_menu_layout_pak_well(&l, well), "the nine page has a centre well");
        Test_Check(well[0] >= 0.0f && well[1] >= 0.0f && well[2] <= w + 0.01f && well[3] <= h + 0.01f && well[2] > well[0] &&
                       well[3] > well[1],
                   "the well panel is inside the window");
        if (i == 0)
            Test_Check(well[0] <= 650.0f && well[1] <= 222.0f && well[2] >= 1285.0f && well[3] >= 852.0f,
                       "the well panel covers the frame's whole inner rect, so no seam of stone is left");
        Test_Check(near_f((well[0] + well[2]) * 0.5f, w * 0.5f, w * 0.01f), "the well panel is centred across the window");
    }
    N64cMenuLayout rail;
    float none[4];
    Test_Check(n64c_menu_layout_solve(&rail, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920.0f, 1080.0f) &&
                   !n64c_menu_layout_pak_well(&rail, none),
               "a rail page has no Controller Pak well");
}

static bool inside_rect(const float r[4], float x, float y)
{
    return x >= r[0] && x < r[2] && y >= r[1] && y < r[3];
}

/* The Controller Pak page stretches as a true nine slice in x and y at every window: the wood reaches all four edges, the
 * corner cells keep one scale, the middle cells take the rest, glyphs are never stretched, and a pointer test against a
 * widget's placed rect lands on what is drawn. */
static void test_pak_page_dynamic_stretch(void)
{
    static const float windows[][2] = {{640, 480}, {1920, 1080}, {2560, 1080}, {3840, 2160}, {7680, 4320}, {3440, 1440}};
    const float wy0 = k_ref_h * N64C_MENU_NINE_WOOD_Y0, wy1 = k_ref_h * N64C_MENU_NINE_WOOD_Y1;
    const float wood_h = wy1 - wy0, side = k_ref_w * N64C_MENU_NINE_SIDE;
    const float band_a = wood_h * N64C_MENU_NINE_BAND_TOP, band_b = wood_h * N64C_MENU_NINE_BAND_BOTTOM;
    for (size_t i = 0; i < sizeof windows / sizeof windows[0]; ++i) {
        const float W = windows[i][0], H = windows[i][1];
        const float s = W / k_ref_w < H / wood_h ? W / k_ref_w : H / wood_h;
        N64cMenuLayout l;
        Test_Check(n64c_menu_layout_solve(&l, N64C_SCREEN_CONTAINER_NINE_PAGE, W, H), "the pak page solves");
        /* The wood is the whole window on both axes: no stone bar above, below or beside it. */
        float wood[4] = {0.0f, wy0, k_ref_w, wy1};
        Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, wood, NULL) &&
                       near_f(wood[0], 0.0f, 0.01f) && near_f(wood[1], 0.0f, 0.01f) && near_f(wood[2], W, 0.01f) &&
                       near_f(wood[3], H, 0.01f),
                   "the wood fills the window to all four edges");
        /* The four corner cells keep the corner scale and sit on the corners. */
        float tl[4] = {0.0f, wy0, side, wy0 + band_a};
        float br[4] = {k_ref_w - side, wy1 - band_b, k_ref_w, wy1};
        Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, tl, NULL) &&
                       n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, br, NULL),
                   "the corner cells place");
        Test_Check(near_f(tl[2] - tl[0], side * s, 0.5f) && near_f(tl[3] - tl[1], band_a * s, 0.5f) &&
                       near_f(br[2] - br[0], side * s, 0.5f) && near_f(br[3] - br[1], band_b * s, 0.5f),
                   "the corner cells keep one scale in x and y");
        Test_Check(near_f(tl[0], 0.0f, 0.01f) && near_f(tl[1], 0.0f, 0.01f) && near_f(br[2], W, 0.01f) &&
                       near_f(br[3], H, 0.01f),
                   "the corner cells sit on the window corners");
        /* The middle cell takes every pixel the corners leave and meets them with no gap. */
        float mid[4] = {side, wy0 + band_a, k_ref_w - side, wy1 - band_b};
        Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, mid, NULL) &&
                       near_f(mid[0], tl[2], 0.5f) && near_f(mid[1], tl[3], 0.5f) && near_f(mid[2], br[0], 0.5f) &&
                       near_f(mid[3], br[1], 0.5f),
                   "the middle cell meets the corners with no gap");
        Test_Check(near_f(mid[2] - mid[0], W - 2.0f * side * s, 0.5f) &&
                       near_f(mid[3] - mid[1], H - (band_a + band_b) * s, 0.5f),
                   "the middle cell takes the extra width and the extra height");
        /* A glyph keeps its size on both axes. */
        float glyph[4] = {k_ref_w * 0.5f - 4.0f, 100.0f, k_ref_w * 0.5f + 4.0f, 112.0f};
        Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, glyph, NULL) &&
                       near_f(glyph[2] - glyph[0], 8.0f * s, 0.01f) && near_f(glyph[3] - glyph[1], 12.0f * s, 0.01f) &&
                       near_f((glyph[0] + glyph[2]) * 0.5f, W * 0.5f, 0.5f),
                   "a glyph is never stretched and a centred one stays centred");
        /* Hit testing: the pointer tests the rect the page's map drew. A slot row in the left column, the load prompt in
         * the right column and a widget in the centre well each hit at their drawn centre and miss one pixel outside. */
        const float widgets[][4] = {{20.0f, 30.0f, 64.0f, 44.0f}, {250.0f, 60.0f, 310.0f, 100.0f}, {130.0f, 90.0f, 190.0f, 150.0f}};
        for (size_t k = 0; k < sizeof widgets / sizeof widgets[0]; ++k) {
            float drawn[4], tested[4];
            memcpy(drawn, widgets[k], sizeof drawn);
            memcpy(tested, widgets[k], sizeof tested);
            Test_Check(n64c_menu_layout_place_2d(&l, N64C_MENU_ROLE_NONE, false, k_ref_w, k_ref_h, drawn, NULL) &&
                           n64c_menu_layout_pak_place(W, H, k_ref_w, k_ref_h, tested),
                       "a widget places for drawing and for the pointer");
            Test_Check(near_f(drawn[0], tested[0], 0.01f) && near_f(drawn[1], tested[1], 0.01f) &&
                           near_f(drawn[2], tested[2], 0.01f) && near_f(drawn[3], tested[3], 0.01f),
                       "the pointer's rect is the drawn rect");
            const float cx = (tested[0] + tested[2]) * 0.5f, cy = (tested[1] + tested[3]) * 0.5f;
            Test_Check(inside_rect(tested, cx, cy) && !inside_rect(tested, tested[0] - 1.0f, cy) &&
                           !inside_rect(tested, tested[2] + 1.0f, cy) && !inside_rect(tested, cx, tested[1] - 1.0f) &&
                           !inside_rect(tested, cx, tested[3] + 1.0f),
                       "a click on the drawn widget hits and one past its edge misses");
        }
        /* The right column's widget sits on the right of a wide window, not where the 4:3 map would have put it. */
        if (W / H > 1.5f) {
            const float old_x = widgets[1][0] / k_ref_w * W;
            float right[4];
            memcpy(right, widgets[1], sizeof right);
            Test_Check(n64c_menu_layout_pak_place(W, H, k_ref_w, k_ref_h, right) && right[0] > old_x,
                       "a right column widget follows the stretched page and not the 4:3 map");
        }
    }
    float none[4] = {0, 0, 10, 10};
    Test_Check(!n64c_menu_layout_pak_place(0.0f, 1080.0f, k_ref_w, k_ref_h, none), "a window with no width refuses");
    N64cMenuLayout split;
    Test_Check(n64c_menu_layout_solve(&split, N64C_SCREEN_CONTAINER_SPLIT_RAIL, 1920.0f, 1080.0f) &&
                   !n64c_menu_layout_nine_place(&split, k_ref_w, k_ref_h, none),
               "only the nine rect page places by the nine map");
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
    test_rails_keep_the_cartridge_slide();
    test_glass_rows_fill_the_glass();
    test_glass_strip_straddles_the_rail_edge();
    test_glass_tucks_under_the_rails();
    test_near_span_pieces_reach_the_rails();
    test_header_and_footer_bands();
    test_nine_rect_page();
    test_pak_top_pad_and_well();
    test_pak_page_dynamic_stretch();
    test_player_stats_footer_and_trophy();
    test_procedural_shaders();
    test_refusals();
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_steel_tile.c
 * @brief The steel parts of the select pages, the colours of the players and the blink of a fighter who is locked in.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../archive_art.h"
#include "../preview_blink.h"
#include "../screens/seat_colours.h"
#include "../screens/steel_tile.h"

static constexpr MwuiCells k_box = {50.0f, 20.0f, 33.0f, 14.0f};

/** Tells whether a box lies inside another one, to a thousandth. */
static bool inside(MwuiCells in, MwuiCells out) {
    static constexpr float SLACK = 1e-3f;
    const bool across = in.x >= out.x - SLACK && in.x + in.w <= out.x + out.w + SLACK;
    const bool down = in.y >= out.y - SLACK && in.y + in.h <= out.y + out.h + SLACK;
    return across && down;
}

/** Counts the fills of a colour. */
static int fills_of(const MwuiNode *nodes, int count, uint32_t rgb) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        found += nodes[i].kind == MWUI_FILL && nodes[i].rgb == rgb;
    }
    return found;
}

/** Counts the pictures of a key, and gives the last of them. */
static int pictures_of(const MwuiNode *nodes, int count, const char *key, const MwuiNode **last) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (nodes[i].kind == MWUI_IMAGE && strcmp(nodes[i].text_key, key) == 0) {
            *last = &nodes[i];
            found++;
        }
    }
    return found;
}

/** A tile has its shape cut into it, and its light and its floor are brighter once it is picked. */
static void check_tile(void) {
    enum { GLOW = 0x74B84E };
    MwuiNode idle[STEEL_TILE_NODES], lit[STEEL_TILE_NODES];
    const MwuiNode *cut = nullptr, *bright = nullptr;
    SteelTile tile = {.cells = k_box, .shape = "ink/ui/0176", .shape_cells = {53, 22, 26, 10}, .glow = GLOW};
    const int count = SteelTile_Build(&tile, idle);
    tile.lit = true;
    Test_Check(count == STEEL_TILE_NODES && SteelTile_Build(&tile, lit) == count, "a tile has the same parts picked or not");
    Test_Check(pictures_of(idle, count, tile.shape, &cut) == 3 && pictures_of(lit, count, tile.shape, &bright) == 3,
               "the shape is cut with a light edge, a dark edge and a floor");
    Test_Check(cut->cells.x == tile.shape_cells.x && cut->rgb != bright->rgb, "the floor lies where the shape is and lights up");
    Test_Check(fills_of(lit, count, GLOW) == 1 && fills_of(idle, count, GLOW) == 0, "the light along the foot is full on the picked tile alone");
    Test_Check(SteelTile_Paint(STEEL_FACE_LIT).face != SteelTile_Paint(STEEL_FACE_IDLE).face, "and its steel is brighter");
    for (int i = 0; i < count; i++) {
        Test_Check(inside(idle[i].cells, k_box), "nothing leaves the tile");
    }
    tile.shape = nullptr;
    tile.glow = 0;
    Test_Check(SteelTile_Build(&tile, idle) == STEEL_PLATE_NODES, "a tile with no shape and no light is a plate");
    tile.cells.w = 0.5f;
    Test_Check(SteelTile_Build(&tile, idle) == 0, "and one with no room is nothing");
}

/** The frame runs once around the tile. */
static void check_frame(void) {
    MwuiNode frame[STEEL_FRAME_NODES];
    float area = 0.0f;
    SteelTile_BuildFrame(k_box, 0x5B8FC4, frame);
    for (int i = 0; i < STEEL_FRAME_NODES; i++) {
        Test_Check(inside(frame[i].cells, k_box) && frame[i].rgb == 0x5B8FC4, "a side of the frame lies on the tile");
        area += frame[i].cells.w * frame[i].cells.h;
    }
    const float side = frame[0].cells.h;
    Test_Check(fabsf(area - (k_box.w * k_box.h - (k_box.w - 2.0f * side) * (k_box.h - 2.0f * side))) < 1e-3f, "no two sides overlap");
}

/** A selector lights the choice alone, or every step up to it, and dims an arrow that leads nowhere. */
static void check_selector(void) {
    enum { RGB = 0xC8574B };
    MwuiNode nodes[STEEL_SELECTOR_NODES];
    const MwuiNode *left = nullptr, *right = nullptr;
    for (int chosen = 0; chosen < STEEL_SELECTOR_MOST; chosen++) {
        SteelSelector selector = {.cells = k_box, .word = "=SKIN", .rgb = RGB, .count = STEEL_SELECTOR_MOST, .chosen = chosen, .turns = true,
                                  .before = chosen > 0, .after = chosen + 1 < STEEL_SELECTOR_MOST};
        int count = SteelTile_BuildSelector(&selector, nodes);
        Test_Check(count == STEEL_SELECTOR_NODES && fills_of(nodes, count, RGB) == 1, "one light stands for one skin");
        Test_Check(pictures_of(nodes, count, UI_ART_INK_ARROW_LEFT, &left) == 1 && pictures_of(nodes, count, UI_ART_INK_ARROW_RIGHT, &right) == 1,
                   "it has an arrow on each side");
        Test_Check((left->alpha == 255) == selector.before && (right->alpha == 255) == selector.after, "an arrow that leads nowhere is dim");
        selector.fills = true;
        selector.turns = false;
        count = SteelTile_BuildSelector(&selector, nodes);
        Test_Check(count == STEEL_SELECTOR_NODES - 2 && fills_of(nodes, count, RGB) == chosen + 1, "the lights of a level count up");
        for (int i = 0; i < count; i++) {
            Test_Check(inside(nodes[i].cells, k_box), "nothing leaves the selector");
        }
    }
    SteelSelector wrong = {.cells = k_box, .word = "=", .count = STEEL_SELECTOR_MOST + 1};
    Test_Check(SteelTile_BuildSelector(&wrong, nodes) == 0, "more choices than it has lights are refused");
    wrong.count = 0;
    Test_Check(SteelTile_BuildSelector(&wrong, nodes) == 0, "and so is none");
    const MwuiCells before = SteelTile_ArrowZone(k_box, false), after = SteelTile_ArrowZone(k_box, true);
    Test_Check(inside(before, k_box) && inside(after, k_box) && before.x + before.w < after.x, "the two sides leave a middle");
}

/** Gives the way of a colour around the wheel in degrees and how strong it is. */
static float hue_of(uint32_t rgb, float *strength) {
    const float r = (float)(rgb >> 16U & 0xFFU), g = (float)(rgb >> 8U & 0xFFU), b = (float)(rgb & 0xFFU);
    const float most = fmaxf(r, fmaxf(g, b)), least = fminf(r, fminf(g, b));
    *strength = (most - least) / most;
    const float degrees = atan2f(1.7320508f * (g - b), 2.0f * r - g - b) * 57.29578f;
    return degrees < 0.0f ? degrees + 360.0f : degrees;
}

/** The four players stay red, green, blue and gold, none of them glaring, and white words stand on each plate. */
static void check_colours(void) {
    static const float hue[] = {5.0f, 145.0f, 210.0f, 40.0f};
    for (uint32_t seat = 0; seat < 8; seat++) {
        const SeatColours colours = Seat_Colours(seat);
        const uint32_t both[] = {colours.light, colours.plate};
        for (int i = 0; i < 2; i++) {
            float strength = 0.0f;
            const float way = hue_of(both[i], &strength);
            Test_Check(fabsf(remainderf(way - hue[seat % 4], 360.0f)) < 14.0f, "a player keeps its hue on lines and plates");
            Test_Check(strength > 0.4f && strength < 0.8f, "held back and still a colour");
        }
        Test_Check(Seat_Colours(seat + 4).light == colours.light, "the seats of a corner share it");
        const uint32_t plate = colours.plate;
        Test_Check((plate >> 16U & 0xFFU) < 140 && (plate >> 8U & 0xFFU) < 110 && (plate & 0xFFU) < 140, "a plate is deep enough for white words");
    }
}

/** The blink swells twice, the second time weaker, ends dark and does not depend on the step. */
static void check_blink(void) {
    static constexpr double STEP = 1.0 / 240.0;
    double left = PREVIEW_BLINK_SECONDS;
    float before = preview_blink_alpha(left), first = 0.0f, second = 0.0f;
    int swells = 0;
    bool rises = false;
    Test_Check(before == 0.0f, "it starts from the fighter as he is");
    while (left > 0.0) {
        left = preview_blink_step(left, STEP);
        const float now = preview_blink_alpha(left);
        Test_Check(now >= 0.0f && now <= PREVIEW_BLINK_ALPHA, "it stays in its range");
        swells += now > before && !rises;
        rises = now > before;
        float *most = swells < 2 ? &first : &second;
        *most = fmaxf(*most, now);
        before = now;
    }
    Test_Check(swells == 2 && first > 0.95f * PREVIEW_BLINK_ALPHA && second < 0.6f * first && second > 0.0f, "two swells, the second weaker");
    Test_Check(before == 0.0f && preview_blink_step(0.0, STEP) == 0.0 && preview_blink_alpha(-1.0) == 0.0f, "it ends and stays over");
    Test_Check(preview_blink_step(PREVIEW_BLINK_SECONDS, 10.0) == 0.0, "a long step ends it");
}

int main(void) {
    check_tile();
    check_frame();
    check_selector();
    check_colours();
    check_blink();
    return 0;
}

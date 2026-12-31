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
#include "../screens/team_look.h"
#include "../ui_text.h"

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

/** The border of a tile is eight parts of the left console at 1.4 cells a side, over its shape, in the order of the design. */
static void check_border(void) {
    static constexpr MwuiCells slot = {10.0f, 20.0f, 30.0f, 82.0f / 7.0f};
    static const struct {
        MwuiCells part, cells;
    } border[STEEL_BORDER_NODES] = {
        {{50, 11.5f, 32, 2}, {1.4f, 0, 27.2f, 1.8667f}},      {{50, 91.5f, 32, 2}, {1.4f, 9.8476f, 27.2f, 1.8667f}},
        {{14.5f, 13, 2, 79}, {0, 1.4f, 1.8667f, 8.9143f}},    {{81.5f, 13, 2, 79}, {28.1333f, 1.4f, 1.8667f, 8.9143f}},
        {{14.5f, 11.5f, 1.5f, 1.5f}, {0, 0, 1.4f, 1.4f}},     {{82, 11.5f, 1.5f, 1.5f}, {28.6f, 0, 1.4f, 1.4f}},
        {{14.5f, 92, 1.5f, 1.5f}, {0, 10.3143f, 1.4f, 1.4f}}, {{82, 92, 1.5f, 1.5f}, {28.6f, 10.3143f, 1.4f, 1.4f}}};
    MwuiNode nodes[STEEL_TILE_NODES];
    const SteelTile tile = {.cells = slot, .shape = "ink/ui/0176", .shape_cells = {13.8f, 21.557f, 22.4f, 8.6f}, .glow = 0x74B84E};
    const int count = SteelTile_Build(&tile, nodes);
    const MwuiNode *first = nodes + count - STEEL_BORDER_NODES;
    Test_Check(count == STEEL_TILE_NODES && strcmp(first[-1].text_key, tile.shape) == 0, "the border lies right over the shape");
    for (int i = 0; i < STEEL_BORDER_NODES; i++) {
        const MwuiNode *node = &first[i];
        const MwuiCells part = border[i].part, at = node->cells, want = border[i].cells;
        Test_Check(node->kind == MWUI_IMAGE && node->fit == MWUI_FIT_STRETCH && node->rgb == 0 &&
                       strcmp(node->text_key, UI_ART_CONSOLE_LEFT) == 0,
                   "a part of the border is the steel of the left console in its own colours");
        Test_Check(node->part.x == part.x && node->part.y == part.y && node->part.w == part.w && node->part.h == part.h,
                   "from its own place in the picture");
        Test_Check(fabsf(at.x - slot.x - want.x) < 1e-3f && fabsf(at.y - slot.y - want.y) < 1e-3f && fabsf(at.w - want.w) < 1e-3f &&
                       fabsf(at.h - want.h) < 1e-3f,
                   "at 1.4 cells a side");
        Test_Check(inside(at, slot), "nothing of the border leaves the tile");
    }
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
    Test_Check(pictures_of(idle, count, tile.shape, &cut) == 1 && pictures_of(lit, count, tile.shape, &bright) == 1,
               "the shape is drawn once, with no edge beside it");
    Test_Check(cut->cells.x == tile.shape_cells.x && cut->rgb != bright->rgb, "the floor lies where the shape is and lights up");
    Test_Check(fills_of(lit, count, GLOW) == 1 && fills_of(idle, count, GLOW) == 0, "the light along the foot is full on the picked tile alone");
    Test_Check(SteelTile_Paint(STEEL_FACE_LIT).face != SteelTile_Paint(STEEL_FACE_IDLE).face, "and its steel is brighter");
    for (int i = 0; i < count; i++) {
        Test_Check(inside(idle[i].cells, k_box), "nothing leaves the tile");
    }
    tile.shape = nullptr;
    tile.glow = 0;
    Test_Check(SteelTile_Build(&tile, idle) == STEEL_PLATE_NODES + STEEL_BORDER_NODES,
               "a tile with no shape and no light is a framed plate");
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

/** A selector has its word in white on a plate of black glass between two arrows, or room for a picture there. A name has no arrows. */
static void check_selector(void) {
    enum { ROW = 7, FACE = 0x08080A };
    static const char *const words[] = {"=EASY", nullptr};
    enum { WORDED_NODES = 4 };
    MwuiNode nodes[STEEL_SELECTOR_NODES];
    const MwuiNode *left = nullptr, *right = nullptr;
    for (int i = 0; i < 2; i++) {
        const SteelSelector selector = {.cells = k_box, .word = words[i], .row = ROW};
        const int count = SteelTile_BuildSelector(&selector, nodes);
        int labels = 0;
        Test_Check(count == WORDED_NODES - i, "the word is all that a picture takes the place of");
        Test_Check(pictures_of(nodes, count, UI_ART_INK_ARROW_LEFT, &left) == 1 && pictures_of(nodes, count, UI_ART_INK_ARROW_RIGHT, &right) == 1 &&
                       left->cells.x + left->cells.w < right->cells.x && left->turns_back == ROW && right->turns_back == 0 &&
                       left->turns_on == 0 && right->turns_on == ROW,
                   "it has an arrow on each side, the left one turns it back and the right one on");
        Test_Check(fills_of(nodes, count, FACE) == 1 && nodes[0].rgb == FACE && nodes[0].alpha == 179,
                   "on one plate the portrait shows through");
        for (int k = 0; k < count; k++) {
            Test_Check(inside(nodes[k].cells, k_box), "nothing leaves the selector");
            if (nodes[k].kind == MWUI_LABEL) {
                labels++;
                Test_Check(nodes[k].bank == UI_FONT_STYLE_THIN_WHITE, "the word is white");
                Test_Check(nodes[k].cells.x >= left->cells.x + left->cells.w && nodes[k].cells.x + nodes[k].cells.w <= right->cells.x,
                           "the word stands clear of the arrows");
            }
        }
        Test_Check(labels == 1 - i, "one word or none");
    }
    const MwuiCells middle = SteelTile_SelectorMiddle(k_box);
    Test_Check(inside(middle, k_box) && middle.w > 0.0f && middle.x >= left->cells.x + left->cells.w && middle.x + middle.w <= right->cells.x,
               "the ends with the arrows leave a middle");
    const SteelSelector name = {.cells = k_box, .word = "=JUGGERNAUT"};
    const int count = SteelTile_BuildSelector(&name, nodes);
    Test_Check(count == WORDED_NODES - 2 &&pictures_of(nodes, count, UI_ART_INK_ARROW_LEFT, &left) == 0 &&
                   pictures_of(nodes, count, UI_ART_INK_ARROW_RIGHT, &right) == 0 && fills_of(nodes, count, FACE) == 1,
               "a name stands on the same plate with no arrows");
}

/** Checks the numbered tiles of one selector: one per choice in order, the picked one lit in its frame. */
static void check_numbered(MwuiCells box, int tiles, int picked) {
    enum { ROW = 7, MARK = 0xAA8E34 };
    static const char *const numbers[STEEL_SELECTOR_TILES] = {"=1", "=2", "=3"};
    MwuiNode nodes[STEEL_SELECTOR_NODES];
    const SteelSelector selector = {.cells = box, .row = ROW, .count = tiles, .picked = picked, .mark = MARK};
    const int count = SteelTile_BuildSelector(&selector, nodes);
    const MwuiNode *left = nullptr, *right = nullptr;
    Test_Check(pictures_of(nodes, count, UI_ART_INK_ARROW_LEFT, &left) == 1 && pictures_of(nodes, count, UI_ART_INK_ARROW_RIGHT, &right) == 1,
               "the tiles stand between two arrows");
    const MwuiNode *label[STEEL_SELECTOR_TILES] = {0};
    int labels = 0;
    for (int i = 0; i < count; i++) {
        Test_Check(inside(nodes[i].cells, box), "nothing leaves the selector");
        if (nodes[i].kind == MWUI_LABEL) {
            Test_Check(labels < tiles && strcmp(nodes[i].text_key, numbers[labels]) == 0, "each tile has its number, in order");
            label[labels++] = &nodes[i];
        }
    }
    Test_Check(labels == tiles, "one tile for each skin");
    const MwuiNode *steel = nullptr;
    Test_Check(pictures_of(nodes, count, UI_ART_CONSOLE_LEFT, &steel) == 0, "a numbered tile is a plain plate with no border");
    for (int i = 0; i < tiles; i++) {
        const MwuiCells at = label[i]->cells;
        Test_Check(at.x >= left->cells.x + left->cells.w && at.x + at.w <= right->cells.x, "a tile stands clear of the arrows");
        Test_Check(i == 0 || label[i - 1]->cells.x + label[i - 1]->cells.w < at.x, "the tiles stand apart from left to right");
    }
    Test_Check(fills_of(nodes, count, SteelTile_Paint(STEEL_FACE_LIT).face) == 1 &&
                   fills_of(nodes, count, SteelTile_Paint(STEEL_FACE_IDLE).face) == tiles - 1,
               "one tile is lit");
    Test_Check(fills_of(nodes, count, MARK) == STEEL_FRAME_NODES, "with one frame in the colour of the player");
    int framed = 0;
    for (int i = 0; i < count; i++) {
        framed += nodes[i].kind == MWUI_FILL && nodes[i].rgb == MARK && inside(nodes[i].cells, label[picked]->cells);
    }
    Test_Check(framed == STEEL_FRAME_NODES, "the frame lies on the picked tile");
}

/** A selector of skins shows a numbered tile for each, narrower in a narrow window, and refuses what it cannot show. */
static void check_numbers(void) {
    static constexpr MwuiCells wide = {50.0f, 20.0f, 68.0f, 13.0f}, slim = {50.0f, 20.0f, 33.0f, 13.0f};
    for (int tiles = 1; tiles <= STEEL_SELECTOR_TILES; tiles++) {
        for (int picked = 0; picked < tiles; picked++) {
            check_numbered(wide, tiles, picked);
            check_numbered(slim, tiles, picked);
        }
    }
    MwuiNode nodes[STEEL_SELECTOR_NODES];
    SteelSelector selector = {.cells = wide, .row = 1, .count = STEEL_SELECTOR_TILES};
    Test_Check(SteelTile_BuildSelector(&selector, nodes) == STEEL_SELECTOR_NODES, "the most tiles fill the most nodes");
    selector.picked = STEEL_SELECTOR_TILES;
    Test_Check(SteelTile_BuildSelector(&selector, nodes) == 0, "a picked tile past the last is refused");
    selector.picked = -1;
    Test_Check(SteelTile_BuildSelector(&selector, nodes) == 0, "and one before the first");
    selector.picked = 0;
    selector.word = "=EASY";
    Test_Check(SteelTile_BuildSelector(&selector, nodes) == 0, "and a word beside the tiles");
    selector.word = nullptr;
    selector.count = STEEL_SELECTOR_TILES + 1;
    Test_Check(SteelTile_BuildSelector(&selector, nodes) == 0, "and more tiles than it holds");
}

/** Gives the way of a colour around the wheel in degrees and how strong it is. */
static float hue_of(uint32_t rgb, float *strength) {
    const float r = (float)(rgb >> 16U & 0xFFU), g = (float)(rgb >> 8U & 0xFFU), b = (float)(rgb & 0xFFU);
    const float most = fmaxf(r, fmaxf(g, b)), least = fminf(r, fminf(g, b));
    *strength = (most - least) / most;
    const float degrees = atan2f(1.7320508f * (g - b), 2.0f * r - g - b) * 57.29578f;
    return degrees < 0.0f ? degrees + 360.0f : degrees;
}

/** The four players stay red, green, blue and gold, and neither they nor the teams glare. */
static void check_colours(void) {
    static const float hue[] = {5.0f, 145.0f, 214.0f, 46.0f};
    for (uint32_t seat = 0; seat < 8; seat++) {
        float strength = 0.0f;
        const float way = hue_of(Seat_Colour(seat), &strength);
        Test_Check(fabsf(remainderf(way - hue[seat % 4], 360.0f)) < 14.0f, "a player keeps its hue");
        Test_Check(strength > 0.4f && strength < 0.8f, "held back and still a colour");
        Test_Check(Seat_Colour(seat + 4) == Seat_Colour(seat), "the seats of a corner share it");
    }
    for (uint32_t team = 0; team < TEAM_LOOK_MOST; team++) {
        float strength = 0.0f;
        const TeamLook look = Team_Look(team);
        (void)hue_of(look.rgb, &strength);
        Test_Check(strength < 0.8f && (look.sign != nullptr) == (team < TEAM_LOOK_EMBLEMS), "no team glares, and the first five have a sign");
        for (uint32_t other = 0; other < team; other++) {
            Test_Check(Team_Look(other).rgb != look.rgb, "no two teams share a colour");
        }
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
    check_border();
    check_tile();
    check_frame();
    check_selector();
    check_numbers();
    check_colours();
    check_blink();
    return 0;
}

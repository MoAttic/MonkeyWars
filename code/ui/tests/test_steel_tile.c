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

/** A name stands in white on a plate of black glass the portrait shows through, and a plate with no word has room for a picture. */
static void check_name(void) {
    enum { FACE = 0x08080A };
    MwuiNode nodes[STEEL_NAME_NODES];
    const int count = SteelTile_BuildName(k_box, "=JUGGERNAUT", nodes);
    Test_Check(count == STEEL_NAME_NODES && fills_of(nodes, count, FACE) == 1 && nodes[0].alpha == 179, "a name has one plate");
    Test_Check(nodes[1].kind == MWUI_LABEL && nodes[1].bank == UI_FONT_STYLE_THIN_WHITE && inside(nodes[1].cells, k_box), "and one word in white on it");
    Test_Check(SteelTile_BuildName(k_box, nullptr, nodes) == 1 && fills_of(nodes, 1, FACE) == 1, "a plate for a picture has no word");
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
    check_name();
    check_colours();
    check_blink();
    return 0;
}

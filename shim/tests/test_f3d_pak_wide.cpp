// SPDX-License-Identifier: GPL-3.0-or-later
// The Controller Pak page placed for a wide window (f3d_pak_wide.h): which pages it is for, how far the wood grows,
// and where each part of the page the game tags goes (n64c_pak_part.h). The boxes are the ones owner 19 draws in the
// 284x222 frame (read from a real frame): rock strips, the gradient panel, scanline strips, the bar's two halves, the
// well, and the four quarters' words.
#include "../fast3d/f3d_fit.h"
#include "../fast3d/f3d_menu_theme.h"
#include "../fast3d/f3d_pak_wide.h"
#include <cmath>
#include <cstdio>
#include <vector>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); } } while (0)
static bool near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) <= eps; }

using namespace N64c;
// The archive owners of the Controller Pak page and its dialog, as the screen registry lists them.
enum { kPakPageScreen = 19, kPakDialogScreen = 29 };
// 16:9 over 4:3
static const float kWide = (16.0f / 9.0f) / (4.0f / 3.0f);

static void pages_and_extent()
{
    CHECK(IsControllerPakOwner(19) && IsControllerPakOwner(29));
    CHECK(!IsControllerPakOwner(3) && !IsControllerPakOwner(20020) && !IsControllerPakOwner(-1));
    CHECK(PakWideActive(true, true, true, true, 19));
    CHECK(PakWideActive(true, true, true, true, 29));
    CHECK(!PakWideActive(false, true, true, true, 19)); // the original edition
    CHECK(!PakWideActive(true, false, true, true, 19)); // a 4:3 window
    CHECK(!PakWideActive(true, true, false, true, 19)); // stale rock surface outside a menu
    CHECK(!PakWideActive(true, true, true, false, 19)); // no rock behind the page
    CHECK(!PakWideActive(true, true, true, false, 29)); // boot ACCESSING CONTROLLER PAK on black
    CHECK(!PakWideActive(true, true, true, true, 3));
    // MenuFrontendPage(N64C_MENU_MAIN, false) is true for WideFill, but a Controller Pak dialog on black
    // with no rock must never activate 4-quarter PakWide.
    CHECK(MenuFrontendPage(N64C_MENU_MAIN, false));
    CHECK(!PakWideActive(true, true, MenuFrontendPage(N64C_MENU_MAIN, false), false, kPakDialogScreen));
    CHECK(!PakWideActive(true, true, MenuFrontendPage(N64C_MENU_MAIN, false), false, kPakPageScreen));
    CHECK(PakWideActive(true, true, MenuFrontendPage(N64C_MENU_MAIN, true), true, kPakPageScreen));
    CHECK(PakWideActive(true, true, MenuFrontendPage(N64C_MENU_MAIN, true), true, kPakDialogScreen));
    CHECK(near(PakExtend(1.0f), 0.0f) && near(PakExtend(0.8f), 0.0f));
    CHECK(near(PakExtend(kWide), 142.0f * (kWide - 1.0f)));
    // Measured on 1920x1080: each side of the wood grows 240 px past the frame, 5.07 px to a surface pixel.
    CHECK(std::fabs(PakExtend(kWide) * 1440.0f / 284.0f - 240.0f) < 0.5f);
}

// The slots of the page root's children and of the strip group name each part (the dump of owner 19: 14 children, the
// seventh a group of 52 strips).
static void slots_name_parts()
{
    CHECK(n64c_pak_page_part(1, 0) == N64C_PAK_PANEL && n64c_pak_page_part(5, 0) == N64C_PAK_PANEL &&
          n64c_pak_page_part(6, 0) == N64C_PAK_PANEL);
    CHECK(n64c_pak_page_part(3, 0) == N64C_PAK_INSET && n64c_pak_page_part(4, 0) == N64C_PAK_ROCK);
    CHECK(n64c_pak_page_part(9, 0) == N64C_PAK_CENTRE);
    CHECK(n64c_pak_page_part(12, 0) == N64C_PAK_BAR_LEFT && n64c_pak_page_part(13, 0) == N64C_PAK_BAR_RIGHT);
    for (unsigned slot : {0u, 2u, 8u, 10u, 11u}) CHECK(n64c_pak_page_part(slot, 0) == N64C_PAK_NONE);
    CHECK(n64c_pak_page_part(14, 0) == N64C_PAK_NONE);
    // The strip group: two well sides, five strips across the top, the right column of thirteen, five across the
    // bottom, the well's fourteen, the left column of thirteen.
    CHECK(n64c_pak_strip_part(0) == N64C_PAK_WELL_SIDE && n64c_pak_strip_part(1) == N64C_PAK_WELL_SIDE);
    CHECK(n64c_pak_strip_part(2) == N64C_PAK_SCAN_TOP);
    for (unsigned s = 3; s < 7; ++s) CHECK(n64c_pak_strip_part(s) == N64C_PAK_SCAN_FULL);
    for (unsigned s = 7; s < 20; ++s) CHECK(n64c_pak_strip_part(s) == N64C_PAK_SCAN_RIGHT);
    for (unsigned s = 20; s < 24; ++s) CHECK(n64c_pak_strip_part(s) == N64C_PAK_SCAN_FULL);
    CHECK(n64c_pak_strip_part(24) == N64C_PAK_SCAN_BOTTOM);
    for (unsigned s = 25; s < 39; ++s) CHECK(n64c_pak_strip_part(s) == N64C_PAK_SCAN_WELL);
    for (unsigned s = 39; s < 52; ++s) CHECK(n64c_pak_strip_part(s) == N64C_PAK_SCAN_LEFT);
    CHECK(n64c_pak_strip_part(52) == N64C_PAK_NONE);
    CHECK(n64c_pak_page_part(N64C_PAK_STRIP_SLOT, 40) == N64C_PAK_SCAN_LEFT);
    // A quarter's part is its seat's.
    for (int seat = 0; seat < 4; ++seat) CHECK(n64c_pak_part_is_quarter(n64c_pak_seat_part(seat)));
    CHECK(n64c_pak_seat_part(-1) == N64C_PAK_NONE && n64c_pak_seat_part(4) == N64C_PAK_NONE);
    CHECK(!n64c_pak_part_is_quarter(N64C_PAK_CENTRE) && !n64c_pak_part_is_quarter(N64C_PAK_NONE));
}

static void panel_and_strips()
{
    const float e = PakExtend(kWide);
    float x = 0.0f, y = 18.0f;
    PakPanelPoint(x, y, e);
    CHECK(near(x, -e) && near(y, 0.0f));
    x = 281.9f; y = 201.0f; // a panel half ends a hair short of the frame's edge
    PakPanelPoint(x, y, e);
    CHECK(near(x, 284.0f + e) && near(y, kPakWoodBottom) && kPakWoodBottom > 222.0f);
    x = 120.0f; y = 109.0f; // the seam between the halves stays
    PakPanelPoint(x, y, e);
    CHECK(near(x, 120.0f) && near(y, 109.0f));

    // The rock and its inset stay as drawn, so does a draw that is no part.
    for (N64cPakPart part : {N64C_PAK_ROCK, N64C_PAK_INSET, N64C_PAK_NONE, N64C_PAK_PANEL})
        CHECK(!PakPlaceRect({0, 18, 284, 24}, part, e).Moved({0, 18, 284, 24}));
    const auto top = PakPlaceRect({1, 18, 282, 26}, N64C_PAK_SCAN_TOP, e);
    CHECK(near(top.box.x0, -e) && near(top.box.x1, 284.0f + e) && top.copies_up == 3 && top.copies_down == 0);
    const auto mid = PakPlaceRect({1, 90, 282, 98}, N64C_PAK_SCAN_FULL, e);
    CHECK(near(mid.box.x0, -e) && near(mid.box.x1, 284.0f + e) && mid.copies_up == 0 && mid.copies_down == 0);
    const auto bottom = PakPlaceRect({1, 194, 282, 202}, N64C_PAK_SCAN_BOTTOM, e);
    CHECK(bottom.copies_down == 3 && bottom.copies_up == 0);
    const auto left = PakPlaceRect({4, 66, 94, 74}, N64C_PAK_SCAN_LEFT, e);
    CHECK(near(left.box.x0, -e) && near(left.box.x1, 94.0f));
    const auto right = PakPlaceRect({192, 66, 282, 74}, N64C_PAK_SCAN_RIGHT, e);
    CHECK(near(right.box.x0, 192.0f) && near(right.box.x1, 284.0f + e));
    const auto well = PakPlaceRect({114, 90, 172, 98}, N64C_PAK_SCAN_WELL, e);
    CHECK(near(well.box.x0, 114.0f) && near(well.box.y0, 90.0f + kPakDrop));
    const auto side = PakPlaceRect({92, 54, 114, 138}, N64C_PAK_WELL_SIDE, e);
    CHECK(near(side.box.x0, 92.0f) && near(side.box.y0, 54.0f + kPakDrop));
}

static void bar_halves()
{
    const float e = PakExtend(kWide);
    const PakBox lb{0, 100, 148, 112}, rb{138, 100, 288, 112};
    const auto l = PakPlaceRect(lb, N64C_PAK_BAR_LEFT, e);
    CHECK(l.pieces == 3 && near(l.box.y0, 100.0f + kPakDrop));
    CHECK(near(l.piece[0].dst0, -e));                 // the dark outer end sits at the screen's edge
    CHECK(near(l.piece[0].dst1 - l.piece[0].dst0, l.piece[0].src1 - l.piece[0].src0)); // and keeps its size
    CHECK(near(l.piece[1].dst0, l.piece[0].dst1));    // the plain run follows it
    CHECK(near(l.piece[1].dst1 - l.piece[1].dst0, l.piece[1].src1 - l.piece[1].src0 + e)); // and only it grows
    CHECK(near(l.piece[2].dst0, l.piece[1].dst1) && near(l.piece[2].dst0, l.piece[2].src0) && near(l.piece[2].dst1, 148.0f));
    const auto r = PakPlaceRect(rb, N64C_PAK_BAR_RIGHT, e);
    CHECK(r.pieces == 3 && near(r.piece[0].dst1, 288.0f + e));
    CHECK(near(r.piece[1].dst1, r.piece[0].dst0) && near(r.piece[2].dst1, r.piece[1].dst0));
    CHECK(near(r.piece[2].dst0, 138.0f) && near(r.piece[2].src0, 138.0f));
    CHECK(near(r.piece[1].dst1 - r.piece[1].dst0, r.piece[1].src1 - r.piece[1].src0 + e));
    // The left half's sources run on from one piece to the next, the right half's run back.
    CHECK(near(l.piece[0].src1, l.piece[1].src0) && near(l.piece[1].src1, l.piece[2].src0));
    CHECK(near(r.piece[0].src0, r.piece[1].src1) && near(r.piece[1].src0, r.piece[2].src1));
    // The half's last short stripe (the cartridge draws the bar in 12 row stripes) is cut the same way.
    CHECK(PakPlaceRect({0, 160, 148, 166}, N64C_PAK_BAR_LEFT, e).pieces == 3);
}

static void quarters()
{
    const float e = PakExtend(kWide);
    const PakBox ul{31, 57, 38, 63}, ur{233, 23, 237, 28}, ll{31, 162, 38, 168}, lr{262, 162, 268, 168};
    const auto a = PakPlaceRect(ul, N64C_PAK_QUARTER_0, e);
    CHECK(near(a.box.x0, ul.x0 - e / 2) && near(a.box.y0, ul.y0 - kPakUpperUp));
    const auto b = PakPlaceRect(ur, N64C_PAK_QUARTER_1, e);
    CHECK(near(b.box.x0, ur.x0 + e / 2) && near(b.box.y0, ur.y0 - kPakUpperUp));
    const auto c = PakPlaceRect(ll, N64C_PAK_QUARTER_2, e);
    CHECK(near(c.box.x0, ll.x0 - e / 2) && near(c.box.y0, ll.y0 + kPakLowerDown));
    const auto d = PakPlaceRect(lr, N64C_PAK_QUARTER_3, e);
    CHECK(near(d.box.x0, lr.x0 + e / 2) && near(d.box.y0, lr.y0 + kPakLowerDown));
    CHECK(near(a.box.Width(), ul.Width()) && near(d.box.Height(), lr.Height())); // words keep their size
    // The same box in any quarter's place moves by that quarter's part alone, wherever the box lies.
    const PakBox middle{120, 70, 130, 76};
    CHECK(near(PakPlaceRect(middle, N64C_PAK_QUARTER_0, e).box.x0, middle.x0 - e / 2));
    CHECK(near(PakPlaceRect(middle, N64C_PAK_QUARTER_3, e).box.x0, middle.x0 + e / 2));
    // Vertical layout measures on 1080 rows, within a pixel.
    CHECK(std::fabs(kPakUpperUp * kPakRowPx - 27.0f) < 0.01f);
    CHECK(std::fabs(kPakLowerDown * kPakRowPx - 72.0f) < 0.01f && std::fabs(kPakDrop * kPakRowPx - 9.0f) < 0.01f);
    // The centre well's words drop with the bar.
    const auto m = PakPlaceRect({120, 70, 130, 76}, N64C_PAK_CENTRE, e);
    CHECK(near(m.box.x0, 120.0f) && near(m.box.y0, 70.0f + kPakDrop));
    // The native prompts take the same shift from the same function.
    float dx, dy;
    CHECK(n64c_pak_part_shift(N64C_PAK_QUARTER_0, e, &dx, &dy) && near(dx, -e / 2) && near(dy, -kPakUpperUp));
    CHECK(n64c_pak_part_shift(N64C_PAK_CENTRE, e, &dx, &dy) && near(dx, 0.0f) && near(dy, kPakDrop));
    CHECK(!n64c_pak_part_shift(N64C_PAK_ROCK, e, &dx, &dy) && dx == 0.0f && dy == 0.0f);
}

// A profile row of a quarter: its slot box is a flat colour quad the game draws as two triangles, its word a texture
// rectangle right of it (the 4:3 frame of 1.0.3+302 shows the box at 241 to 275 and "<EMPTY>" from 294 on 1440 columns,
// 5.07 columns to a surface pixel). On a wide window both take the quarter's one move, so the box stays left of the
// word with the gap it had and never lands on its letters.
static void slot_boxes_follow_words()
{
    const float e = PakExtend(kWide);
    const PakBox slot{47.5f, 51.3f, 54.2f, 57.0f}, word{58.0f, 52.5f, 85.6f, 56.0f};
    for (N64cPakPart part : {N64C_PAK_QUARTER_0, N64C_PAK_QUARTER_1, N64C_PAK_QUARTER_2, N64C_PAK_QUARTER_3,
                             N64C_PAK_CENTRE}) {
        const PakBox moved = PakPlaceRect(word, part, e).box;
        float x0 = slot.x0, y0 = slot.y0, x1 = slot.x1, y1 = slot.y1;
        CHECK(PakPlacePoint(x0, y0, part, e) && PakPlacePoint(x1, y1, part, e));
        CHECK(near(x0 - slot.x0, moved.x0 - word.x0) && near(y0 - slot.y0, moved.y0 - word.y0));
        CHECK(near(x1 - x0, slot.Width()) && near(y1 - y0, slot.Height())); // the box keeps its size
        CHECK(x1 < moved.x0 && near(moved.x0 - x1, word.x0 - slot.x1));      // and its gap to the word
    }
    // A panel point goes to the screen's edges as PakPanelPoint puts it.
    float px = 0.0f, py = 18.0f, qx = 0.0f, qy = 18.0f;
    CHECK(PakPlacePoint(px, py, N64C_PAK_PANEL, e));
    PakPanelPoint(qx, qy, e);
    CHECK(near(px, qx) && near(py, qy));
    // A point of the rock, its inset, a strip, a bar half or no part stays as drawn: those are rectangles alone.
    for (N64cPakPart part : {N64C_PAK_NONE, N64C_PAK_ROCK, N64C_PAK_INSET, N64C_PAK_SCAN_FULL, N64C_PAK_SCAN_LEFT,
                             N64C_PAK_BAR_LEFT, N64C_PAK_BAR_RIGHT}) {
        float x = 47.5f, y = 51.3f;
        CHECK(!PakPlacePoint(x, y, part, e) && x == 47.5f && y == 51.3f);
    }
}

static void bottom_reaches_surface_bottom()
{
    const float e = PakExtend(kWide);
    float x = 10.0f, y = 205.0f;
    PakPanelPoint(x, y, e);
    CHECK(y >= kPakHeight);
    for (float y1 : {201.0f, 202.0f, 205.0f, 210.0f}) {
        const float h = 8.0f;
        const auto p = PakPlaceRect({1, y1 - h, 282, y1}, N64C_PAK_SCAN_BOTTOM, e);
        CHECK(p.box.y1 + p.copies_down * h >= kPakHeight);
    }
    // Strips already at or beyond the vertical edges never report negative copy counts.
    CHECK(PakPlaceRect({1, -4.0f, 282, 4.0f}, N64C_PAK_SCAN_TOP, e).copies_up == 0);
    CHECK(PakPlaceRect({1, 224.0f, 282, 232.0f}, N64C_PAK_SCAN_BOTTOM, e).copies_down == 0);
}

static bool boxes_overlap(const PakBox& a, const PakBox& b)
{
    return a.x0 < b.x1 - 0.01f && b.x0 < a.x1 - 0.01f && a.y0 < b.y1 - 0.01f && b.y0 < a.y1 - 0.01f;
}

static float aspect_k_for_window(uint32_t w, uint32_t h)
{
    const FitSize fit = FitRenderSize(w, h);
    return ((float)fit.width / (float)fit.height) / (4.0f / 3.0f);
}

static PakBox placed_tri_box(const PakBox& b, N64cPakPart part, float e)
{
    float x0 = b.x0, y0 = b.y0, x1 = b.x1, y1 = b.y1;
    PakPlacePoint(x0, y0, part, e);
    PakPlacePoint(x1, y1, part, e);
    return {x0, y0, x1, y1};
}

// Portrait 9:16 (including widths not divisible by 4 where FitRenderSize truncates height) and 4:3 windows must never
// trigger widescreen quarter shifts, bar splits, or panel stretching.
static void portrait_and_four_three_stay_unshifted()
{
    struct Window {
        uint32_t w, h;
    };
    const Window narrow[] = {
        {1440, 1080}, {1001, 750}, {640, 480},    // 4:3 (exact and odd width)
        {1080, 1920}, {1081, 1920}, {720, 1280},  // 9:16 portrait (exact and odd width)
        {375, 812},   {390, 844},   {411, 891},   // common phone portrait sizes
        {853, 1537},
    };
    const PakBox sample{31.0f, 57.0f, 85.0f, 63.0f};
    for (const auto& win : narrow) {
        const float k = aspect_k_for_window(win.w, win.h);
        const float e = PakExtend(k);
        CHECK(e == 0.0f);
        for (int p = N64C_PAK_NONE; p < N64C_PAK_COUNT; ++p) {
            const auto part = (N64cPakPart)p;
            float dx = 99.0f, dy = 99.0f;
            CHECK(!n64c_pak_part_shift(part, e, &dx, &dy) && dx == 0.0f && dy == 0.0f);
            CHECK(!PakPlaceRect(sample, part, e).Moved(sample));
            float x = 0.0f, y = 18.0f;
            CHECK(!PakPlacePoint(x, y, part, e) && x == 0.0f && y == 18.0f);
        }
    }
}

// During the 4-frame open/close bar slide, each bar half is clipped narrower than kPakBarEnd + kPakBarRun.
// Every emitted piece or translated box must stay non-inverted with in-range source UVs on 16:9 and 21:9.
static void bar_slide_never_inverts_or_extrapolates()
{
    const float aspects[] = {
        aspect_k_for_window(1920, 1080), // 16:9
        aspect_k_for_window(2400, 1080), // 20:9 ultrawide
        aspect_k_for_window(2560, 1080), // 21:9
        aspect_k_for_window(3440, 1440), // 21:9
        aspect_k_for_window(3840, 1080), // 32:9 full widescreen
    };
    for (float k : aspects) {
        const float e = PakExtend(k);
        CHECK(e > 0.0f);
        for (float w : {12.0f, 37.0f, 51.0f, 74.0f, 75.0f, 111.0f, 148.0f}) {
            const PakBox lb{0.0f, 100.0f, w, 112.0f};
            const auto l = PakPlaceRect(lb, N64C_PAK_BAR_LEFT, e);
            if (l.pieces > 0) {
                for (int i = 0; i < l.pieces; ++i) {
                    CHECK(l.piece[i].dst0 < l.piece[i].dst1);
                    CHECK(l.piece[i].src0 < l.piece[i].src1);
                    CHECK(l.piece[i].src0 >= lb.x0 - 0.01f && l.piece[i].src1 <= lb.x1 + 0.01f);
                }
            } else {
                CHECK(l.box.x0 < l.box.x1 && near(l.box.Width(), lb.Width()));
            }
            const PakBox rb{288.0f - w, 100.0f, 288.0f, 112.0f};
            const auto r = PakPlaceRect(rb, N64C_PAK_BAR_RIGHT, e);
            if (r.pieces > 0) {
                for (int i = 0; i < r.pieces; ++i) {
                    CHECK(r.piece[i].dst0 < r.piece[i].dst1);
                    CHECK(r.piece[i].src0 < r.piece[i].src1);
                    CHECK(r.piece[i].src0 >= rb.x0 - 0.01f && r.piece[i].src1 <= rb.x1 + 0.01f);
                }
            } else {
                CHECK(r.box.x0 < r.box.x1 && near(r.box.Width(), rb.Width()));
            }
        }
    }
}

// All six Controller Pak screen states (boot with pak, no pak, full pak, damaged pak, profile select, pause),
// 1 to 4 active players, across 4:3, 16:9, 21:9 ultrawide, and 9:16 portrait: zero overlapping bounding boxes
// and clean triangle slot box alignment left of each row's label.
static void all_states_players_and_aspects_non_overlapping()
{
    struct AspectCase {
        uint32_t w, h;
        bool expect_wide;
    };
    const AspectCase aspects[] = {
        {1440, 1080, false}, // 4:3
        {1920, 1080, true},  // 16:9
        {2400, 1080, true},  // 20:9 ultrawide
        {2560, 1080, true},  // 21:9 ultrawide
        {3440, 1440, true},  // 21:9 ultrawide
        {3840, 1080, true},  // 32:9 full widescreen
        {1080, 1920, false}, // 9:16 portrait
        {390, 844, false},   // 9:16 phone portrait
    };
    struct ScreenState {
        unsigned context;
        int owner;
        bool rock_drawn;
        bool expect_pak_wide;
    };
    const ScreenState states[] = {
        {N64C_MENU_MAIN, kPakDialogScreen, false, false},  // boot with pak (ACCESSING on black)
        {N64C_MENU_MAIN, kPakPageScreen, true, true},      // boot with fresh pak (CREATE PLAYER?)
        {N64C_MENU_MAIN, kPakDialogScreen, false, false},  // no pak (boot dialog on black)
        {N64C_MENU_MAIN, kPakPageScreen, true, true},      // no pak (NO CONTROLLER PAK FOUND)
        {N64C_MENU_MAIN, kPakPageScreen, true, true},      // full pak (note management list)
        {N64C_MENU_MAIN, kPakPageScreen, true, true},      // damaged pak (repair dialog)
        {N64C_MENU_MAIN, kPakPageScreen, true, true},      // profile select (1 to 4 players)
        {N64C_MENU_PAUSE, kPakDialogScreen, false, false}, // pause menu over live match
        {N64C_MENU_PAUSE, kPakDialogScreen, true, true},   // pause menu over trial rock
    };

    // Native 4:3 quarter origins in the 284x222 frame (left x in [12, 88], right x in [196, 272],
    // upper y in [22, 92], lower y in [122, 192], centre well x in [92, 192] y in [54, 166], bar y in [100, 112]).
    const float qx[4] = {12.0f, 196.0f, 12.0f, 196.0f};
    const float qy[4] = {22.0f, 22.0f, 122.0f, 122.0f};

    for (const auto& ac : aspects) {
        const float k = aspect_k_for_window(ac.w, ac.h);
        const float raw_e = PakExtend(k);
        CHECK((raw_e > 0.0f) == ac.expect_wide);

        for (const auto& st : states) {
            const bool menu_page = MenuFrontendPage(st.context, st.rock_drawn);
            // PakWide stays disabled when native menu widening is off regardless of state or aspect.
            CHECK(!PakWideActive(false, true, menu_page, st.rock_drawn, st.owner));
            const bool active = PakWideActive(true, true, menu_page, st.rock_drawn, st.owner);
            CHECK(active == st.expect_pak_wide);
            const float e = active ? raw_e : 0.0f;

            // Centre well and horizontal bar placed for this state and aspect.
            const PakBox well = PakPlaceRect({92.0f, 54.0f, 192.0f, 166.0f}, N64C_PAK_WELL_SIDE, e).box;
            const PakBox bar_l_box{0.0f, 100.0f, 148.0f, 112.0f};
            const PakBox bar_r_box{138.0f, 100.0f, 288.0f, 112.0f};
            const auto bar_l = PakPlaceRect(bar_l_box, N64C_PAK_BAR_LEFT, e);
            const auto bar_r = PakPlaceRect(bar_r_box, N64C_PAK_BAR_RIGHT, e);
            const PakBox bar_band{-e, bar_l.box.y0, kPakWidth + e, bar_l.box.y1};
            CHECK(near(bar_l.box.y0, bar_r.box.y0) && near(bar_l.box.y1, bar_r.box.y1));

            for (int players = 1; players <= 4; ++players) {
                std::vector<PakBox> quarter_bounds;
                for (int seat = 0; seat < players; ++seat) {
                    const N64cPakPart part = n64c_pak_seat_part(seat);
                    const PakBox header = PakPlaceRect({qx[seat], qy[seat], qx[seat] + 74.0f, qy[seat] + 9.0f}, part, e).box;
                    std::vector<PakBox> items;
                    items.push_back(header);

                    // Four profile/note rows: each has a triangle slot box left of its rectangle label.
                    for (int row = 0; row < 4; ++row) {
                        const float ry = qy[seat] + 14.0f + row * 12.0f;
                        const PakBox raw_slot{qx[seat], ry, qx[seat] + 6.7f, ry + 5.7f};
                        const PakBox raw_word{qx[seat] + 10.5f, ry + 1.0f, qx[seat] + 68.0f, ry + 6.5f};
                        const PakBox slot = placed_tri_box(raw_slot, part, e);
                        const PakBox word = PakPlaceRect(raw_word, part, e).box;
                        CHECK(near(slot.Width(), raw_slot.Width()) && near(slot.Height(), raw_slot.Height()));
                        CHECK(slot.x1 < word.x0 && near(word.x0 - slot.x1, raw_word.x0 - raw_slot.x1));
                        CHECK(!boxes_overlap(slot, word));
                        items.push_back(slot);
                        items.push_back(word);
                    }

                    // Every item within the quarter is pairwise non-overlapping and within visible screen bounds,
                    // and clears both the centre well and horizontal grey bar.
                    PakBox qb = items[0];
                    for (size_t i = 0; i < items.size(); ++i) {
                        CHECK(items[i].x0 >= -e - 0.01f && items[i].x1 <= kPakWidth + e + 0.01f);
                        CHECK(items[i].y0 >= 0.0f && items[i].y1 <= kPakHeight);
                        CHECK(!boxes_overlap(items[i], well));
                        CHECK(!boxes_overlap(items[i], bar_band));
                        for (size_t j = i + 1; j < items.size(); ++j)
                            CHECK(!boxes_overlap(items[i], items[j]));
                        qb.x0 = std::min(qb.x0, items[i].x0);
                        qb.y0 = std::min(qb.y0, items[i].y0);
                        qb.x1 = std::max(qb.x1, items[i].x1);
                        qb.y1 = std::max(qb.y1, items[i].y1);
                    }
                    quarter_bounds.push_back(qb);
                }
                // All active player quarters are pairwise non-overlapping.
                for (size_t i = 0; i < quarter_bounds.size(); ++i)
                    for (size_t j = i + 1; j < quarter_bounds.size(); ++j)
                        CHECK(!boxes_overlap(quarter_bounds[i], quarter_bounds[j]));
            }
        }
    }
}

struct ScissorArea {
    int16_t x, y;
    uint32_t width, height;
};

// The S21 v1.0.1 capture (p9_02 to p9_05, 2400x1080) shows the Quarter 0 prompt (NO RAGE WARS PLAYERS DETECTED.,
// CREATE PLAYER?, YES and NO, or YOU WILL BE UNABLE TO SAVE YOUR PROGRESS) filling the upper left quarter from native
// row 26 to row 90. The cartridge puts both upper quarters on the same rows, so on a wide window they take one lift, and
// the prompt sits balanced in the upper wood band, from the wood's top to the dropped bar, on 4:3, 16:9, 20:9 and 21:9.
static void upper_quarter_prompt_balanced()
{
    const PakBox prompt{12.0f, 26.0f, 88.0f, 90.0f};
    const PakBox bar_l{0.0f, 100.0f, 148.0f, 112.0f};
    const uint32_t windows[][2] = {{1440, 1080}, {1920, 1080}, {2400, 1080}, {2560, 1080}, {3440, 1440}};
    for (const auto& win : windows) {
        const float e = PakExtend(aspect_k_for_window(win[0], win[1]));
        float dx0, dy0, dx1, dy1;
        const bool moved0 = n64c_pak_part_shift(N64C_PAK_QUARTER_0, e, &dx0, &dy0);
        const bool moved1 = n64c_pak_part_shift(N64C_PAK_QUARTER_1, e, &dx1, &dy1);
        CHECK(moved0 == moved1 && near(dy0, dy1));
        const PakBox placed = PakPlaceRect(prompt, N64C_PAK_QUARTER_0, e).box;
        const PakBox bar = PakPlaceRect(bar_l, N64C_PAK_BAR_LEFT, e).box;
        const float wood_top = e > 0.0f ? 0.0f : kPakPanelTop;
        const float above = placed.y0 - wood_top, below = bar.y0 - placed.y1;
        CHECK(above > 0.0f && below > 0.0f);
        // Balanced within 4 surface rows (19 screen rows on 1080): the 63 row lift left 13 rows above and 25 below.
        if (std::fabs(above - below) > 4.0f)
            std::printf("FAIL %ux%u: Quarter 0 prompt has %.2f rows above and %.2f below\n", win[0], win[1], above,
                        below);
        CHECK(std::fabs(above - below) <= 4.0f);
    }
}

// Sub-frame scissors on shifted Controller Pak parts (quarters, centre well, well sides) translate horizontally and
// vertically with their part in both top-down (invert_y = true) and bottom-up (invert_y = false) targets; full-frame
// scissors open to the target edges; bar halves follow kPakDrop vertically; and extend <= 0 leaves any scissor alone.
static void pak_scissor_follows_subframe_and_opens_full_edges()
{
    struct Target {
        float w, h;
    };
    const Target targets[] = {
        {1920.0f, 1080.0f}, // 16:9
        {2400.0f, 1080.0f}, // 20:9 ultrawide
        {2560.0f, 1080.0f}, // 21:9
        {3840.0f, 1080.0f}, // 32:9 full widescreen
    };
    for (const auto& t : targets) {
        const float k = (t.w / t.h) / (4.0f / 3.0f);
        const float e = PakExtend(k);
        const float ox = t.w * (1.0f - 1.0f / k) * 0.5f;
        const float px_x = (t.w / k) / kPakWidth;
        const float px_y = t.h / kPakHeight;

        const NativeScissor full{0, 0, 283 * 4, 221 * 4, 284, 222};
        const NativeScissor sub_q0{10 * 4, 20 * 4, 90 * 4, 95 * 4, 284, 222};
        const NativeScissor sub_q2{10 * 4, 122 * 4, 90 * 4, 192 * 4, 284, 222};
        const NativeScissor sub_bar{0, 100 * 4, 148 * 4, 112 * 4, 284, 222};

        for (bool invert_y : {true, false}) {
            auto make_area = [&](const NativeScissor& n) {
                const float x0 = std::round(ox + (n.ulx / 4.0f) * px_x);
                const float x1 = std::round(ox + (n.lrx / 4.0f) * px_x);
                const float y_top = (n.uly / 4.0f) * px_y;
                const float y_bot = (n.lry / 4.0f) * px_y;
                const float y0 = std::round(invert_y ? y_top : t.h - y_bot);
                const float h = std::round(y_bot - y_top);
                return ScissorArea{(int16_t)x0, (int16_t)y0, (uint32_t)(x1 - x0), (uint32_t)h};
            };

            // Quarter 0 sub-frame clip shifts left by extend/2 and up by kPakUpperUp.
            {
                const ScissorArea orig = make_area(sub_q0);
                ScissorArea a = orig;
                PakScissor(a, N64C_PAK_QUARTER_0, e, k, t.w, t.h, sub_q0, invert_y);
                const float want_dx = std::round((-e * 0.5f) * px_x);
                const float want_dy = std::round((invert_y ? -kPakUpperUp : kPakUpperUp) * px_y);
                CHECK(std::fabs((float)a.x - ((float)orig.x + want_dx)) <= 1.0f);
                CHECK(std::fabs((float)a.y - ((float)orig.y + want_dy)) <= 1.0f);
                CHECK(a.width == orig.width && a.height == orig.height);
            }

            // Quarter 2 sub-frame clip shifts left by extend/2 and down by kPakLowerDown.
            {
                const ScissorArea orig = make_area(sub_q2);
                ScissorArea a = orig;
                PakScissor(a, N64C_PAK_QUARTER_2, e, k, t.w, t.h, sub_q2, invert_y);
                const float want_dx = std::round((-e * 0.5f) * px_x);
                const float want_dy = std::round((invert_y ? kPakLowerDown : -kPakLowerDown) * px_y);
                CHECK(std::fabs((float)a.x - ((float)orig.x + want_dx)) <= 1.0f);
                CHECK(std::fabs((float)a.y - ((float)orig.y + want_dy)) <= 1.0f);
                CHECK(a.width == orig.width && a.height == orig.height);
            }

            // Full-frame clip on a quarter opens to full target width and height.
            {
                ScissorArea a = make_area(full);
                PakScissor(a, N64C_PAK_QUARTER_1, e, k, t.w, t.h, full, invert_y);
                CHECK(a.x == 0 && a.y == 0 && a.width == (uint32_t)t.w && a.height == (uint32_t)t.h);
            }

            // Left bar half sub-frame clip opens left edge to 0 and shifts y down by kPakDrop.
            {
                const ScissorArea orig = make_area(sub_bar);
                ScissorArea a = orig;
                PakScissor(a, N64C_PAK_BAR_LEFT, e, k, t.w, t.h, sub_bar, invert_y);
                const float want_dy = std::round((invert_y ? kPakDrop : -kPakDrop) * px_y);
                CHECK(a.x == 0 && a.width == (uint32_t)(orig.x + (int)orig.width));
                CHECK(std::fabs((float)a.y - ((float)orig.y + want_dy)) <= 1.0f);
                CHECK(a.height == orig.height);
            }

            // Panel and top/bottom scanlines open both axes to the full target.
            for (N64cPakPart part : {N64C_PAK_PANEL, N64C_PAK_SCAN_TOP, N64C_PAK_SCAN_BOTTOM}) {
                ScissorArea a = make_area(sub_q0);
                PakScissor(a, part, e, k, t.w, t.h, sub_q0, invert_y);
                CHECK(a.x == 0 && a.y == 0 && a.width == (uint32_t)t.w && a.height == (uint32_t)t.h);
            }

            // Sub-frame clip near the top or bottom clamps cleanly to [0, target_h] without underflow.
            {
                const NativeScissor top_edge{10 * 4, 4 * 4, 90 * 4, 40 * 4, 284, 222};
                ScissorArea a = make_area(top_edge);
                PakScissor(a, N64C_PAK_QUARTER_0, e, k, t.w, t.h, top_edge, invert_y);
                CHECK(a.y >= 0 && (float)a.y + (float)a.height <= t.h + 0.5f && a.height > 0);
                if (invert_y) CHECK(a.y == 0);
                else CHECK((uint32_t)a.y + a.height == (uint32_t)t.h);
            }
            {
                const NativeScissor bot_edge{10 * 4, 180 * 4, 90 * 4, 218 * 4, 284, 222};
                ScissorArea a = make_area(bot_edge);
                PakScissor(a, N64C_PAK_QUARTER_2, e, k, t.w, t.h, bot_edge, invert_y);
                CHECK(a.y >= 0 && (float)a.y + (float)a.height <= t.h + 0.5f && a.height > 0);
                if (invert_y) CHECK((uint32_t)a.y + a.height == (uint32_t)t.h);
                else CHECK(a.y == 0);
            }

            // extend == 0 (4:3 or portrait) never alters the scissor.
            {
                const ScissorArea orig = make_area(sub_q0);
                ScissorArea a = orig;
                PakScissor(a, N64C_PAK_QUARTER_0, 0.0f, 1.0f, 1440.0f, 1080.0f, sub_q0, invert_y);
                CHECK(a.x == orig.x && a.y == orig.y && a.width == orig.width && a.height == orig.height);
            }
        }
    }
}

// Regression for 2400x1080 (20:9) and all wide aspects: during horizontal slide transitions and static frames,
// a left quarter (QUARTER_0, QUARTER_2) whose native scissor reaches the frame's left edge (ulx <= 0) opens its
// outer left scissor edge to x = 0 (never leaving a mid-pillar wall at x = 240px on 2400x1080), while keeping its
// inner right edge shifted by -extend * 0.5; symmetrically, a right quarter (QUARTER_1, QUARTER_3) reaching the
// frame's right edge opens its outer right scissor edge to target_w while shifting its inner left edge by +extend * 0.5;
// and the centre metallic well stays horizontally centered and drops by kPakDrop.
static void pak_20_9_slide_and_static_quarters_and_centre()
{
    struct Target {
        float w, h;
    };
    const Target targets[] = {
        {1920.0f, 1080.0f}, // 16:9
        {2400.0f, 1080.0f}, // 20:9
        {2560.0f, 1080.0f}, // 21:9
        {3840.0f, 1080.0f}, // 32:9
    };
    for (const auto& t : targets) {
        const float k = (t.w / t.h) / (4.0f / 3.0f);
        const float e = PakExtend(k);
        const float ox = t.w * (1.0f - 1.0f / k) * 0.5f;
        const float px_x = (t.w / k) / kPakWidth;
        const float px_y = t.h / kPakHeight;

        // Verify slide margin covers the outer pillar without exceeding N64C_PAK_SLIDE_BIAS.
        const float margin = n64c_pak_quarter_slide_margin(e);
        CHECK(near(margin, std::min(e * 0.5f, N64C_PAK_SLIDE_BIAS)));
        CHECK(margin > 0.0f && margin <= N64C_PAK_SLIDE_BIAS);

        for (bool invert_y : {true, false}) {
            auto make_area = [&](const NativeScissor& n) {
                const float x0 = std::round(ox + (n.ulx / 4.0f) * px_x);
                const float x1 = std::round(ox + (n.lrx / 4.0f) * px_x);
                const float y_top = (n.uly / 4.0f) * px_y;
                const float y_bot = (n.lry / 4.0f) * px_y;
                const float y0 = std::round(invert_y ? y_top : t.h - y_bot);
                const float h = std::round(y_bot - y_top);
                return ScissorArea{(int16_t)x0, (int16_t)y0, (uint32_t)(x1 - x0), (uint32_t)h};
            };

            // Left quarters (QUARTER_0 upper left, QUARTER_2 lower left): left-edge-reaching sub-frame scissors
            // during horizontal slide open outer left edge to x = 0 while inner right edge shifts left by extend/2.
            const NativeScissor left_slide_q0{0, 20 * 4, 94 * 4, 96 * 4, 284, 222};
            const NativeScissor left_slide_q2{0, 122 * 4, 94 * 4, 198 * 4, 284, 222};
            for (int qi = 0; qi < 2; ++qi) {
                const N64cPakPart part = qi == 0 ? N64C_PAK_QUARTER_0 : N64C_PAK_QUARTER_2;
                const NativeScissor& ns = qi == 0 ? left_slide_q0 : left_slide_q2;
                const ScissorArea orig = make_area(ns);
                ScissorArea a = orig;
                PakScissor(a, part, e, k, t.w, t.h, ns, invert_y);
                const float want_right = std::round((float)orig.x + (float)orig.width + (-e * 0.5f) * px_x);
                CHECK(a.x == 0);
                CHECK(std::fabs((float)a.width - want_right) <= 1.0f);
                // Confirm the old mid-pillar wall (ox * 0.5, e.g. 240px on 2400x1080) is gone.
                CHECK((float)a.x < ox * 0.5f - 1.0f);
                // A sliding left-quarter glyph in the outer left pillar (biased by +256 through G_TEXRECT) lands inside
                // [0, width] across every wide aspect (e.g. native x = -28 on 20:9/21:9/32:9, -(margin-1) on 16:9).
                const float slide_x = -std::min(28.0f, margin - 1.0f);
                const PakBox raw{slide_x + N64C_PAK_SLIDE_BIAS, qi == 0 ? 50.0f : 150.0f,
                                 slide_x + 8.0f + N64C_PAK_SLIDE_BIAS, qi == 0 ? 58.0f : 158.0f};
                const PakBox unbiased{raw.x0 - N64C_PAK_SLIDE_BIAS, raw.y0, raw.x1 - N64C_PAK_SLIDE_BIAS, raw.y1};
                const PakBox placed = PakPlaceRect(unbiased, part, e).box;
                const float screen_x0 = ox + placed.x0 * px_x;
                const float screen_x1 = ox + placed.x1 * px_x;
                CHECK(screen_x0 >= 0.0f && screen_x1 <= (float)a.width + 1.0f);
            }

            // Right quarters (QUARTER_1 upper right, QUARTER_3 lower right): right-edge-reaching sub-frame scissors
            // during horizontal slide open outer right edge to target_w while inner left edge shifts right by extend/2.
            const NativeScissor right_slide_q1{190 * 4, 20 * 4, 283 * 4, 96 * 4, 284, 222};
            const NativeScissor right_slide_q3{190 * 4, 122 * 4, 283 * 4, 198 * 4, 284, 222};
            for (int qi = 0; qi < 2; ++qi) {
                const N64cPakPart part = qi == 0 ? N64C_PAK_QUARTER_1 : N64C_PAK_QUARTER_3;
                const NativeScissor& ns = qi == 0 ? right_slide_q1 : right_slide_q3;
                const ScissorArea orig = make_area(ns);
                ScissorArea a = orig;
                PakScissor(a, part, e, k, t.w, t.h, ns, invert_y);
                const float want_left = std::round((float)orig.x + (e * 0.5f) * px_x);
                CHECK(std::fabs((float)a.x - want_left) <= 1.0f);
                CHECK((uint32_t)a.x + a.width == (uint32_t)std::lround(t.w));
                // Confirm the right edge reaches target_w (e.g. 2400px, not 2160px on 2400x1080).
                CHECK((float)a.x + (float)a.width > t.w - ox * 0.5f + 1.0f);
            }

            // Centre metallic well parts stay horizontally centered (no horizontal shift, no outer-edge expansion on
            // sub-frame clips) and shift vertically down by kPakDrop.
            const NativeScissor well_sub{92 * 4, 54 * 4, 192 * 4, 166 * 4, 284, 222};
            for (N64cPakPart part : {N64C_PAK_CENTRE, N64C_PAK_WELL_SIDE, N64C_PAK_SCAN_WELL}) {
                const ScissorArea orig = make_area(well_sub);
                ScissorArea a = orig;
                PakScissor(a, part, e, k, t.w, t.h, well_sub, invert_y);
                const float want_dy = std::round((invert_y ? kPakDrop : -kPakDrop) * px_y);
                CHECK(a.x == orig.x && a.width == orig.width);
                CHECK(std::fabs((float)a.y - ((float)orig.y + want_dy)) <= 1.0f);
                CHECK(a.height == orig.height);
            }
        }
    }

    // 2400x1080 (20:9) exact static quarter horizontal centering check:
    // Left quarter [0, well_left] midpoint matches shifted QUARTER_0/2 centre; right quarter [well_right, 2400]
    // midpoint matches shifted QUARTER_1/3 centre.
    {
        const float w = 2400.0f, h = 1080.0f;
        const float k = (w / h) / (4.0f / 3.0f);
        const float e = PakExtend(k);
        const float ox = w * (1.0f - 1.0f / k) * 0.5f;
        const float px_x = (w / k) / kPakWidth;
        CHECK(near(ox, 480.0f, 0.5f));
        const float well_left_surf = 91.0f, well_right_surf = 193.0f;
        const float well_left_px = ox + well_left_surf * px_x;
        const float well_right_px = ox + well_right_surf * px_x;
        // Native left quarter midpoint (45.5) shifts by -e/2 to exact [0, well_left_px] midpoint.
        const PakBox left_box = PakPlaceRect({40.5f, 50.0f, 50.5f, 58.0f}, N64C_PAK_QUARTER_0, e).box;
        const float left_cx = ox + (left_box.x0 + left_box.x1) * 0.5f * px_x;
        CHECK(near(left_cx, well_left_px * 0.5f, 0.5f));
        // Native right quarter midpoint (238.5) shifts by +e/2 to exact [well_right_px, 2400] midpoint.
        const PakBox right_box = PakPlaceRect({233.5f, 50.0f, 243.5f, 58.0f}, N64C_PAK_QUARTER_1, e).box;
        const float right_cx = ox + (right_box.x0 + right_box.x1) * 0.5f * px_x;
        CHECK(near(right_cx, (well_right_px + w) * 0.5f, 0.5f));
        // 4:3 and portrait remain unshifted with zero slide margin.
        CHECK(n64c_pak_quarter_slide_margin(PakExtend(aspect_k_for_window(1440, 1080))) == 0.0f);
        CHECK(n64c_pak_quarter_slide_margin(PakExtend(aspect_k_for_window(1080, 1920))) == 0.0f);
    }
}

int main()
{
    pages_and_extent();
    slots_name_parts();
    panel_and_strips();
    bar_halves();
    quarters();
    slot_boxes_follow_words();
    bottom_reaches_surface_bottom();
    portrait_and_four_three_stay_unshifted();
    bar_slide_never_inverts_or_extrapolates();
    all_states_players_and_aspects_non_overlapping();
    upper_quarter_prompt_balanced();
    pak_scissor_follows_subframe_and_opens_full_edges();
    pak_20_9_slide_and_static_quarters_and_centre();
    std::printf("pak wide: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

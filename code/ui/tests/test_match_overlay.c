/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_match_overlay.c
 * @brief The overlays of a match in every view of 1 to 16, drawn by the real scene through a recording renderer: each is cut to its
 *        view, its tint covers the whole view and lets the match show through, its words keep their shape and stay inside, and
 *        nothing of it is drawn as a solid box.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../screens/match_overlay.h"
#include "../ui_assets.h"
#include "../ui_scene.h"
#include "../ui_text.h"
#include "qcommon/com_split.h"
#include "ui_test_pack.h"

enum { MOST_VIEWS = 16, FONT_CELL_W = 4, FONT_CELL_H = 8, MAX_DRAWS = 4096 };

/** One draw, in pixels of the viewport it was cut to. */
typedef struct Draw {
    const MoTechImage *image; /* nullptr for a flat colour */
    MoTechRect dst;
    MoTechColor color;
    MoTechViewport cut;
} Draw;

static Draw s_log[MAX_DRAWS];
static int s_count;
static MoTechViewport s_cut;
static MoTechCamera s_camera = {0.0f, 0.0f, 1.0f};
static UI_Assets *s_assets;

static int keep(const MoTechImage *image, MoTechRect dst, MoTechColor color)
{
    Test_Check(s_count < MAX_DRAWS, "the log holds every draw");
    Test_Check(s_camera.x == 0.0f && s_camera.y == 0.0f && s_camera.zoom == 1.0f, "a view draws from its own corner");
    s_log[s_count++] = (Draw){image, dst, color, s_cut};
    return MOTECH_OK;
}
static int r_begin(void *self, uint32_t w, uint32_t h) { (void)self, (void)w, (void)h; return MOTECH_OK; }
static int r_clear(void *self, MoTechColor color) { (void)self, (void)color; return MOTECH_OK; }
static int r_viewport(void *self, MoTechViewport viewport) { (void)self; s_cut = viewport; return MOTECH_OK; }
static int r_camera(void *self, const MoTechCamera *camera) { (void)self; s_camera = *camera; return MOTECH_OK; }
static int r_quad(void *self, const MoTechQuad *quad) { (void)self; return keep(quad->image, quad->dst, quad->color); }
static int r_slice(void *self, const MoTech9Slice *slice) { (void)self; return keep(slice->image, slice->dst, slice->color); }
static int r_mesh(void *self, const MoTechMesh *mesh) { (void)self, (void)mesh; return MOTECH_OK; }
static int r_end(void *self) { (void)self; return MOTECH_OK; }
static int r_read(void *self, uint8_t *out, size_t room, uint32_t *w, uint32_t *h)
{
    (void)self, (void)out, (void)room, (void)w, (void)h;
    return MOTECH_OK;
}
static int r_reload(void *self) { (void)self; return MOTECH_OK; }

static const MoTechRendererApi k_api = {nullptr, r_begin, r_clear, r_viewport, r_camera, r_quad, r_slice, r_mesh, r_end, r_read, r_reload};

/** Draws the views as they are set now. */
static void emit(float w, float h)
{
    s_count = 0;
    Test_Check(UI_SceneEmit(s_assets, &k_api, w, h) == MOTECH_OK, "the views draw");
    Test_Check(s_cut.width == 0 && s_cut.height == 0, "the draws after them land on the whole target again");
}

/** Divides a target for a number of views, as the cameras of a match do. */
static void divide(int views, float w, float h, MatchOverlayView out[MOST_VIEWS])
{
    Com_SurfaceDivision spec = {.width = w, .height = h, .ideal_cell_aspect = 4.0f / 3.0f, .count = views};
    Com_ViewRect rects[MOST_VIEWS];
    Test_Check(Com_SurfaceDivide(&spec, nullptr, rects) == COM_SURFACE_OK, "the screen divides");
    for (int v = 0; v < views; ++v)
        out[v] = (MatchOverlayView){.view = v,
                                    .box = {rects[v].left, rects[v].top, rects[v].left + rects[v].width, rects[v].top + rects[v].height},
                                    .target_w = w,
                                    .target_h = h};
}

/** What the draws of one view came to. */
typedef struct Seen {
    int fills, glyphs, skins;
    float glyph_h; /* the tallest cell of a glyph */
    uint8_t tint, words; /* the alpha of the tint and the most solid glyph */
} Seen;

/** Reads the draws of one view and checks that each lies inside it. */
static Seen read_view(const MatchOverlayView *view)
{
    const UI_Font *const font = UI_AssetsFont(s_assets);
    const int32_t x0 = (int32_t)lroundf(view->box.x0), y0 = (int32_t)lroundf(view->box.y0);
    const int32_t x1 = (int32_t)lroundf(view->box.x1), y1 = (int32_t)lroundf(view->box.y1);
    Seen seen = {0};
    for (int i = 0; i < s_count; ++i) {
        const Draw *d = &s_log[i];
        if (d->cut.x != x0 || d->cut.y != y0)
            continue;
        Test_Check(d->cut.width == x1 - x0 && d->cut.height == y1 - y0, "every draw is cut to its own view");
        const float w = (float)d->cut.width, h = (float)d->cut.height;
        if (!d->image) {
            ++seen.fills;
            seen.tint = d->color.a;
            Test_Check(d->dst.x == 0.0f && d->dst.y == 0.0f && d->dst.w == w && d->dst.h == h, "the tint covers its view from edge to edge");
            Test_Check(d->color.r == 0 && d->color.g == 0 && d->color.b == 0, "the tint is a shade");
            continue;
        }
        Test_Check(d->dst.x >= 0.0f && d->dst.y >= 0.0f && d->dst.x + d->dst.w <= w && d->dst.y + d->dst.h <= h, "words and bars stay in the view");
        if (!ui_test_is_bank(d->image, font)) {
            ++seen.skins;
            continue;
        }
        ++seen.glyphs;
        seen.glyph_h = fmaxf(seen.glyph_h, d->dst.h);
        seen.words = d->color.a > seen.words ? d->color.a : seen.words;
    }
    return seen;
}

/** Counts the letters of a line that have a picture. */
static int letters(const char *line)
{
    int count = 0;
    for (; *line; ++line)
        count += *line != ' ';
    return count;
}

static const char k_line[] = "Fragged by MO.", k_prompt[] = "PRESS ANY BUTTON";

/** Every view of 1 to 16 shows who its own player was killed by, on one target. */
static int check_killed(const TestMatrixSize *size, void *user)
{
    (void)user;
    const float w = (float)size->width, h = (float)size->height;
    for (int views = 1; views <= MOST_VIEWS; ++views) {
        MatchOverlayView view[MOST_VIEWS];
        divide(views, w, h, view);
        MatchOverlay_Clear();
        for (int v = 0; v < views; ++v)
            Test_Check(MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_KILLED, .line = k_line, .prompt = v % 2 == 0, .share = 1.0f}, &view[v]),
                       "a view takes an overlay");
        Test_Check(!UI_SceneActive() && UI_SceneTopLayer() == -1, "no menu is open, so the players keep their pads");
        emit(w, h);
        int drawn = 0;
        for (int v = 0; v < views; ++v) {
            const Seen seen = read_view(&view[v]);
            Test_Check(seen.fills == 1 && seen.tint == MATCH_OVERLAY_TINT, "one tint, and the match shows through it");
            Test_Check(seen.skins == 0, "no box stands behind the words");
            /* A target so small that a letter has no pixel draws no words. */
            const bool readable = (view[v].box.y1 - view[v].box.y0) >= 90.0f && (view[v].box.x1 - view[v].box.x0) >= 120.0f;
            const int want = letters(k_line) + (v % 2 == 0 ? letters(k_prompt) : 0);
            Test_Check(!readable || seen.glyphs == want, "every letter of the line and of the prompt is drawn");
            Test_Check(!readable || seen.words == 255, "the line is solid");
            drawn += seen.fills + seen.glyphs;
        }
        Test_Check(drawn == s_count, "nothing is drawn outside the views");
    }
    return 0;
}

/** The words of a half view are as tall on the target as those of a whole one, and those of a quarter view half as tall. */
static void check_sizes(void)
{
    static const struct { float part, tall; } rows[] = {{1.0f, 1.0f}, {0.5f, 1.0f}, {0.25f, 0.5f}};
    float whole = 0.0f;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const MatchOverlayView view = {.box = {0.0f, 0.0f, 1920.0f * rows[i].part, 1080.0f * rows[i].part}, .target_w = 1920.0f, .target_h = 1080.0f};
        MatchOverlay_Clear();
        Test_Check(MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_GAME_OVER, .share = 1.0f}, &view), "a view takes an overlay");
        emit(1920.0f, 1080.0f);
        const Seen seen = read_view(&view);
        whole = i == 0 ? seen.glyph_h : whole;
        Test_Check(seen.glyphs == letters("GAMEOVER") && fabsf(seen.glyph_h - whole * rows[i].tall) <= 1.01f, "the words stay readable in a small view");
    }
}

/** The tint and the words come in together, from nothing. */
static void check_share(void)
{
    MatchOverlayView view[MOST_VIEWS];
    divide(9, 1280.0f, 720.0f, view);
    uint8_t before = 0;
    for (int step = 0; step <= 5; ++step) {
        MatchOverlay_Clear();
        const MatchOverlay overlay = {.kind = MATCH_OVERLAY_KILLED, .line = k_line, .prompt = true, .share = (float)step / 5.0f};
        Test_Check(MatchOverlay_Show(&overlay, &view[4]), "a view takes an overlay");
        emit(1280.0f, 720.0f);
        const Seen seen = read_view(&view[4]);
        Test_Check(step > 0 || s_count == 0, "an overlay that is not in yet draws nothing");
        Test_Check(seen.tint == lroundf((float)MATCH_OVERLAY_TINT * overlay.share) && seen.tint >= before, "the tint comes in evenly");
        Test_Check(seen.words == lroundf(255.0f * overlay.share), "and so do the words");
        before = seen.tint;
    }
}

/** The question shows both answers and its cursor, one row at a time. */
static void check_continue(void)
{
    MatchOverlayView view[MOST_VIEWS];
    divide(16, 1920.0f, 1080.0f, view);
    for (int no = 0; no < 2; ++no) {
        MatchOverlay_Clear();
        Test_Check(MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_CONTINUE, .no = no != 0, .share = 1.0f}, &view[10]), "a view takes the question");
        emit(1920.0f, 1080.0f);
        const Seen seen = read_view(&view[10]);
        Test_Check(seen.fills == 1 && seen.glyphs == letters("CONTINUE?YESNO") && seen.skins > 0, "the question, both answers and the cursor");
        UI_SceneRow rows[4];
        Test_Check(UI_SceneViewRows(10, rows, 4) == 3, "the tint and the two answers are listed");
        const UI_SceneRow *const chosen = &rows[1 + no];
        Test_Check(rows[1].id == MATCH_OVERLAY_ID_YES && rows[2].id == MATCH_OVERLAY_ID_NO && rows[1].y1 <= rows[2].y0, "NO stands under YES");
        float top = 1080.0f, foot = 0.0f;
        for (int i = 0; i < s_count; ++i) {
            if (!s_log[i].image || ui_test_is_bank(s_log[i].image, UI_AssetsFont(s_assets)))
                continue;
            top = fminf(top, (float)s_log[i].cut.y + s_log[i].dst.y);
            foot = fmaxf(foot, (float)s_log[i].cut.y + s_log[i].dst.y + s_log[i].dst.h);
        }
        Test_Check(fabsf(top - chosen->y0 * 1080.0f) < 1.0f && fabsf(foot - chosen->y1 * 1080.0f) < 1.0f, "the cursor is on the chosen answer");
    }
    Test_Check(UI_SceneViewRows(9, &(UI_SceneRow){0}, 1) == 0, "a view with no overlay lists nothing");
}

/** What cannot be shown is refused, and the longest line still fits its view. */
static void check_refusals(void)
{
    MatchOverlayView view[MOST_VIEWS];
    divide(16, 1920.0f, 1080.0f, view);
    const MatchOverlay over = {.kind = MATCH_OVERLAY_GAME_OVER, .share = 1.0f};
    MatchOverlay_Clear();
    for (int i = 0; i < 2; ++i) {
        MatchOverlayView lost = view[0];
        lost.view = i ? UI_SCENE_VIEWS : -1;
        Test_Check(!MatchOverlay_Show(&over, &lost), "no such view");
    }
    MatchOverlayView flat = view[0];
    flat.box.x1 = flat.box.x0;
    Test_Check(!MatchOverlay_Show(&over, &flat) && !MatchOverlay_Show(&over, nullptr) && !MatchOverlay_Show(nullptr, &view[0]), "a view with no area");
    Test_Check(!MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_KILLED, .line = "", .share = 1.0f}, &view[0]) &&
                   !MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_KILLED, .share = 1.0f}, &view[0]),
               "a death with no words");
    Test_Check(!MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_GAME_OVER, .share = 1.5f}, &view[0]) &&
                   !MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_GAME_OVER, .share = NAN}, &view[0]),
               "more than all of it");
    char longest[MATCH_OVERLAY_LINE + 1];
    memset(longest, 'W', sizeof longest);
    longest[MATCH_OVERLAY_LINE] = '\0';
    Test_Check(!MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_KILLED, .line = longest, .share = 1.0f}, &view[0]), "a line with no end");
    longest[MATCH_OVERLAY_LINE - 1] = '\0';
    Test_Check(MatchOverlay_Show(&(MatchOverlay){.kind = MATCH_OVERLAY_KILLED, .line = longest, .share = 1.0f}, &view[15]), "the longest line");
    emit(1920.0f, 1080.0f);
    Test_Check(read_view(&view[15]).glyphs == MATCH_OVERLAY_LINE - 1, "the longest line shrinks into its view with every letter");

    static const MwuiNode window = {.kind = MWUI_VIEWPORT, .window = 1};
    static const MwuiNode root = {.kind = MWUI_VBOX, .children = &window, .child_count = 1};
    const MwuiTheme *const theme = mwui_theme_shared();
    UI_Scene scene = {.root = &root, .theme = theme, .design_w = theme->design_w, .design_h = theme->design_h,
                      .backdrop = UI_BACKDROP_BLACK, .text = nullptr, .type = &UI_SCREEN_OVERLAY};
    const UI_ViewPlace whole = {.box = {0.0f, 0.0f, 1.0f, 1.0f}, .share = 1.0f};
    Test_Check(!UI_SceneViewSet(0, &scene, &whole), "a scene with no words");
    MatchOverlay_Clear();
    emit(1920.0f, 1080.0f);
    Test_Check(s_count == 0, "a match with nobody down draws nothing");
}

int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * FONT_CELL_W) * (UI_FONT_ROWS * FONT_CELL_H) * 4];
    static uint8_t art_px[4 * 4 * 4];
    memset(font_px, 255, sizeof font_px);
    memset(art_px, 255, sizeof art_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * FONT_CELL_W, UI_FONT_ROWS * FONT_CELL_H, font_px};
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    const MoTechImage art[UI_ART_COUNT] = {[UI_ART_ROCK] = {4, 4, art_px}, [UI_ART_ROCK_INSET] = {4, 4, art_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, FONT_CELL_W, FONT_CELL_H);
    metrics.widths[0] = 0;
    const MwuiTheme *const theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i) {
        const MwuiSkinSpec *const spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "the pixels of a skin");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &s_assets) == MOTECH_OK, "the assets wrap the pictures");
    UI_SceneClearAll();
    Test_Check(TestMatrix_EachSize(check_killed, nullptr) == 0, "every size shows every view");
    check_sizes();
    check_share();
    check_continue();
    check_refusals();
    UI_AssetsFree(s_assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; ++i)
        free(skin_px[i]);
    (void)puts("match_overlay: 1 to 16 views each show their own overlay, cut to the view, with no solid box");
    return 0;
}

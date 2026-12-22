/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_scene.c
 * @brief The scene and the atlas text, drawn through a recording renderer table.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../mwui_screen_notice.h"
#include "../ui_assets.h"
#include "../ui_scene.h"
#include "../ui_text.h"

enum { FONT_CELL_W = 4, FONT_CELL_H = 8, DESIGN_W = 320, DESIGN_H = 240 };

/**
 * Defines a renderer callback that has no effect and succeeds.
 * The parameter types follow the callback; they are unnamed.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

typedef struct Recorder {
    int quads, slices, meshes;
    int text_quads;
    int fail_after; /* fail the draw with this index, -1 for never */
    int draws;
    MoTechRect last_text;
} Recorder;

/**
 * Count draw.
 * @param r the r
 * @return the value
 */
static int count_draw(Recorder *r)
{
    return r->fail_after >= 0 && r->draws++ >= r->fail_after ? MOTECH_ERR_IO : MOTECH_OK;
}
OK_CALLBACK(r_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(r_clear, void *, MoTechColor);
OK_CALLBACK(r_viewport, void *, MoTechViewport);
OK_CALLBACK(r_camera, void *, const MoTechCamera *);
/**
 * R quad.
 * @param self the self
 * @param q the q
 * @return the value
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    Recorder *r = self;
    const int status = count_draw(r);
    if (status != MOTECH_OK)
        return status;
    ++r->quads;
    if (q->src.w == (float)FONT_CELL_W && q->src.h == (float)FONT_CELL_H) {
        ++r->text_quads;
        r->last_text = q->dst;
    }
    return MOTECH_OK;
}
/**
 * R slice.
 * @param self the self
 * @param s the s
 * @return the value
 */
static int r_slice(void *self, const MoTech9Slice *s)
{
    Recorder *r = self;
    (void)s;
    const int status = count_draw(r);
    if (status == MOTECH_OK)
        ++r->slices;
    return status;
}
OK_CALLBACK(r_mesh, void *, const MoTechMesh *);
OK_CALLBACK(r_end, void *);
/**
 * R read.
 * @param self the self
 * @param o the o
 * @param c the c
 * @param w the w
 * @param h the h
 * @return the value
 */
static int r_read(void *self, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)self; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/**
 * Api of.
 * @param r the r
 * @return the value
 */
static MoTechRendererApi api_of(Recorder *r)
{
    return (MoTechRendererApi){r, r_begin, r_clear, r_viewport, r_camera, r_quad, r_slice, r_mesh, r_end, r_read};
}

/**
 * Answers the words of the test scene.
 * @param user unused
 * @param key the text key
 * @return the words, or nullptr for a key with none
 */
static const char *words(void *user, const char *key)
{
    (void)user;
    if (strcmp(key, "title") == 0)
        return "OPTIONS";
    if (strcmp(key, "back") == 0)
        return "GO BACK";
    if (strcmp(key, "val") == 0)
        return "ON";
    return nullptr;
}

/**
 * Level of.
 * @param user the user
 * @param id the id
 * @return the value
 */
static float level_of(void *user, int id)
{
    (void)user;
    return id == 3 ? 0.5f : 0.0f;
}

/**
 * Runs the atlas text, scene, input and layer checks through a recording renderer table.
 * @return MOTECH_OK or a negative MoTechStatus
 */
int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * FONT_CELL_W) * (UI_FONT_ROWS * FONT_CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * FONT_CELL_W, UI_FONT_ROWS * FONT_CELL_H, font_px};
    UI_Font font;
    Test_Check(UI_FontInit(&font, &atlas) == MOTECH_OK && font.cell_w == FONT_CELL_W && font.cell_h == FONT_CELL_H,
               "the font reads its cell size from the atlas");
    const MoTechImage ragged = {atlas.width + 1, atlas.height, font_px};
    Test_Check(UI_FontInit(&font, &ragged) == MOTECH_ERR_FORMAT, "an atlas that is not whole cells is refused");
    Test_Check(UI_FontInit(&font, &atlas) == MOTECH_OK, "the font binds again");

    Recorder rec = {.fail_after = -1};
    const MoTechRendererApi api = api_of(&rec);
    const UI_TextBox box = {0.0f, 0.0f, 100.0f, 20.0f};
    const MoTechColor white = {255, 255, 255, 255};
    Test_Check(UI_TextEmit(&font, &api, "AB C", box, UI_TEXT_LEFT, white) == MOTECH_OK, "a line draws");
    Test_Check(rec.text_quads == 3, "a blank draws no quad");
    Test_Check(fabsf(rec.last_text.h - 20.0f * UI_TEXT_CAPITAL) < 0.01f, "a capital takes its share of the box");
    Test_Check(UI_TextEmit(&font, &api, "caf\xC3\xA9", box, UI_TEXT_LEFT, white) == MOTECH_ERR_FORMAT,
               "a character outside the atlas is an error and not a blank");
    float left, gw, gh, top;
    Test_Check(UI_TextLayout(&font, 4, box, UI_TEXT_RIGHT, &left, &gw, &gh, &top) == MOTECH_OK &&
                   fabsf(left + gw * 4.0f - 100.0f) < 0.01f,
               "right alignment ends at the box edge");
    Test_Check(UI_TextLayout(&font, 400, box, UI_TEXT_LEFT, &left, &gw, &gh, &top) == MOTECH_OK && gw * 400.0f <= 100.01f,
               "a long line is squeezed into its box");
    Test_Check(UI_TextLayout(&font, 4, (UI_TextBox){5, 5, 5, 9}, UI_TEXT_LEFT, &left, &gw, &gh, &top) == MOTECH_ERR_INVALID,
               "an empty box is refused");

    /* Skins: one PNG sized image per skin of the theme, as the loader would give. */
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, &atlas, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    MoTechImage holed[MWUI_SKIN_COUNT];
    memcpy(holed, skins, sizeof holed);
    holed[MWUI_SKIN_TAB].rgba = nullptr;
    UI_Assets *refused = nullptr;
    Test_Check(UI_AssetsBorrow(holed, &atlas, &refused) == MOTECH_ERR_NOT_FOUND && !refused,
               "a skin with no pixels is refused and nothing stands in for it");

    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "title"},
        {.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "val"},
        {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"},
    };
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 1, .min_w = MWUI_NOTICE_PANEL_W, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .design_w = DESIGN_W, .design_h = DESIGN_H, .focus_id = 4,
                            .text = words, .level = level_of};
    UI_SceneClearAll();
    Test_Check(!UI_SceneActive() && UI_SceneTopLayer() == -1, "no scene before a set");
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && rec.text_quads == 3,
               "no scene draws nothing and is not an error");
    Test_Check(!UI_SceneSet(UI_LAYER_MENU, &(UI_Scene){.root = &root, .theme = theme, .text = words}),
               "a scene with no design size is refused");
    Test_Check(!UI_SceneSet(UI_LAYER_COUNT, &scene), "a layer out of range is refused");
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene) && UI_SceneActive() && UI_SceneTopLayer() == UI_LAYER_MENU,
               "a scene sets");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == 4, "the focus starts where the scene says");

    rec = (Recorder){.fail_after = -1};
    const int emitted = UI_SceneEmit(assets, &api, 640, 480);
    if (emitted != MOTECH_OK)
        fprintf(stderr, "scene emit answered status %d\n", emitted);
    Test_Check(emitted == MOTECH_OK, "the scene draws");
    Test_Check(rec.slices >= 3, "the panel, the button and the slider row wear 9 slice skins");
    /* the blank of GO BACK draws no quad */
    Test_Check(rec.text_quads == (int)(strlen("OPTIONS") + strlen("OPTIONS") + strlen("ON") + strlen("GOBACK")),
               "every word of the tree is drawn through the atlas");

    rec = (Recorder){.fail_after = 2};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_IO, "a failed draw is the error of the frame");

    UI_SceneWhooshNote();
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && rec.slices == 0 && rec.quads == 0,
               "the scene holds back while the whoosh sweep is on screen");
    UI_SceneWhooshClear();

    static const MwuiNode lost_rows[] = {{.kind = MWUI_BUTTON, .id = 9, .text_key = "missing"}};
    static const MwuiNode lost = {.kind = MWUI_PANEL, .id = 1, MWUI_CHILDREN(lost_rows)};
    const UI_Scene lost_scene = {.root = &lost, .theme = theme, .design_w = DESIGN_W, .design_h = DESIGN_H,
                                 .text = words};
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &lost_scene), "the second scene sets");
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_NOT_FOUND,
               "a text key with no words is an error and not a blank row");

    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the first scene sets again");
    MwuiAction action;
    Test_Check(UI_SceneInput(MWUI_IN_UP, 0, 0, &action) && action.kind == MWUI_ACT_FOCUS && action.id == 3,
               "up moves the focus to the slider");
    Test_Check(UI_SceneInput(MWUI_IN_RIGHT, 0, 0, &action) && action.kind == MWUI_ACT_ADJUST && action.delta == 1,
               "right turns the slider");
    float x0 = 0.0f, x1 = 0.0f;
    Test_Check(UI_SceneTrack(3, &x0, &x1) && x1 > x0 && x0 > 0.0f && x1 < 1.0f, "a slider track lies inside the window");
    Test_Check(!UI_SceneTrack(99, &x0, &x1), "a row that is no slider has no track");
    UI_SceneClear(UI_LAYER_MENU);
    Test_Check(!UI_SceneInput(MWUI_IN_UP, 0, 0, &action), "no input without a scene");

    /* Layers: the notice sits over the menu, takes the input and falls away to the menu beneath. */
    static const MwuiNode notice_rows[] = {{.kind = MWUI_BUTTON, .id = 21, .text_key = "back"}};
    static const MwuiNode notice = {.kind = MWUI_PANEL, .id = 20, MWUI_CHILDREN(notice_rows)};
    const UI_Scene notice_scene = {.root = &notice, .theme = theme, .design_w = theme->design_w,
                                   .design_h = theme->design_h, .text = words};
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene) && UI_SceneSet(UI_LAYER_NOTICE, &notice_scene) &&
                   UI_SceneTopLayer() == UI_LAYER_NOTICE,
               "a notice layer sets over the menu layer");
    Test_Check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 21,
               "the topmost layer takes the input");
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && rec.slices >= 5,
               "both layers draw, the lower first");
    UI_SceneClear(UI_LAYER_NOTICE);
    Test_Check(UI_SceneTopLayer() == UI_LAYER_MENU && UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.id == 4,
               "the menu takes the input again once the notice is gone");

    /* The rows a solved scene lists, with their rectangles as window fractions. */
    UI_SceneRow listed[8];
    const int row_count = UI_SceneRows(UI_LAYER_MENU, listed, 8);
    Test_Check(row_count == 3 && listed[0].id == 1 && !listed[0].focusable && listed[2].id == 4 && listed[2].focusable &&
                   listed[2].x1 > listed[2].x0 && listed[2].y1 <= 1.0f,
               "the rows of a scene list their ids, kinds and rectangles");
    Test_Check(UI_SceneRows(UI_LAYER_MENU, listed, 2) == -1, "a capacity too small is refused, never a cut list");
    Test_Check(UI_SceneRows(UI_LAYER_HUD, listed, 8) == 0, "an empty layer lists no rows");

    /* The five node kinds: image, grid, text entry, viewport and bar. */
    static uint8_t image_px[8 * 4 * 4];
    memset(image_px, 255, sizeof image_px);
    const MoTechImage picture = {8, 4, image_px};
    Test_Check(UI_AssetsAddImage(assets, "portrait", &picture) == MOTECH_OK, "a borrowed image is added under its key");
    Test_Check(UI_AssetsAddImage(assets, "portrait", &picture) == MOTECH_ERR_EXISTS, "a second add of a key is refused");
    Test_Check(UI_AssetsImage(assets, "portrait") != nullptr && UI_AssetsImage(assets, "missing") == nullptr,
               "an image is found by its key");
    static const MwuiNode cells[] = {
        {.kind = MWUI_BUTTON, .id = 31, .text_key = "back"}, {.kind = MWUI_BUTTON, .id = 32, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 33, .text_key = "back"}, {.kind = MWUI_BUTTON, .id = 34, .text_key = "back"},
    };
    static const MwuiNode kinds_rows[] = {
        {.kind = MWUI_IMAGE, .id = 40, .text_key = "portrait", .min_w = 32, .min_h = 16},
        {.kind = MWUI_GRID, .id = 41, .columns = 2, MWUI_CHILDREN(cells)},
        {.kind = MWUI_TEXT_ENTRY, .id = 42, .text_key = "title", .value_key = "=ZED"},
        {.kind = MWUI_VIEWPORT, .id = 43, .min_w = 60, .min_h = 60},
        {.kind = MWUI_BAR, .id = 3, .text_key = "title", .value_key = "val"},
    };
    static const MwuiNode kinds = {.kind = MWUI_PANEL, .id = 30, MWUI_CHILDREN(kinds_rows)};
    const UI_Scene kinds_scene = {.root = &kinds, .theme = theme, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .text = words, .level = level_of};
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &kinds_scene), "a scene of the five new kinds sets");
    UI_SceneRow all[16];
    const int all_count = UI_SceneRows(UI_LAYER_MENU, all, 16);
    Test_Check(all_count == 10, "the panel, image, grid, four cells, entry, viewport and bar are all solved");
    const UI_SceneRow *view = nullptr, *cell31 = nullptr, *cell34 = nullptr;
    for (int i = 0; i < all_count; ++i) {
        view = all[i].id == 43 ? &all[i] : view;
        cell31 = all[i].id == 31 ? &all[i] : cell31;
        cell34 = all[i].id == 34 ? &all[i] : cell34;
    }
    Test_Check(view && view->kind == MWUI_VIEWPORT && !view->focusable && view->x1 > view->x0 && view->y1 > view->y0,
               "a viewport reserves a box and takes no focus");
    Test_Check(cell31 && cell34 && cell34->x0 > cell31->x0 && cell34->y0 > cell31->y0 &&
                   fabsf((cell31->x1 - cell31->x0) - (cell34->x1 - cell34->x0)) < 1e-4f,
               "a grid lays its children in equal cells row by row");
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the five kinds draw");
    Test_Check(rec.text_quads == (int)(4 * strlen("GOBACK") + strlen("OPTIONS") + strlen("ZED") + strlen("OPTIONS") +
                                       strlen("ON")),
               "a literal key draws its own words and the image and the viewport draw none");
    static const MwuiNode lost_image_rows[] = {{.kind = MWUI_IMAGE, .id = 50, .text_key = "unloaded"}};
    static const MwuiNode lost_image = {.kind = MWUI_PANEL, .id = 49, MWUI_CHILDREN(lost_image_rows)};
    const UI_Scene lost_image_scene = {.root = &lost_image, .theme = theme, .design_w = theme->design_w,
                                       .design_h = theme->design_h, .text = words};
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &lost_image_scene) &&
                   UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_NOT_FOUND,
               "an image the assets do not hold is an error and not a blank");
    Test_Check(UI_AssetsPrepare(assets, nullptr, &lost_image) == MOTECH_ERR_NOT_FOUND,
               "preparing an unheld image with no VFS is refused");
    static const MwuiNode bad_grid = {.kind = MWUI_GRID, .id = 60, .columns = 0, MWUI_CHILDREN(cells)};
    Test_Check(!UI_SceneSet(UI_LAYER_HUD, &(UI_Scene){.root = &bad_grid, .theme = theme, .design_w = theme->design_w,
                                                      .design_h = theme->design_h, .text = words}) ||
                   UI_SceneRows(UI_LAYER_HUD, all, 16) == -1,
               "a grid with no columns does not solve");
    UI_SceneClearAll();

    /* The wallpapers: rock, obsidian and glass tile their skin over the whole target. */
    UI_Scene paper = scene;
    int slices_by_backdrop[UI_BACKDROP_GLASS + 1];
    for (int b = UI_BACKDROP_NONE; b <= UI_BACKDROP_GLASS; ++b) {
        paper.backdrop = b;
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &paper), "a scene with a backdrop sets");
        rec = (Recorder){.fail_after = -1};
        Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "a backdrop draws");
        slices_by_backdrop[b] = rec.quads;
    }
    Test_Check(slices_by_backdrop[UI_BACKDROP_ROCK] > slices_by_backdrop[UI_BACKDROP_NONE] &&
                   slices_by_backdrop[UI_BACKDROP_OBSIDIAN] > slices_by_backdrop[UI_BACKDROP_ROCK] &&
                   slices_by_backdrop[UI_BACKDROP_GLASS] > slices_by_backdrop[UI_BACKDROP_NONE],
               "rock, obsidian and glass add their own tiles and obsidian adds the scanlines over its tiles");
    UI_SceneClearAll();

    UI_Layers layers = {.backdrop = UI_BACKDROP_LOADOUT, .part = UI_LAYER_OVER, .sidebar = {10, 10, 50, 90},
                        .design_h = DESIGN_H};
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_LayersEmit(assets, &api, &layers, 640, 480) == MOTECH_OK && rec.slices + rec.quads > 0,
               "the layers over a screen draw");
    layers.design_h = 0.0f;
    Test_Check(UI_LayersEmit(assets, &api, &layers, 640, 480) == MOTECH_ERR_INVALID, "a layer needs its design height");

    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}

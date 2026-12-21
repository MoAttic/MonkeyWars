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
    UI_SceneClear();
    Test_Check(!UI_SceneActive(), "no scene before a set");
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && rec.text_quads == 3,
               "no scene draws nothing and is not an error");
    Test_Check(!UI_SceneSet(&(UI_Scene){.root = &root, .theme = theme, .text = words}),
               "a scene with no design size is refused");
    Test_Check(UI_SceneSet(&scene) && UI_SceneActive(), "a scene sets");
    Test_Check(UI_SceneFocus() == 4, "the focus starts where the scene says");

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
    Test_Check(UI_SceneSet(&lost_scene), "the second scene sets");
    rec = (Recorder){.fail_after = -1};
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_NOT_FOUND,
               "a text key with no words is an error and not a blank row");

    Test_Check(UI_SceneSet(&scene), "the first scene sets again");
    MwuiAction action;
    Test_Check(UI_SceneInput(MWUI_IN_UP, 0, 0, &action) && action.kind == MWUI_ACT_FOCUS && action.id == 3,
               "up moves the focus to the slider");
    Test_Check(UI_SceneInput(MWUI_IN_RIGHT, 0, 0, &action) && action.kind == MWUI_ACT_ADJUST && action.delta == 1,
               "right turns the slider");
    float x0 = 0.0f, x1 = 0.0f;
    Test_Check(UI_SceneTrack(3, &x0, &x1) && x1 > x0 && x0 > 0.0f && x1 < 1.0f, "a slider track lies inside the window");
    Test_Check(!UI_SceneTrack(99, &x0, &x1), "a row that is no slider has no track");
    UI_SceneClear();
    Test_Check(!UI_SceneInput(MWUI_IN_UP, 0, 0, &action), "no input without a scene");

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

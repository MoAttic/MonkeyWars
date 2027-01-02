/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_scene.c
 * @brief The scene engine, drawn through a recording renderer table: wallpapers, layout centring, lifecycle, the queued
 *        screen change at every matrix size, focus bar and input.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../archive_art.h"
#include "../menu_rock.h"
#include "../ui_assets.h"
#include "../steel_caps.h"
#include "../steel_pack.h"
#include "ui_test_pack.h"
#include "../screens/cover_screens.h"
#include "../screens/console_frame.h"
#include "../screens/console_page.h"
#include "../screens/award_turn.h"
#include "../screens/honors_screens.h"
#include "../screens/pause_ids.h"
#include "../screens/results_screens.h"
#include "../screens/rom_text.h"
#include "../screens/select_state.h"
#include "../screens/title_state.h"
#include "../screens/trial_drawer.h"
#include "../screens/trials_screens.h"
#include "../screens/map_preview.h"
#include "../../../tests/fake_trials.h"
#include "../ui_scene.h"
#include "../ui_shade.h"
#include "../mwui_flicker.h"
#include "../../sys/sys_progress_bar.h"
#include "../ui_screen.h"
#include "../glass_shade.h"
#include "../ui_text.h"

enum { FONT_CELL_W = 4, FONT_CELL_H = 8, ROCK_W = 284, ROCK_H = 183, INSET_W = 67, INSET_H = 73, MAX_DRAWS = 8192 };

/**
 * Defines a renderer callback that has no effect and succeeds.
 * The parameter types follow the callback; they are unnamed.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

/** One draw the engine asked of the renderer. */
typedef struct Draw {
    const uint8_t *pixels; /* the pixels of the image drawn, nullptr for a flat color */
    MoTechRect dst, src;
    uint8_t color[4];
    bool slice;
    MoTechInsets border; /* the insets of a slice in the target */
    MoTechViewport viewport; /* the part of the target the draw is cut to, all zero for the whole target */
} Draw;

typedef struct Recorder {
    Draw log[MAX_DRAWS];
    int count;
    int text_quads;
    int fail_after; /* fail the draw with this index, -1 for never */
    int draws;
} Recorder;

static Recorder rec;

/** The part of the target the next draws land in, all zero for the whole target, and the camera over it. */
static MoTechViewport g_viewport;
static MoTechCamera g_camera = {0.0f, 0.0f, 1.0f};

/**
 * Clears the recording and sets which draw fails.
 * @param fail_after the index of the draw that fails, -1 for none
 */
static void reset(int fail_after)
{
    rec.count = 0;
    rec.text_quads = 0;
    rec.draws = 0;
    rec.fail_after = fail_after;
}

/**
 * Count draw.
 * @return MOTECH_OK or the injected failure
 */
static int count_draw(void)
{
    return rec.fail_after >= 0 && rec.draws++ >= rec.fail_after ? MOTECH_ERR_IO : MOTECH_OK;
}

/**
 * Keeps one draw in the log.
 * @param draw the draw
 */
static void keep(Draw draw)
{
    /* The camera follows the viewport, so a draw stands at the same target pixels whatever part it is cut to. */
    Test_Check(g_camera.zoom == 1.0f && g_camera.x == (float)g_viewport.x && g_camera.y == (float)g_viewport.y,
               "a cut draw keeps its place on the target");
    draw.viewport = g_viewport;
    if (rec.count < MAX_DRAWS)
        rec.log[rec.count] = draw;
    ++rec.count;
}

OK_CALLBACK(r_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(r_clear, void *, MoTechColor);
/**
 * Keeps the viewport of the next draws.
 * @param self the self
 * @param viewport the viewport
 * @return MOTECH_OK
 */
static int r_viewport(void *self, MoTechViewport viewport)
{
    (void)self;
    g_viewport = viewport;
    return MOTECH_OK;
}

/**
 * Keeps the camera of the next draws.
 * @param self the self
 * @param camera the camera
 * @return MOTECH_OK
 */
static int r_camera(void *self, const MoTechCamera *camera)
{
    (void)self;
    g_camera = *camera;
    return MOTECH_OK;
}
/**
 * R quad.
 * @param self the self
 * @param q the q
 * @return the value
 */
static int r_quad(void *self, const MoTechQuad *q)
{
    (void)self;
    const int status = count_draw();
    if (status != MOTECH_OK)
        return status;
    enum { FONT_PITCH_H = FONT_CELL_H + 2 * UI_FONT_GUTTER };
    /* One count a glyph and a pass: the foreground of a row is cut into gradient bands, and only the band at the top of the
     * cell counts, as does the whole cell of a flat glyph or a shadow. */
    if (q->src.w == (float)FONT_CELL_W && q->src.h <= (float)FONT_CELL_H &&
        fmodf(q->src.y, (float)FONT_PITCH_H) == (float)UI_FONT_GUTTER)
        ++rec.text_quads;
    Draw d = {.pixels = q->image ? q->image->rgba : nullptr, .dst = q->dst, .src = q->src};
    memcpy(d.color, &q->color, sizeof d.color);
    keep(d);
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
    (void)self;
    const int status = count_draw();
    if (status != MOTECH_OK)
        return status;
    Draw d = {.pixels = s->image ? s->image->rgba : nullptr, .dst = s->dst, .slice = true, .border = s->dst_border};
    memcpy(d.color, &s->color, sizeof d.color);
    keep(d);
    return MOTECH_OK;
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
 * Answers a reload with success.
 * @param self the self
 * @return MOTECH_OK
 */
static int r_reload(void *self)
{
    (void)self;
    return MOTECH_OK;
}

/**
 * Api of.
 * @return the value
 */
static MoTechRendererApi api_of(void)
{
    return (MoTechRendererApi){&rec,   r_begin, r_clear, r_viewport, r_camera, r_quad,
                               r_slice, r_mesh,  r_end,   r_read,     r_reload};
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
 * Tells whether two numbers agree.
 * @param a the a
 * @param b the b
 * @param tol the tolerance
 * @return true when within tol
 */
static bool near(float a, float b, float tol)
{
    return fabsf(a - b) <= tol;
}

/** Whether the event bits of a tick hold one event. */
static bool raised(int events, int which)
{
    return ((unsigned)events & (unsigned)which) != 0u;
}

/** Splits a 0xAARRGGBB theme color into the RGBA bytes a draw carries. */
static void rgba_of(uint32_t argb, uint8_t out[4])
{
    out[0] = (uint8_t)(argb >> 16u);
    out[1] = (uint8_t)(argb >> 8u);
    out[2] = (uint8_t)argb;
    out[3] = (uint8_t)(argb >> 24u);
}

/** Whether a draw is in the colour of a chosen row: every channel 0.9 to 1.25 times the theme's, held to 255. */
static bool chosen_shade(const Draw *d, uint32_t argb)
{
    uint8_t base[4];
    rgba_of(argb, base);
    bool in = true;
    for (int c = 0; c < 4; ++c)
        in = in && d->color[c] >= lroundf(fminf((float)base[c] * 0.9f, 255.0f)) &&
             d->color[c] <= lroundf(fminf((float)base[c] * 1.25f, 255.0f));
    return in;
}

/** Whether two rectangles hold the same four values. */
static bool same_rect(MoTechRect a, MoTechRect b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

/**
 * Counts the draws of one image.
 * @param pixels the pixels that name the image
 * @return the count
 */
static int drawn(const uint8_t *pixels)
{
    int count = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        count += rec.log[i].pixels == pixels;
    return count;
}

/**
 * Finds the rectangle that holds every draw of one image.
 * @param pixels the pixels that name the image
 * @param out the union rectangle
 * @return the draws found
 */
static int bounds(const uint8_t *pixels, MwuiRect *out)
{
    int found = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        if (rec.log[i].pixels != pixels)
            continue;
        const MoTechRect d = rec.log[i].dst;
        if (!found) {
            *out = (MwuiRect){d.x, d.y, d.x + d.w, d.y + d.h};
        } else {
            out->x0 = fminf(out->x0, d.x);
            out->y0 = fminf(out->y0, d.y);
            out->x1 = fmaxf(out->x1, d.x + d.w);
            out->y1 = fmaxf(out->y1, d.y + d.h);
        }
        ++found;
    }
    return found;
}

/**
 * Sets a scene and steps its opening to the end.
 * @param layer the layer
 * @param scene the scene
 * @return true when the scene set
 */
static bool open_scene(int layer, const UI_Scene *scene)
{
    const bool ok = UI_SceneSet(layer, scene);
    for (int i = 0; i < STEPS_IN; ++i)
        UI_SceneStep(MENU_STEP, nullptr);
    return ok;
}

/**
 * Finds a row of a layer by id.
 * @param layer the layer
 * @param id the id
 * @param out the row
 * @return true when found
 */
static bool row_of(int layer, int id, UI_SceneRow *out)
{
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int n = UI_SceneRows(layer, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < n; ++i) {
        if (rows[i].id == id) {
            *out = rows[i];
            return true;
        }
    }
    return false;
}

static const MwuiNode g_pair_rows[] = {
    {.kind = MWUI_BUTTON, .id = 71, .text_key = "back"},
    {.kind = MWUI_BUTTON, .id = 72, .text_key = "back"},
};
static const MwuiNode g_free_stack[] = {{.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(g_pair_rows)}};
static const MwuiNode g_wide_stack[] = {{.kind = MWUI_PANEL, .id = 80, .stretch = 1, MWUI_CHILDREN(g_pair_rows)}};
static const MwuiNode g_free_root = {.kind = MWUI_VBOX, .id = 90, MWUI_CHILDREN(g_free_stack)};
static const MwuiNode g_wide_root = {.kind = MWUI_VBOX, .id = 91, MWUI_CHILDREN(g_wide_stack)};

/**
 * Checks that panels stand centred at their own size at three window shapes and a stretched panel fills its cross size.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_panels_centred(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float sizes[3][2] = {{1280, 720}, {2560, 1080}, {1024, 768}};
    for (int s = 0; s < 3; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        const UI_Scene free_scene = {.root = &g_free_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &free_scene), "a scene with a free panel sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the free panel scene draws");
        UI_SceneRow panel;
        Test_Check(row_of(UI_LAYER_MENU, 70, &panel), "the panel is listed");
        Test_Check(near((panel.x0 + panel.x1) * 0.5f, 0.5f, 1e-3f), "a free panel is centred across");
        const float width = (panel.x1 - panel.x0) * tw;
        Test_Check(width >= theme->spacing.panel_min_w * scale - 0.5f && width <= theme->spacing.panel_max_w * scale + 0.5f,
                   "a free panel is held between the panel minimum and maximum widths");
        Test_Check(width < tw * 0.8f, "a free panel is never stretched to the window");

        const UI_Scene wide_scene = {.root = &g_wide_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words};
        Test_Check(open_scene(UI_LAYER_MENU, &wide_scene), "a scene with a stretched panel sets");
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the stretched panel scene draws");
        UI_SceneRow wide;
        Test_Check(row_of(UI_LAYER_MENU, 80, &wide) && near(wide.x0, 0.0f, 1e-3f) && near(wide.x1, 1.0f, 1e-3f),
                   "a panel with stretch keeps the full cross size");

        static const MwuiNode root_rows[] = {{.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}};
        static const MwuiNode root_panel = {.kind = MWUI_PANEL, .id = 60, MWUI_CHILDREN(root_rows)};
        const UI_Scene root_scene = {.root = &root_panel, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words};
        Test_Check(open_scene(UI_LAYER_MENU, &root_scene), "a root panel sets");
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the root panel draws");
        UI_SceneRow root;
        Test_Check(row_of(UI_LAYER_MENU, 60, &root) && near((root.x0 + root.x1) * 0.5f, 0.5f, 1e-3f) &&
                       near((root.y0 + root.y1) * 0.5f, 0.5f, 1e-3f) &&
                       (root.x1 - root.x0) * tw <= theme->spacing.panel_max_w * scale + 0.5f,
                   "a root panel is centred in both axes at its own size");
    }
    UI_SceneClearAll();
}

/**
 * Checks the uniform aspect of the menu at every size of the shared matrix and at the ultrawide, super ultrawide, square
 * and portrait shapes: the panel keeps one pixel size per design unit on both axes whatever the window shape, stands
 * centred, and the rock wallpaper covers the whole window with one uniform zoom.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_uniform_aspect(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const TestMatrixSize extra[] = {{2560, 1080, "21:9"}, {3840, 1080, "32:9"}, {1080, 1080, "1:1"},
                                           {800, 1280, "800x1280"}};
    const uint8_t *rock_px = UI_AssetsRock(assets)->rgba;
    static const MwuiNode root_panel = {.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(g_pair_rows)};
    float base_w = 0.0f, base_h = 0.0f;
    const size_t total = TEST_MATRIX_SIZE_COUNT + sizeof extra / sizeof extra[0];
    for (size_t k = 0; k < total; ++k) {
        const TestMatrixSize *size = k < TEST_MATRIX_SIZE_COUNT ? &test_matrix_sizes[k] : &extra[k - TEST_MATRIX_SIZE_COUNT];
        const float tw = (float)size->width, th = (float)size->height;
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        const UI_Scene free_scene = {.root = &root_panel, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words, .backdrop = UI_BACKDROP_ROCK};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &free_scene), "a rock scene with a root panel sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the menu draws at every matrix size");
        UI_SceneRow panel;
        Test_Check(row_of(UI_LAYER_MENU, 70, &panel), "the panel is listed");
        const float pw = (panel.x1 - panel.x0) * tw / scale, ph = (panel.y1 - panel.y0) * th / scale;
        if (k == 0) {
            base_w = pw;
            base_h = ph;
        }
        Test_Check(near(pw, base_w, base_w * 2e-3f) && near(ph, base_h, base_h * 2e-3f),
                   "the panel is the same size in design units on both axes at every window shape");
        Test_Check(near((panel.x0 + panel.x1) * 0.5f, 0.5f, 1e-3f) && near((panel.y0 + panel.y1) * 0.5f, 0.5f, 1e-3f),
                   "the panel stands in the centre of the window");
        const Draw *rock = nullptr;
        for (int i = 0; i < rec.count && i < MAX_DRAWS && !rock; ++i)
            rock = rec.log[i].pixels == rock_px ? &rec.log[i] : nullptr;
        Test_Check(rock && near(rock->dst.x, 0.0f, 1e-3f) && near(rock->dst.y, 0.0f, 1e-3f) &&
                       near(rock->dst.w, tw, tw * 1e-5f) && near(rock->dst.h, th, th * 1e-5f),
                   "the rock fills the window edge to edge");
        Test_Check(rock && near(rock->dst.w / rock->src.w, rock->dst.h / rock->src.h, rock->dst.w / rock->src.w * 1e-3f),
                   "the rock zooms with one uniform scale on both axes");
    }
    UI_SceneClearAll();
}

/**
 * Checks that every glyph of the menu words keeps the square pixel of its atlas at every window shape, from the super
 * ultrawide to the portrait strip and the very large target: one horizontal and one vertical scale, equal, and the glyph
 * height the same share of the window height whatever the width.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_square_pixels(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float sizes[8][2] = {{1920, 1080}, {2560, 1080}, {3840, 1080}, {1080, 1080},
                                      {1337, 777},  {419, 1999},  {20000, 10984}, {1024, 768}};
    static const MwuiNode root_panel = {.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(g_pair_rows)};
    const uint8_t *font_px = UI_AssetsInkFont(assets)->banks[0]->rgba;
    float base_h = 0.0f;
    for (int s = 0; s < 8; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        const UI_Scene scene = {.root = &root_panel, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .text = words, .backdrop = UI_BACKDROP_ROCK};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a menu scene sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the menu draws");
        int glyphs = 0;
        /* A glyph is one quad whose edges snap to whole target pixels. The edge of the width moves by up to one target
         * pixel over the inked columns, so the vertical scale of the glyph holds to within that error carried down the cell
         * height and one more pixel of the height itself. */
        float band_dst_h = 0.0f, band_src_h = 0.0f, band_src_w = 1.0f, band_across = 0.0f, band_x = -1.0f, band_src_x = -1.0f;
        for (int i = 0; i <= rec.count && i <= MAX_DRAWS; ++i) {
            const bool real = i < rec.count && i < MAX_DRAWS;
            const bool glyph = real && rec.log[i].pixels == font_px && rec.log[i].src.w > 0.0f;
            const bool same = glyph && rec.log[i].dst.x == band_x && rec.log[i].src.x == band_src_x;
            if (band_src_h > 0.0f && !same) {
                Test_Check(fabsf(band_across * band_src_h - band_dst_h) <= 1.0f + band_src_h / band_src_w,
                           "a glyph has the same scale across and down");
                band_dst_h = band_src_h = 0.0f;
            }
            if (!glyph)
                continue;
            if (!same)
                ++glyphs;
            band_x = rec.log[i].dst.x;
            band_src_x = rec.log[i].src.x;
            band_across = rec.log[i].dst.w / rec.log[i].src.w;
            band_src_w = rec.log[i].src.w;
            band_dst_h += rec.log[i].dst.h;
            band_src_h += rec.log[i].src.h;
        }
        Test_Check(glyphs > 0, "the menu words are drawn through the font atlas");
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        UI_SceneRow panel;
        Test_Check(row_of(UI_LAYER_MENU, 70, &panel), "the panel is listed");
        const float panel_w = (panel.x1 - panel.x0) * tw, panel_h = (panel.y1 - panel.y0) * th;
        if (s == 0)
            base_h = panel_h / scale;
        Test_Check(near(panel_h / scale, base_h, base_h * 2e-3f), "the panel is as tall in design units at every shape");
        Test_Check(panel_w <= tw + 0.5f && panel_w <= theme->spacing.panel_max_w * scale + 0.5f,
                   "the panel width never follows the window width");
    }
    UI_SceneClearAll();
}

/**
 * Tells whether a draw is a part of a pane of glass: a flat color that is dim, warm and clear enough for the stone.
 * @param d the draw
 * @return true for a part of a pane
 */
static bool is_pane(const Draw *d)
{
    return !d->pixels && d->color[0] > 0 && d->color[0] <= 140 && d->color[0] >= d->color[1] && d->color[1] >= d->color[2] &&
           d->color[3] > 0 && d->color[3] < 255;
}

/** The alpha of a copy in the near ring of the shadow of a word, 0.30 of all, and in the far ring, 0.18. */
enum { SHADOW_NEAR = 77, SHADOW_FAR = 46 };

/**
 * Checks that the shadow of the first letter of the frame stands around it by whole pixels, 2 and 4 of them in a picture of 1080
 * lines that is wide enough, in proportion in any other, and that the letter is drawn over it.
 * @param ink the pixels of the menu font
 * @param th the height of the picture
 */
static void check_shadow_reach(const uint8_t *ink, float th)
{
    enum { COPIES = 8 };
    static const float corners[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    enum { LETTERS_MAX = 32 };
    const Draw *under[COPIES * LETTERS_MAX] = {nullptr}, *face = nullptr;
    int count = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS && !face; ++i) {
        const Draw *d = &rec.log[i];
        if (d->pixels != ink)
            continue;
        if (d->color[0] != 0)
            face = d;
        else if (count < COPIES * LETTERS_MAX)
            under[count++] = d;
    }
    Test_Check(face && count > 0 && count % COPIES == 0, "the first line is drawn over its eight copies");
    /* every copy is the whole line, so its first letter leads each eighth of the draws */
    const Draw *copies[COPIES];
    const size_t letters = (size_t)count / COPIES;
    for (size_t i = 0; i < COPIES; ++i)
        copies[i] = under[i * letters];
    const float inner = copies[1]->dst.x - face->dst.x, outer = copies[COPIES - 1]->dst.x - face->dst.x;
    Test_Check(inner >= 1.0f && outer > inner && inner == roundf(inner) && outer == roundf(outer), "each ring is whole pixels out");
    Test_Check(inner <= fmaxf(1.0f, 2.0f * th / 1080.0f + 0.5f) && outer <= fmaxf(2.0f, 4.0f * th / 1080.0f + 0.5f),
               "the rings keep their share of the picture");
    for (int i = 0; i < COPIES; ++i) {
        const float reach = i < 4 ? inner : outer;
        const MoTechRect at = copies[i]->dst;
        Test_Check(at.x == face->dst.x + corners[i % 4][0] * reach && at.y == face->dst.y + corners[i % 4][1] * reach &&
                       at.w == face->dst.w && at.h == face->dst.h,
                   "a copy has the shape of its letter, out to its corner");
    }
}

/**
 * Checks a panel of glass at every size of the matrix: as wide as its rows ask and no wider, the highlight under the chosen row alone, the
 * glass under the words, its dark bands once more over them, and the words in the exact colors of the glass over their shadow.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_glass(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { PANEL = 66, LIT = 67, IDLE = 68 };
    static const float width = 122.5f, tall = 102.65f;
    static const MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = LIT, .text_key = "title", .min_h = 40.0f},
        {.kind = MWUI_BUTTON, .id = IDLE, .text_key = "back", .min_h = 42.25f},
    };
    static const MwuiNode middle[] = {
        {.kind = MWUI_SPACER, .weight = 1.0f},
        {.kind = MWUI_PANEL, .id = PANEL, .min_w = 122.5f, .pad_y = 9.2f, MWUI_CHILDREN(rows)},
        {.kind = MWUI_SPACER, .weight = 1.0f}};
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(middle)};
    const uint8_t *ink = UI_AssetsInkFont(assets)->banks[0]->rgba;
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = LIT, .backdrop = UI_BACKDROP_ROCK, .text = words};
    for (size_t k = 0; k < TEST_MATRIX_SIZE_COUNT; ++k) {
        const float tw = (float)test_matrix_sizes[k].width, th = (float)test_matrix_sizes[k].height;
        const float scale = fminf(tw / theme->design_w, th / theme->design_h);
        UI_SceneClearAll();
        Test_Check(UI_SceneShow(UI_LAYER_MENU, &scene), "a glass scene stands");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the glass draws at every matrix size");
        UI_SceneRow box;
        Test_Check(row_of(UI_LAYER_MENU, PANEL, &box) && near((box.x1 - box.x0) * tw, width * scale, 2.0f) &&
                       near((box.y1 - box.y0) * th, tall * scale, 2.0f),
                   "the glass is as wide and as tall as its rows ask");
        UI_SceneRow chosen_row;
        Test_Check(row_of(UI_LAYER_MENU, LIT, &chosen_row), "the chosen row is listed");
        const uint8_t *const light = UI_AssetsSkin(assets, MWUI_SKIN_BUTTON_FOCUS)->rgba;
        int lit = 0, idle = 0, near_ring = 0, far_ring = 0, skins = 0, light_at = -1, last_word = -1, first_word = -1, last_pane = -1, first_over = -1;
        float word_x0 = INFINITY, word_x1 = 0.0f;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const Draw *d = &rec.log[i];
            last_pane = is_pane(d) ? i : last_pane;
            const bool over = !d->pixels && d->color[0] == 0 && d->color[3] > 0 && d->color[3] <= 26;
            first_over = first_over < 0 && over ? i : first_over;
            const bool word = d->pixels == ink;
            last_word = word ? i : last_word;
            first_word = word && first_word < 0 ? i : first_word;
            const bool chosen = word && chosen_shade(d, theme->color[MWUI_COLOR_GLASS_TEXT_FOCUS]);
            if (chosen) {
                word_x0 = fminf(word_x0, d->dst.x);
                word_x1 = fmaxf(word_x1, d->dst.x + d->dst.w);
            }
            lit += chosen;
            idle += word && d->color[0] == 0xA6 && d->color[1] == 0x7E && d->color[2] == 0x46 && d->color[3] == 255;
            near_ring += word && d->color[0] == 0 && d->color[3] == SHADOW_NEAR;
            far_ring += word && d->color[0] == 0 && d->color[3] == SHADOW_FAR;
            skins += d->slice;
            const bool on_row = near(d->dst.y, chosen_row.y0 * th, 0.5f) && near(d->dst.y + d->dst.h, chosen_row.y1 * th, 0.5f);
            light_at = d->slice && d->pixels == light && on_row ? i : light_at;
        }
        Test_Check(skins == 1 && light_at >= 0, "the chosen row alone has the yellow background, and the glass wears no skin");
        if (test_matrix_sizes[k].height < 240 || test_matrix_sizes[k].width < 426)
            continue;
        Test_Check(last_pane >= 0 && last_pane < light_at && light_at < first_word, "the glass lies under the background and that under the words");
        Test_Check(lit > 0 && idle > 0 && first_over > last_word, "the words stand under the dark bands in the glass colors");
        Test_Check(near_ring == 4 * (lit + idle) && far_ring == near_ring, "every letter has four soft copies in each ring");
        check_shadow_reach(ink, th);
        /* A glyph ends in three clear columns, so half of them brings the ink of a line to the middle. */
        Test_Check(near((word_x0 + word_x1) * 0.5f, tw * 0.5f + 1.5f * theme->spacing.glass_font_px * scale, 0.002f * tw + 1.5f),
                   "the ink of a line stands in the middle");
    }
    UI_SceneClearAll();
}

/**
 * Adds up how much of the stone the panes of the frame cover.
 * @return the sum of the alphas of every part, 0 for a frame with no pane
 */
static int pane_cover(void)
{
    int sum = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        sum += is_pane(&rec.log[i]) ? rec.log[i].color[3] : 0;
    return sum;
}

/**
 * Checks the static of a pane: every crackle cuts the light of the glass on its step, the light is at rest a dip later, the words
 * keep theirs, and it crackles on the way in too. A page with no pane and a still panel never crackle.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_static(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { ROW = 71, STEPS = 2400, VISITS = 400 };
    static const double step = 1.0 / 120.0;
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = ROW, .text_key = "back"}};
    static const MwuiNode pane = {.kind = MWUI_PANEL, .id = 70, MWUI_CHILDREN(rows)};
    static const MwuiNode bare = {.kind = MWUI_VBOX, .id = 70, MWUI_CHILDREN(rows)};
    const uint8_t *ink = UI_AssetsInkFont(assets)->banks[0]->rgba;
    UI_Scene scene = {.root = &pane, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                      .design_h = theme->design_h, .focus_id = ROW, .backdrop = UI_BACKDROP_ROCK, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a pane sets");
    int events = 0, rest = 0;
    for (int i = 0; i < STEPS; ++i) {
        UI_SceneStep(step, &events);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1280, 720) == MOTECH_OK && pane_cover() > 0, "the pane stands");
        rest = pane_cover() > rest ? pane_cover() : rest;
    }
    int crackles = 0, wrong = 0;
    double since = 1.0;
    for (int i = 0; i < STEPS; ++i) {
        UI_SceneStep(step, &events);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1280, 720) == MOTECH_OK, "a standing pane draws");
        const bool sounds = raised(events, MWUI_EVENT_STATIC_SOUND), dark = pane_cover() < rest;
        since = sounds ? 0.0 : since + step;
        crackles += sounds;
        wrong += sounds && !dark;
        wrong += dark && since > MWUI_FLICKER_DIP_SECONDS + 1e-6;
        for (int d = 0; d < rec.count && d < MAX_DRAWS; ++d) {
            const uint8_t *color = rec.log[d].color;
            const bool shadow = color[0] == 0 && (color[3] == SHADOW_NEAR || color[3] == SHADOW_FAR);
            wrong += rec.log[d].pixels == ink && !shadow && color[3] != 255;
        }
    }
    Test_Check(crackles > 0 && wrong == 0, "every crackle cuts the light for one dip, and the words keep theirs");

    int early = 0;
    for (int visit = 0; visit < VISITS; ++visit) {
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the pane sets again");
        while (!UI_SceneSettled(UI_LAYER_MENU)) {
            UI_SceneStep(step, &events);
            early += raised(events, MWUI_EVENT_STATIC_SOUND);
        }
    }
    Test_Check(early > VISITS / 40 && early < VISITS, "a pane can crackle while it unfolds, as the original's is armed from the start");

    for (int calm = 0; calm < 2; ++calm) {
        scene.root = calm == 0 ? &bare : &pane;
        scene.type = calm == 0 ? &UI_SCREEN_MENU : &UI_SCREEN_PAUSE;
        scene.backdrop = calm == 0 ? UI_BACKDROP_ROCK : UI_BACKDROP_PAUSE;
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page sets");
        crackles = 0;
        for (int i = 0; i < STEPS; ++i) {
            UI_SceneStep(step, &events);
            crackles += raised(events, MWUI_EVENT_STATIC_SOUND);
        }
        Test_Check(crackles == 0, "a page with no pane and a still panel never crackle");
    }
    UI_SceneClearAll();
}

/**
 * Checks that the main pane never stands still for a render while it opens, but for the frame its overshoot is held.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_smooth(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { ROW = 73, RENDERS = 4 };
    static const double step = 1.0 / 60.0;
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = ROW, .text_key = "back", .min_h = 90.0f}};
    static const MwuiNode pane = {.kind = MWUI_PANEL, .id = 72, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &pane, .theme = theme, .type = &UI_SCREEN_MAIN, .design_w = theme->design_w,
                            .design_h = theme->design_h, .focus_id = ROW, .backdrop = UI_BACKDROP_ROCK, .text = words};
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "a main pane sets");
    int held = 0, last = 0;
    for (int tick = 0; tick < 8; ++tick) { /* to the overshoot */
        UI_SceneStep(step, nullptr);
        for (int render = 1; render <= RENDERS; ++render) {
            menu_lag_set((1.0 - (double)render / RENDERS) * step);
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK, "an opening pane draws");
            float x0 = INFINITY, x1 = 0.0f, y0 = INFINITY, y1 = 0.0f;
            for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
                if (is_pane(&rec.log[i])) {
                    x0 = fminf(x0, rec.log[i].dst.x);
                    x1 = fmaxf(x1, rec.log[i].dst.x + rec.log[i].dst.w);
                    y0 = fminf(y0, rec.log[i].dst.y);
                    y1 = fmaxf(y1, rec.log[i].dst.y + rec.log[i].dst.h);
                }
            const int size = (int)(x1 - x0) + (int)(y1 - y0);
            held += size == last;
            last = size;
        }
    }
    Test_Check(held == 0, "an opening pane grows on every render");
    menu_lag_set(0.0);
    UI_SceneClearAll();
}

/** Where the picture of the console stands in the last frame drawn, or false when none was drawn. */
static bool console_left(const UI_Assets *assets, float *left)
{
    const uint8_t *steel = UI_AssetsImage(assets, UI_ART_CONSOLE_LEFT)->rgba;
    *left = INFINITY;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        if (rec.log[i].pixels == steel)
            *left = fminf(*left, rec.log[i].dst.x);
    return isfinite(*left);
}

/** Tells whether the rock of the last frame drawn leaves a window open that ends at a column. */
static bool window_ends(float column, float top)
{
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const MoTechViewport part = rec.log[i].viewport;
        if (part.width > 0 && fabsf((float)part.x - column) <= 1.0f && fabsf((float)part.y - top) <= 1.0f)
            return true;
    }
    return false;
}

/**
 * Steps a page of HONORS until its doors rest or have gone, and checks in every picture between two steps that the shift the game
 * moves its 3D by is the way the steel stands out of its place, and that the window of CAREER STATS stands there too.
 * @param assets the assets
 * @param api the renderer
 * @param owner the page
 * @param rest where its console rests
 * @param way 1 on the way in and -1 on the way out
 */
static void slide_page(const UI_Assets *assets, const MoTechRendererApi *api, int owner, float rest, int way)
{
    enum { RENDERS = 5, W = 1920, H = 1080 };
    static const double step = 1.0 / 60.0;
    int seen = 0;
    float before = way > 0 ? -INFINITY : 0.0f;
    MwuiRect window = {0};
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CAREER_VIEW, W, H, &window) == MOTECH_OK, "the fighter has a box");
    for (int tick = 0; tick < 60; ++tick) {
        UI_SceneStep(step, nullptr);
        for (int render = 1; render <= RENDERS && UI_SceneOwner(UI_LAYER_MENU) == owner; ++render) {
            float left = 0.0f;
            menu_lag_set((1.0 - (double)render / RENDERS) * step);
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, W, H) == MOTECH_OK, "a sliding page draws");
            const float shift = UI_SceneDoorShift(UI_LAYER_MENU, W, H);
            Test_Check((shift - before) * (float)way >= 0.0f && shift <= 0.0f, "the doors go one way with no jump back");
            before = shift;
            if (!console_left(assets, &left))
                continue; /* the doors are past the edge */
            Test_Check(near(left - rest, shift, 0.01f), "the 3D moves as far as the steel in every picture");
            const bool open = owner != HONORS_OWNER_CAREER || shift == 0.0f || window.x1 + shift < 2.0f;
            Test_Check(open || window_ends(window.x1 + shift, window.y0), "and the window of the fighter is cut there");
            seen += shift < 0.0f;
        }
    }
    menu_lag_set(0.0);
    Test_Check(seen > RENDERS, "the slide was seen");
}

/** The 3D of PLAYER AWARDS and CAREER STATS rides on the console it stands in, from the first picture of the page to the last. */
static void check_honors_doors(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const int pages[] = {HONORS_OWNER_AWARDS, HONORS_OWNER_CAREER};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        float rest = 0.0f;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_SceneOwner(UI_LAYER_MENU) == -1 && UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK, "the hub opens");
        for (int tick = 0; tick < 60; ++tick)
            UI_SceneStep(MENU_STEP, nullptr);
        Test_Check(UI_SceneDoorShift(UI_LAYER_MENU, 1920, 1080) == 0.0f, "a page of glass has no doors");
        Honors_Enter(pages[i]);
        Test_Check(UI_ScreenOpen(pages[i]) == MOTECH_OK && UI_SceneOwner(UI_LAYER_MENU) == HONORS_OWNER_HUB,
                   "the hub is drawn until it has folded");
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK && UI_ScreenCut(pages[i], UI_CUT_SETTLED) == MOTECH_OK, "the page stands");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK && console_left(assets, &rest) &&
                       UI_SceneDoorShift(UI_LAYER_MENU, 1920, 1080) == 0.0f,
                   "and rests");
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK && UI_ScreenOpen(pages[i]) == MOTECH_OK, "it opens over the hub");
        slide_page(assets, api, pages[i], rest, 1);
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) && UI_ScreenClose(pages[i]) == MOTECH_OK &&
                       UI_ScreenTop(UI_LAYER_MENU) == HONORS_OWNER_HUB && UI_SceneOwner(UI_LAYER_MENU) == pages[i],
                   "a page that leaves is off the stack and still drawn");
        slide_page(assets, api, pages[i], rest, -1);
        Test_Check(UI_SceneOwner(UI_LAYER_MENU) == HONORS_OWNER_HUB, "and the hub follows it");
    }
    Test_Check(UI_SceneOwner(-1) == -1 && UI_SceneOwner(UI_LAYER_COUNT) == -1 && UI_SceneDoorShift(-1, 1920, 1080) == 0.0f,
               "no layer has no page");
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Checks that every layer of the shared panes names the ends of its pane, that a picture on a pane is cut into bands that
 * clear toward both ends with no gap in the picture, and that a pane too short for its two ends is refused.
 * @param theme the theme
 * @param assets the assets, holding the image "portrait"
 * @param api the renderer
 * @param image_px the pixels of that image
 */
static void check_soft_pane(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                            const uint8_t *image_px)
{
    static const MwuiNode screen[] = {PAGE_SCREEN_GLASS(90, 187)};
    static const MwuiNode wide[] = {PAGE_WIDE_GLASS(90, 8, 105, 204)};
    for (size_t i = 0; i < sizeof screen / sizeof screen[0]; ++i)
        Test_Check(screen[i].soft.top == 18.0f && screen[i].soft.bottom == 202.0f &&
                       screen[i].soft.rows == (float)PAGE_SOFT_ROWS,
                   "every layer of the glass between the consoles clears at the same two ends");
    for (size_t i = 0; i < sizeof wide / sizeof wide[0]; ++i)
        Test_Check(wide[i].soft.top == 8.0f && wide[i].soft.bottom == 212.0f && wide[i].soft.rows == (float)PAGE_SOFT_ROWS,
                   "every layer of the wide glass clears at the same two ends");

    static const MwuiNode layer = {.kind = MWUI_IMAGE, .text_key = "portrait", .fit = MWUI_FIT_STRETCH, .alpha = 200,
                                   .cells = {0, 0, 284, 222}, .soft = {0, 222, 10}};
    static const MwuiNode page = {.kind = MWUI_PAGE, .children = &layer, .child_count = 1};
    const UI_Scene scene = {.root = &page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a soft pane sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK, "a soft pane draws");
    const float depth = 10.0f * 1080.0f / 222.0f;
    float end = 0.0f, src_end = 0.0f;
    int alpha = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        if (d->pixels != image_px)
            continue;
        Test_Check(near(d->dst.y, end, 1e-3f) && near(d->src.y, src_end, 1e-3f), "the bands leave no gap in the picture");
        const float middle = d->dst.y + d->dst.h * 0.5f;
        if (middle < depth)
            Test_Check(d->color[3] >= alpha && d->color[3] < 200, "the top end clears upward");
        else if (middle > 1080.0f - depth)
            Test_Check(d->color[3] <= alpha && d->color[3] < 200, "the bottom end clears downward");
        else
            Test_Check(d->color[3] == 200, "the pane is whole between its ends");
        alpha = d->color[3];
        end = d->dst.y + d->dst.h;
        src_end = d->src.y + d->src.h;
    }
    Test_Check(near(end, 1080.0f, 1e-3f) && alpha < 16 && drawn(image_px) > 2 * 16, "the pane reaches its end in fine steps");

    /* The bands of a part of a picture round differently in every window, and none may pass the foot of the part: the
     * game's renderer refuses the whole menu for one source past its picture, by however little. A part 3 rows high is one
     * whose shares do not come out even in a float. */
    static const MwuiNode part = {.kind = MWUI_IMAGE, .text_key = "portrait", .fit = MWUI_FIT_STRETCH,
                                  .cells = {0, 0, 284, 222}, .part = {0, 0, 8, 3}, .soft = {0, 222, 10}};
    static const MwuiNode part_page = {.kind = MWUI_PAGE, .children = &part, .child_count = 1};
    const UI_Scene part_scene = {.root = &part_page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                 .design_h = theme->design_h, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &part_scene), "a part on a soft pane sets");
    int past = 0;
    for (int tall = 240; tall <= 2160; ++tall) {
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 640.0f, (float)tall) == MOTECH_OK, "a part on a soft pane draws");
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
            past += rec.log[i].pixels == image_px && rec.log[i].src.y + rec.log[i].src.h > 3.0f;
    }
    Test_Check(past == 0, "no band of a picture passes the foot of its part");

    static const MwuiNode stub = {.kind = MWUI_FILL, .cells = {0, 0, 284, 19}, .soft = {0, 19, 10}};
    static const MwuiNode stub_page = {.kind = MWUI_PAGE, .children = &stub, .child_count = 1};
    const UI_Scene short_scene = {.root = &stub_page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &short_scene) && UI_SceneEmit(assets, api, 640, 480) == MOTECH_ERR_CONTRACT,
               "a pane too short for its two ends is refused");
    UI_SceneClearAll();
}

/**
 * Checks that every backdrop covers the target and the rock leaves no pixel uncovered at three window shapes.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene to lay each backdrop under
 * @param rock_px the pixels of the rock
 * @param inset_px the pixels of the rock inset
 */
static void check_wallpapers(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                             const UI_Scene *scene)
{
    const uint8_t *rock_px = UI_AssetsRock(assets)->rgba;
    const uint8_t *vig_px = UI_AssetsVignette(assets)->rgba;
    static const float sizes[6][2] = {{1280, 720}, {2560, 1080}, {1024, 768}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (int s = 0; s < 6; ++s) {
        const float tw = sizes[s][0], th = sizes[s][1];
        UI_Scene paper = *scene;
        paper.backdrop = UI_BACKDROP_ROCK;
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &paper), "a rock scene sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the rock draws");
        const Draw *rock = nullptr;
        for (int i = 0; i < rec.count; ++i)
            rock = rec.log[i].pixels == rock_px && !rock ? &rec.log[i] : rock;
        Test_Check(rock && near(rock->dst.x, 0.0f, 1e-3f) && near(rock->dst.y, 0.0f, 1e-3f) &&
                       near(rock->dst.w, tw, 1e-3f) && near(rock->dst.h, th, 1e-3f),
                   "the rock covers the whole target with no uncovered pixel");
        const float rock_w = ROCK_W * MENU_ROCK_ZOOM, rock_h = ROCK_H * MENU_ROCK_ZOOM;
        Test_Check(rock && rock->src.x >= -1e-3f && rock->src.y >= -1e-3f && rock->src.x + rock->src.w <= rock_w + 1e-3f &&
                       rock->src.y + rock->src.h <= rock_h + 1e-3f,
                   "the rock shows a part inside the picture");
        Test_Check(rock && near(rock->dst.w / rock->src.w, rock->dst.h / rock->src.h, 1e-3f),
                   "the rock zooms with one uniform scale");
        Test_Check(rock && near(rock->src.x, (rock_w - rock->src.w) * 0.5f, 1e-2f) &&
                       near(rock->src.y, (rock_h - rock->src.h) * 0.5f, 1e-2f),
                   "the rock is centred across and down");
        Test_Check(drawn(rock_px) == 1, "the healed rock draws as one seamless quad");
    }

    UI_Scene paper = *scene;
    int draws_by_backdrop[UI_BACKDROP_LIVE + 1];
    for (int b = UI_BACKDROP_BLACK; b <= UI_BACKDROP_LIVE; ++b) {
        paper.backdrop = b;
        UI_SceneClearAll();
        UI_SceneSetWorld(false);
        Test_Check(open_scene(UI_LAYER_MENU, &paper), "a scene with a backdrop sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "a backdrop draws");
        draws_by_backdrop[b] = rec.count;
        if (b == UI_BACKDROP_BLACK) {
            static const uint8_t black[4] = {0, 0, 0, 255};
            Test_Check(rec.log[0].pixels == nullptr && memcmp(rec.log[0].color, black, 4) == 0 &&
                           near(rec.log[0].dst.w, 640.0f, 1e-3f) && near(rec.log[0].dst.h, 480.0f, 1e-3f),
                       "black is one opaque black quad edge to edge");
        }
        if (b == UI_BACKDROP_TITLE) {
            const MoTechImage *vig = UI_AssetsVignette(assets);
            Test_Check(drawn(rock_px) == 1 && drawn(vig_px) == 1,
                       "the title draws the seamless rock under one smooth vignette texture");
            /* The light the original's title leaves on the stone, by the share of the height. */
            static const struct {
                float at, light;
            } original[] = {{0.02f, 0.0f}, {0.139f, 0.345f}, {0.194f, 0.597f}, {0.35f, 1.0f}, {0.5f, 1.0f},
                            {0.7f, 1.0f}, {0.806f, 0.753f}, {0.861f, 0.448f}, {0.99f, 0.0f}};
            for (size_t i = 0; i < sizeof original / sizeof original[0]; ++i) {
                const uint8_t *line = vig->rgba + (size_t)(original[i].at * (float)vig->height) * vig->width * 4u;
                bool level = true;
                for (uint32_t x = 0; x < vig->width; ++x)
                    level = level && line[4u * x + 3u] == line[3];
                Test_Check(level, "the title fades by height alone and not toward the sides");
                Test_Check(near(1.0f - (float)line[3] / 255.0f, original[i].light, 0.04f),
                           "the title stone keeps the light of the original");
            }
        }
    }
    Test_Check(draws_by_backdrop[UI_BACKDROP_TITLE] == draws_by_backdrop[UI_BACKDROP_ROCK] + 1,
               "the title lays one vignette quad over the rock and a rock screen lays nothing");
    Test_Check(draws_by_backdrop[UI_BACKDROP_LIVE] == draws_by_backdrop[UI_BACKDROP_ROCK],
               "a live scene with no world wears the rock");
    paper.backdrop = UI_BACKDROP_LIVE;
    UI_SceneSetWorld(true);
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &paper), "a live scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK && drawn(rock_px) == 0, "a live match shows no rock");
    uint8_t dim[4];
    rgba_of(theme->color[MWUI_COLOR_BACKDROP_DIM], dim);
    Test_Check(rec.log[0].pixels == nullptr && memcmp(rec.log[0].color, dim, 4) == 0 && near(rec.log[0].dst.w, 640.0f, 1e-3f),
               "a live match is dimmed edge to edge");
    UI_SceneSetWorld(false);

    paper.backdrop = UI_BACKDROP_COUNT;
    Test_Check(!UI_SceneSet(UI_LAYER_HUD, &paper), "a backdrop past the last one is refused");
    paper.backdrop = -1;
    Test_Check(!UI_SceneSet(UI_LAYER_HUD, &paper), "a negative backdrop is refused");
    UI_SceneClearAll();
}

/**
 * Checks the open curve, the hidden words, the dismissal and the handoff of a layer.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene with a panel root and words
 * @param panel_px the pixels of the panel skin
 */
static void check_lifecycle(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                            const UI_Scene *scene, const uint8_t *panel_px)
{
    (void)theme;
    static const float open_x[STEPS_IN] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    static const float open_y[STEPS_IN] = {0.063f, 0.385f, 0.714f, 1.2f, 1.0f, 1.0f};
    const float tw = 1280.0f, th = 720.0f;
    UI_Scene opener = *scene;
    opener.backdrop = UI_BACKDROP_BLACK;
    UI_SceneClearAll();
    int events = 0;
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(events == 0, "a tick with no scene raises nothing");
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &opener) && !UI_SceneSettled(UI_LAYER_MENU), "a set scene is not settled");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "a scene that has not ticked draws");
    MwuiRect box;
    Test_Check(bounds(panel_px, &box) == 0 && rec.text_quads == 0, "a panel of no width draws nothing yet");
    UI_SceneRow full;
    Test_Check(row_of(UI_LAYER_MENU, 1, &full), "the root panel is listed");
    const float full_w = (full.x1 - full.x0) * tw, full_h = (full.y1 - full.y0) * th;
    const float cx = (full.x0 + full.x1) * 0.5f * tw, cy = (full.y0 + full.y1) * 0.5f * th;
    for (int tick = 0; tick < STEPS_IN; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        if (tick == 0)
            Test_Check(raised(events, MWUI_EVENT_OPEN_SOUND), "the first tick reports the open sound");
        else
            Test_Check(!raised(events, MWUI_EVENT_OPEN_SOUND), "the open sound is reported once");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "an opening scene draws");
        Test_Check(rec.log[0].pixels == nullptr && near(rec.log[0].dst.w, tw, 1e-3f) &&
                       near(rec.log[0].dst.h, th, 1e-3f),
                   "the wallpaper never scales while the panel opens");
        Test_Check(bounds(panel_px, &box) > 0, "the panel draws once its width is above nothing");
        Test_Check(near(box.x1 - box.x0, full_w * open_x[tick], 1.5f) && near((box.x0 + box.x1) * 0.5f, cx, 1.5f),
                   "the panel width follows the open curve about its own centre");
        if (open_y[tick] >= 0.3f)
            Test_Check(near(box.y1 - box.y0, full_h * open_y[tick], 1.5f) && near((box.y0 + box.y1) * 0.5f, cy, 1.5f),
                       "the panel height follows the open curve about its own centre");
        if (tick < STEPS_IN - 2)
            Test_Check(rec.text_quads == 0, "the words of a panel with a skin stay hidden until it rests");
        else
            Test_Check(rec.text_quads > 0, "the words show on a resting panel");
    }
    Test_Check(raised(events, MWUI_EVENT_OPENED) && UI_SceneSettled(UI_LAYER_MENU), "the last tick ends the opening");

    Test_Check(!UI_SceneDismiss(UI_LAYER_HUD) && !UI_SceneDismiss(-1) && !UI_SceneDismiss(UI_LAYER_COUNT),
               "an empty or out of range layer cannot be dismissed");
    Test_Check(UI_SceneDismiss(UI_LAYER_MENU) && !UI_SceneDismiss(UI_LAYER_MENU), "a dismissal starts once");
    MwuiAction action;
    Test_Check(UI_SceneInput(MWUI_IN_UP, 0, 0, &action) && action.kind == MWUI_ACT_NONE,
               "a closing scene drops the input and answers no action");
    for (int tick = 0; tick < STEPS_OUT; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        if (tick == 0)
            Test_Check(raised(events, MWUI_EVENT_CLOSE_SOUND), "the first tick of a closing reports the close sound");
        if (tick < STEPS_OUT - 1) {
            Test_Check(!raised(events, MWUI_EVENT_CLOSED) && UI_SceneActive(), "the closing scene stays held and drawn");
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && rec.text_quads == 0,
                       "a closing scene hides its words");
        }
    }
    Test_Check(raised(events, MWUI_EVENT_CLOSED) && !UI_SceneActive() && UI_SceneTopLayer() == -1 &&
                   UI_SceneSettled(UI_LAYER_MENU),
               "the last tick of a closing clears the scene");

    /* A queued change closes the scene, holds, then opens the next one: 6 + 1 + 6 ticks, the cues 7 ticks apart. */
    static const MwuiNode next_rows[] = {{.kind = MWUI_BUTTON, .id = 95, .text_key = "back"}};
    static const MwuiNode next_root = {.kind = MWUI_PANEL, .id = 94, MWUI_CHILDREN(next_rows)};
    const UI_Scene next = {.root = &next_root, .theme = scene->theme, .type = &UI_SCREEN_MENU, .design_w = scene->design_w,
                           .design_h = scene->design_h, .focus_id = 95, .backdrop = UI_BACKDROP_BLACK, .text = words};
    Test_Check(!UI_SceneQueue(UI_LAYER_MENU, &next) && !UI_SceneHeld(UI_LAYER_MENU), "a layer with no scene queues nothing");
    Test_Check(open_scene(UI_LAYER_MENU, &opener) && UI_SceneHeld(UI_LAYER_MENU), "the first scene opens");
    Test_Check(!UI_SceneQueue(UI_LAYER_MENU, &(UI_Scene){.root = &next_root}) && !UI_SceneQueue(UI_LAYER_COUNT, &next) &&
                   !UI_SceneHeld(UI_LAYER_COUNT),
               "a bad next scene and a bad layer are refused");
    Test_Check(UI_SceneQueue(UI_LAYER_MENU, &next) && !UI_SceneSettled(UI_LAYER_MENU),
               "a queued change leaves the layer unsettled");
    UI_SceneRow row;
    Test_Check(row_of(UI_LAYER_MENU, 1, &row) && !row_of(UI_LAYER_MENU, 94, &row), "the old scene stands until the close ends");
    Test_Check(UI_SceneInput(MWUI_IN_UP, 0, 0, &action) && action.kind == MWUI_ACT_NONE,
               "a queued change drops the input at once");
    Test_Check(UI_SceneQueue(UI_LAYER_MENU, &next), "a second change replaces the first");
    const int switch_ticks = STEPS_OUT + STEPS_BARE + STEPS_IN;
    Test_Check(switch_ticks == 6 + 1 + 6, "a switch is a close, a hold and an open");
    int close_tick = 0, open_tick = 0, close_sounds = 0, open_sounds = 0;
    for (int tick = 1; tick <= switch_ticks; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        if (raised(events, MWUI_EVENT_CLOSE_SOUND)) {
            close_tick = tick;
            ++close_sounds;
        }
        if (raised(events, MWUI_EVENT_OPEN_SOUND)) {
            open_tick = tick;
            ++open_sounds;
        }
        const bool old_stands = tick < STEPS_OUT + STEPS_BARE + 1;
        Test_Check(row_of(UI_LAYER_MENU, 1, &row) == old_stands && row_of(UI_LAYER_MENU, 94, &row) == !old_stands,
                   "the old scene stands through the close and the hold, then the next one is up");
        Test_Check(UI_SceneActive() && (UI_SceneSettled(UI_LAYER_MENU) == (tick == switch_ticks)),
                   "the layer is held the whole switch and settles on its last tick");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && rec.count > 0 && rec.log[0].pixels == nullptr &&
                       near(rec.log[0].dst.w, tw, 1e-3f),
                   "the backdrop draws on every tick of the switch, the hold included");
        const bool in_hold = tick >= STEPS_OUT && tick <= STEPS_OUT + STEPS_BARE;
        if (in_hold) {
            Test_Check(bounds(panel_px, &box) == 0 && rec.text_quads == 0, "no panel and no word draws in the hold");
            Test_Check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_NONE,
                       "the hold drops the input");
        }
    }
    Test_Check(close_sounds == 1 && open_sounds == 1 && close_tick == 1 && open_tick == close_tick + 7 &&
                   open_tick == 1 + STEPS_OUT + STEPS_BARE,
               "the close sound comes on the first tick and the open sound once, seven ticks later");
    Test_Check(raised(events, MWUI_EVENT_OPENED) && UI_SceneFocus(UI_LAYER_MENU) == 95, "the next scene opened with its focus");
    Test_Check(UI_SceneDismiss(UI_LAYER_MENU) && !UI_SceneDismiss(UI_LAYER_MENU), "the next scene dismisses");

    /* A dismissal cancels a queued change, and a layer that is closing takes a scene behind its closing. */
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &opener) && UI_SceneQueue(UI_LAYER_MENU, &next) && UI_SceneDismiss(UI_LAYER_MENU),
               "a queued change is cancelled by a dismissal");
    for (int tick = 0; tick < STEPS_OUT; ++tick)
        UI_SceneStep(MENU_STEP, nullptr);
    Test_Check(!UI_SceneActive(), "the cancelled change ends with an empty layer");
    Test_Check(open_scene(UI_LAYER_MENU, &opener) && UI_SceneDismiss(UI_LAYER_MENU), "a scene starts closing");
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(UI_SceneQueue(UI_LAYER_MENU, &next), "a closing layer takes a scene behind its closing");
    close_sounds = 0;
    open_sounds = 0;
    for (int tick = 2; tick <= switch_ticks; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        close_sounds += raised(events, MWUI_EVENT_CLOSE_SOUND);
        open_sounds += raised(events, MWUI_EVENT_OPEN_SOUND);
    }
    Test_Check(close_sounds == 0 && open_sounds == 1 && row_of(UI_LAYER_MENU, 94, &row) && UI_SceneSettled(UI_LAYER_MENU),
               "a scene queued behind a closing sounds no second close and opens on the same timeline");
    Test_Check(UI_SceneDismiss(UI_LAYER_MENU), "the layer closes after the change");
    UI_SceneClearAll();

    /* A dismissal in the hold has nothing left to close: the layer ends at once. */
    Test_Check(open_scene(UI_LAYER_MENU, &opener) && UI_SceneQueue(UI_LAYER_MENU, &next), "a change queues");
    for (int tick = 0; tick < STEPS_OUT; ++tick)
        UI_SceneStep(MENU_STEP, nullptr);
    Test_Check(UI_SceneActive() && !UI_SceneSettled(UI_LAYER_MENU) && UI_SceneDismiss(UI_LAYER_MENU) && !UI_SceneActive(),
               "a dismissal in the hold clears the layer");
    UI_SceneClearAll();
}

/**
 * Checks a calm pane of glass: it never passes its size, while its words are on it from the first tick, overshoot to 1.2
 * about the middle of the picture for one tick and leave with it.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_calm(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 91, .text_key = "title"}, {.kind = MWUI_BUTTON, .id = 92, .text_key = "back"}};
    static const MwuiNode pane = {.kind = MWUI_PANEL, .id = 90, MWUI_CHILDREN(rows)};
    static const float height[STEPS_IN] = {0.063f, 0.385f, 0.714f, 1.0f, 1.0f, 1.0f};
    const uint8_t *ink = UI_AssetsInkFont(assets)->banks[0]->rgba;
    const UI_Scene scene = {.root = &pane, .theme = theme, .type = &UI_SCREEN_RESULTS, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = 91, .backdrop = UI_BACKDROP_ROCK, .text = words};
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "a calm pane sets");
    UI_SceneRow full;
    Test_Check(row_of(UI_LAYER_MENU, 90, &full), "the pane is listed");
    const float full_h = (full.y1 - full.y0) * 720.0f;
    float tall[STEPS_IN] = {0};
    for (int tick = 0; tick < STEPS_IN + STEPS_OUT - 2; ++tick) {
        if (tick == STEPS_IN)
            Test_Check(UI_SceneSettled(UI_LAYER_MENU) && UI_SceneDismiss(UI_LAYER_MENU), "it is open after six ticks");
        UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1280, 720) == MOTECH_OK, "a folding pane draws");
        float y0 = INFINITY, y1 = 0.0f;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
            if (is_pane(&rec.log[i])) {
                y0 = fminf(y0, rec.log[i].dst.y);
                y1 = fmaxf(y1, rec.log[i].dst.y + rec.log[i].dst.h);
            }
        MwuiRect ink_box = {0.0f, 0.0f, 0.0f, 0.0f};
        Test_Check(bounds(ink, &ink_box) > 0, "the words are on the pane at every tick it is drawn");
        if (tick < STEPS_IN) {
            Test_Check(near(y1 - y0, full_h * height[tick], 2.0f), "the glass follows the curve and never passes the size");
            tall[tick] = ink_box.y1 - ink_box.y0;
        }
    }
    const float rest = tall[STEPS_IN - 1];
    Test_Check(near(tall[3], rest * 1.2f, 1.5f) && near(tall[1], rest * 0.385f, 1.5f),
               "the words scale with the rows, past the glass at the overshoot");
    UI_SceneClearAll();
}

/**
 * Checks that a screen change draws the same fractions at every matrix size and between ticks at any phase: every render
 * stands on the curve at its own time, and the wait draws no panel.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene with a panel root and words
 * @param panel_px the pixels of the panel skin
 */
static void check_switch_sizes(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                               const UI_Scene *scene, const uint8_t *panel_px)
{
    (void)theme;
    static const double phases[] = {0.0, 0.25, 0.5, 0.75, 1.0};
    UI_Scene paper = *scene;
    paper.backdrop = UI_BACKDROP_BLACK;
    int bad = 0;
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const float tw = (float)test_matrix_sizes[s].width, th = (float)test_matrix_sizes[s].height;
        UI_SceneClearAll();
        menu_lag_set(0.0);
        Test_Check(open_scene(UI_LAYER_MENU, &paper), "the scene opens at every matrix size");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the settled scene draws at the size");
        UI_SceneRow full;
        MwuiRect box = {0.0f, 0.0f, 0.0f, 0.0f};
        Test_Check(row_of(UI_LAYER_MENU, 1, &full) && bounds(panel_px, &box) > 0, "the panel is listed and drawn at the size");
        const float full_w = (full.x1 - full.x0) * tw, full_h = (full.y1 - full.y0) * th;
        Test_Check(UI_SceneQueue(UI_LAYER_MENU, &paper), "the change queues at the size");
        /* the oracle: the curves on one clock, a close from full, the bare rock, then an open from nothing */
        const double out = menu_anim_seconds(&MENU_ANIM_FOLD_OUT), start = out + MENU_BARE_SECONDS;
        for (int tick = 1; tick <= STEPS_OUT + STEPS_BARE + STEPS_IN; ++tick) {
            UI_SceneStep(MENU_STEP, nullptr);
            for (size_t p = 0; p < sizeof phases / sizeof phases[0]; ++p) {
                const double at = (tick - 1 + phases[p]) * MENU_STEP;
                const bool closes = at < out - 1e-6, opens = at > start + 1e-6;
                MenuGlass glass = {0.5f, 0.5f, 0.5f, 0.5f};
                if (closes)
                    glass = menu_anim_pose(&MENU_ANIM_FOLD_OUT, at).glass;
                else if (opens)
                    glass = menu_anim_pose(&MENU_ANIM_SPRING_IN, at - start).glass;
                const float sx = glass.x1 - glass.x0, sy = glass.y1 - glass.y0;
                menu_lag_set((1.0 - phases[p]) * MENU_STEP);
                reset(-1);
                Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "a tick of the switch draws at the size");
                box = (MwuiRect){0.0f, 0.0f, 0.0f, 0.0f};
                const int found = bounds(panel_px, &box);
                /* the nine slice of a panel narrower than its borders is not a straight fraction */
                const bool width_ok = !(sx >= 0.3f) || near(box.x1 - box.x0, full_w * sx, 1.5f);
                const bool none_ok = sx > 0.0f || !found;
                const bool height_ok = !(sx >= 0.3f && sy >= 0.3f) || near(box.y1 - box.y0, full_h * sy, 1.5f);
                if (!(width_ok && none_ok && height_ok)) {
                    ++bad;
                    (void)fprintf(stderr, "size %s tick %d phase %.2f: expected %.3f x %.3f of %.3f x %.3f\n",
                                  test_matrix_sizes[s].label, tick, phases[p], (double)sx, (double)sy, (double)full_w,
                                  (double)full_h);
                }
            }
        }
        menu_lag_set(0.0);
        Test_Check(UI_SceneSettled(UI_LAYER_MENU), "the switch ends settled at the size");
    }
    Test_Check(bad == 0, "the panel has its fraction of the full size at every size, tick and phase");
    UI_SceneClearAll();
}

/**
 * Checks that a settled rock page stands still: 200 ticks draw identical quads but for the focus pulse, the opacity of the
 * highlight and the colour of what stands in the focused row.
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene whose focus sits on a button
 * @param skin_px the pixels of each skin
 */
static void check_still(const UI_Assets *assets, const MoTechRendererApi *api, const UI_Scene *scene, uint8_t *const *skin_px)
{
    static Draw first[512];
    UI_Scene paper = *scene;
    paper.backdrop = UI_BACKDROP_ROCK;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &paper), "a rock page sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK, "the rock page draws");
    const int count = rec.count;
    Test_Check(count > 0 && count <= 512, "the page fits the record");
    memcpy(first, rec.log, (size_t)count * sizeof first[0]);
    UI_SceneRow row = {0};
    Test_Check(row_of(UI_LAYER_MENU, paper.focus_id, &row), "the focused row is listed");
    const float x0 = row.x0 * 1920.0f, x1 = row.x1 * 1920.0f, y0 = row.y0 * 1080.0f, y1 = row.y1 * 1080.0f;
    int moved = 0;
    for (int tick = 0; tick < 200; ++tick) {
        UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK && rec.count == count, "every tick draws as many quads");
        for (int i = 0; i < count; ++i) {
            const Draw *a = &first[i], *b = &rec.log[i];
            const bool pulses = a->pixels == skin_px[MWUI_SKIN_FOCUS_BAR] || a->pixels == skin_px[MWUI_SKIN_BUTTON_FOCUS];
            const float x = a->dst.x + 0.5f * a->dst.w, y = a->dst.y + 0.5f * a->dst.h;
            const bool chosen = x > x0 && x < x1 && y > y0 && y < y1 && a->dst.h <= y1 - y0 + 2.0f;
            const bool recoloured = !pulses && !chosen && memcmp(a->color, b->color, 4) != 0;
            moved += a->pixels != b->pixels || a->slice != b->slice || !same_rect(a->dst, b->dst) ||
                     !same_rect(a->src, b->src) || recoloured;
        }
    }
    Test_Check(moved == 0, "200 ticks of a settled rock page differ only in the focus pulse");
    UI_SceneClearAll();
}

/**
 * Checks that a change shows no panel for exactly 4 presented frames at 60 a second, the two pictures the original leaves the
 * rock bare.
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene with a panel root
 * @param panel_px the pixels of the panel skin
 */
static void check_presented_hold(const UI_Assets *assets, const MoTechRendererApi *api, const UI_Scene *scene,
                                 const uint8_t *panel_px)
{
    UI_Scene paper = *scene;
    paper.backdrop = UI_BACKDROP_BLACK;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &paper) && UI_SceneQueue(UI_LAYER_MENU, &paper), "a change queues");
    int bare = 0;
    for (int tick = 0; tick < STEPS_OUT + STEPS_BARE + STEPS_IN; ++tick) {
        UI_SceneStep(MENU_STEP, nullptr);
        for (int render = 0; render < 2; ++render) {
            menu_lag_set((1.0 - (0.25 + 0.5 * render)) * MENU_STEP);
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, 1280, 720) == MOTECH_OK, "a frame of the change draws");
            MwuiRect box;
            bare += bounds(panel_px, &box) == 0;
        }
    }
    menu_lag_set(0.0);
    Test_Check(bare == 4, "a change leaves the rock bare for four presented frames");
    UI_SceneClearAll();
}

/* The texels of each test picture of the sweep. Black leaves one as it arrives in another, while each picture as a whole is
 * blacker than the one before. */
enum { SWEEP_TEXELS = 4 };
static uint8_t sweep_px[MENU_SWEEP_SOLID][SWEEP_TEXELS * 4];

/** The alpha of a texel of a test picture, and 255 for the solid black after the last one. */
static float sweep_alpha(int picture, int texel)
{
    return picture == MENU_SWEEP_SOLID ? 1.0f : (float)sweep_px[picture][texel * 4 + 3] / 255.0f;
}

/** Fills the test pictures: one texel darkens, one clears, one darkens slowly and one turns black half way. */
static void fill_sweep_pictures(void)
{
    for (int i = 0; i < MENU_SWEEP_SOLID; ++i) {
        const int alpha[SWEEP_TEXELS] = {23 * i, 253 - 23 * i, 10 * i, i < 6 ? 0 : 255};
        for (int t = 0; t < SWEEP_TEXELS; ++t)
            sweep_px[i][t * 4 + 3] = (uint8_t)alpha[t];
    }
}

/** The light the recorded draws leave of a white texel, after checking that each of them only darkens the whole target. */
static float sweep_light(int texel)
{
    float light = 1.0f;
    for (int d = 0; d < rec.count; ++d) {
        const Draw *drawn_now = &rec.log[d];
        Test_Check(drawn_now->color[0] == 0 && drawn_now->color[1] == 0 && drawn_now->color[2] == 0,
                   "a sweep only darkens a white target");
        Test_Check(near(drawn_now->dst.w, 640.0f, 1e-3f) && near(drawn_now->dst.h, 480.0f, 1e-3f), "and covers all of it");
        const float alpha = drawn_now->pixels ? (float)drawn_now->pixels[texel * 4 + 3] / 255.0f : 1.0f;
        light *= 1.0f - alpha * (float)drawn_now->color[3] / 255.0f;
    }
    return light;
}

/**
 * Checks one frame of a sweep: blended, every texel stands between its two pictures by how far the next one has come, and
 * stepping, one whole picture stands.
 * @param look what the cover shows
 * @param blend whether sweeps blend
 * @return the mean light the frame leaves
 */
static float check_sweep_frame(MenuSweepLook look, bool blend)
{
    const bool solid = look.picture == MENU_SWEEP_SOLID;
    float mean = 0.0f;
    for (int t = 0; t < SWEEP_TEXELS; ++t) {
        const float light = sweep_light(t);
        const float from = 1.0f - sweep_alpha(look.picture, t);
        const float to = solid ? 0.0f : 1.0f - sweep_alpha(look.picture + 1, t);
        Test_Check(near(light, from + (to - from) * look.next, 2.5f / 255.0f), "a texel moves straight to the next picture");
        mean += light / (float)SWEEP_TEXELS;
    }
    if (!blend)
        Test_Check(look.next == 0.0f && rec.count == 1 && rec.log[0].color[3] == 255 &&
                       rec.log[0].pixels == (solid ? nullptr : sweep_px[look.picture]),
                   "a stepping sweep draws the one picture it stands at, whole");
    return mean;
}

/**
 * Checks every frame of every sweep, stepping and blended: the light left never rises, and the sweep is solid black for its hold.
 * @param assets the assets, holding the pictures of the sweep
 * @param api the renderer
 * @param cover the cover scene
 */
static void check_sweep_frames(const UI_Assets *assets, const MoTechRendererApi *api, const UI_Scene *cover)
{
    for (int s = 0; s < MENU_SWEEP_KINDS * 2; ++s) {
        const MenuSweep sweep = (MenuSweep)(s / 2);
        const bool blend = s % 2 != 0;
        const double dark = menu_sweep_dark_seconds(sweep), step = 1.0 / 240.0;
        menu_sweep_blend_set(blend);
        UI_SceneClearAll();
        menu_sweep_reset(MENU_COVER_MATCH);
        Test_Check(menu_sweep_start(MENU_COVER_MATCH, sweep) && UI_SceneShow(UI_LAYER_COVER, cover), "a cover shows");
        float last = 1.0f;
        int blended = 0;
        for (int i = 0; menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS; ++i) {
            const MenuSweepLook look = menu_sweep_shown(MENU_COVER_MATCH);
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "a cover draws");
            const float mean = check_sweep_frame(look, blend);
            Test_Check(mean <= last + 1.0f / 255.0f, "the light left never rises, between the pictures either");
            last = mean;
            blended += rec.count > 1;
            const bool solid = rec.count == 1 && rec.log[0].pixels == nullptr;
            Test_Check(solid == (i * step >= dark - 1e-6), "it is solid black for its hold and not before");
            (void)menu_sweep_step(MENU_COVER_MATCH, step);
        }
        Test_Check(blend == (blended > 0), "a sweep blends exactly while the setting says so");
    }
    menu_sweep_blend_set(false);
}

/**
 * Checks the sweeps frame by frame, and that they and a fill end on solid black over the whole target.
 * @param theme the theme
 * @param assets the assets, holding the pictures of the sweep
 * @param api the renderer
 */
static void check_sweep_and_fill(const MwuiTheme *theme, UI_Assets *assets, const MoTechRendererApi *api)
{
    MoTechImage pictures[MENU_SWEEP_SOLID];
    fill_sweep_pictures();
    for (int i = 0; i < MENU_SWEEP_SOLID; ++i) {
        pictures[i] = (MoTechImage){SWEEP_TEXELS, 1, sweep_px[i]};
        Test_Check(UI_AssetsAddImage(assets, menu_sweep_key(i), &pictures[i]) == MOTECH_OK, "a picture of the sweep is added");
    }
    const UI_Scene cover = {.root = UI_CoverTree(MENU_COVER_MATCH), .theme = theme, .type = &UI_SCREEN_COVER,
                            .design_w = theme->design_w, .design_h = theme->design_h, .backdrop = UI_BACKDROP_CLEAR, .text = words};
    Test_Check(UI_AssetsSweepBlend(assets, 0) == nullptr, "no blend is built before a sweep is prepared");
    Test_Check(UI_AssetsPrepare(assets, nullptr, cover.root) == MOTECH_OK, "a sweep is prepared");
    Test_Check(UI_AssetsSweepBlend(assets, 0) != nullptr && UI_AssetsSweepBlend(assets, MENU_SWEEP_SOLID - 1) == nullptr,
               "every picture but the last has a blend");
    check_sweep_frames(assets, api, &cover);
    menu_sweep_reset(MENU_COVER_MATCH);
    static const MwuiNode fill = {.kind = MWUI_FILL};
    const UI_Scene solid = {.root = &fill, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &solid), "a fill scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 1337, 777) == MOTECH_OK && rec.count > 0, "a fill draws");
    const Draw *top = &rec.log[rec.count - 1];
    static const uint8_t opaque_black[4] = {0, 0, 0, 255};
    Test_Check(top->pixels == nullptr && memcmp(top->color, opaque_black, 4) == 0 && top->dst.x == 0.0f && top->dst.y == 0.0f &&
                   top->dst.w == 1337.0f && top->dst.h == 777.0f,
               "a fill covers the whole target in opaque black");
    /* A shade fades one way or the other, and a gold fill is the gold of the archive's lines. */
    for (int way = -1; way <= 1; way += 2) {
        const MwuiNode shade_node = {.kind = MWUI_FILL, .alpha = 200, .fade_down = way, .cells = {0, 0, 284, 222}};
        const MwuiNode shade_page = {.kind = MWUI_PAGE, .children = &shade_node, .child_count = 1};
        const UI_Scene shade = {.root = &shade_page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .text = words};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &shade), "a shade sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "a shade draws");
        int first = 0, last = 0;
        for (int i = 0; i < rec.count; ++i) {
            if (rec.log[i].pixels || rec.log[i].color[3] == 255)
                continue;
            if (first == 0)
                first = rec.log[i].color[3];
            last = rec.log[i].color[3];
        }
        Test_Check(way > 0 ? first > 190 && last < 10 : first < 10 && last > 190, "a shade fades down or up");
        UI_SceneClearAll();
    }
    static const MwuiNode gold_line = {.kind = MWUI_FILL, .gold = 1};
    const UI_Scene gold_scene = {.root = &gold_line, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                 .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &gold_scene), "a gold line sets");
    reset(-1);
    static const uint8_t gold[4] = {0xEE, 0x9C, 0x00, 255};
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK && rec.count > 0 &&
                   memcmp(rec.log[rec.count - 1].color, gold, 4) == 0,
               "a gold line draws in the gold of the archive");
    static const MwuiNode tinted = {.kind = MWUI_FILL, .rgb = 0x2EC27E, .gold = 1};
    const UI_Scene tinted_scene = {.root = &tinted, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                   .design_h = theme->design_h, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &tinted_scene), "a coloured fill sets");
    reset(-1);
    static const uint8_t own[4] = {0x2E, 0xC2, 0x7E, 255};
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK && rec.count > 0 &&
                   memcmp(rec.log[rec.count - 1].color, own, 4) == 0,
               "a fill with a colour of its own draws in it");
    UI_SceneClearAll();
}

/**
 * Tells whether a draw shows a bank of the menu font other than the white one.
 * @param assets the assets
 * @param pixels the pixels the draw shows
 * @return true for one of those banks
 */
static bool gold_bank(const UI_Assets *assets, const uint8_t *pixels)
{
    const UI_Font *font = UI_AssetsFont(assets);
    for (int b = 0; b < font->metrics.bank_count; ++b)
        if (b != UI_FONT_STYLE_HIGHLIGHT && font->banks[b]->rgba == pixels)
            return true;
    return false;
}

/**
 * Checks the rows of a pause scene: the white bank at full opacity, a flat bar under the focused row and no row skin, and a
 * disabled row in its own tint.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param white_px the pixels of the white bank
 * @param skin_px the pixels of each skin
 */
static void check_pause_rows(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                             const uint8_t *white_px, uint8_t *const *skin_px)
{
    static const MwuiNode rows[] = {
        {.kind = MWUI_BUTTON, .id = 71, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 72, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 73, .text_key = "back", .disabled = 1},
    };
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 70, .skin = MWUI_SKIN_PAUSE_BACKING, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_PAUSE, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = 72, .backdrop = UI_BACKDROP_PAUSE, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a pause scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "the pause scene draws");
    UI_SceneRow row;
    Test_Check(row_of(UI_LAYER_MENU, 72, &row), "the focused row is listed");
    int bar_at = -1, first_glyph = -1, white = 0, dim = 0;
    for (int i = 0; i < rec.count; ++i) {
        const Draw *d = &rec.log[i];
        static const uint8_t box[4] = {255, 255, 255, 0x15};
        if (d->pixels == nullptr && memcmp(d->color, box, 4) == 0 && near(d->dst.x, row.x0 * 640.0f, 0.5f) &&
            near(d->dst.y, row.y0 * 480.0f, 0.5f))
            bar_at = i;
        if (d->pixels == white_px) {
            first_glyph = first_glyph < 0 ? i : first_glyph;
            Test_Check(d->color[0] == 255 && d->color[1] == 255 && d->color[2] == 255 && d->color[3] == 255,
                       "a pause word is white at full opacity, focused or not");
            ++white;
        }
        dim += d->pixels != white_px && d->src.w == (float)FONT_CELL_W &&
               d->color[3] == (uint8_t)(theme->color[MWUI_COLOR_PAUSE_TEXT_DISABLED] >> 24u);
    }
    Test_Check(white == 2 * (int)strlen("GOBACK") && dim > 0, "two rows read from the white bank and the disabled one dim");
    Test_Check(bar_at >= 0 && bar_at < first_glyph, "the focused row has a transparent white box under its words");
    Test_Check(drawn(skin_px[MWUI_SKIN_BUTTON]) == 0 && drawn(skin_px[MWUI_SKIN_BUTTON_FOCUS]) == 0 && drawn(skin_px[MWUI_SKIN_FOCUS_BAR]) == 0,
               "and no pause row wears a yellow skin");
    UI_SceneClearAll();
}

/**
 * Checks the rows of a menu page: every row reads the normal gold bank, swinging about alpha 200 under the focus, 100 elsewhere and 50
 * when greyed, at one font scale whatever the row's height, and a caption that is no row is opaque.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_row_words(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .id = 60, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 61, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 62, .text_key = "back"},
        {.kind = MWUI_BUTTON, .id = 63, .text_key = "back", .disabled = 1},
        {.kind = MWUI_BUTTON, .id = 64, .text_key = "back", .min_h = 30.0f},
    };
    static const uint8_t alphas[] = {255, 200, 100, 50, 100};
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 59, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = 61, .backdrop = UI_BACKDROP_ROCK, .text = words};
    const uint8_t *gold = UI_AssetsFont(assets)->banks[0]->rgba;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of rows sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK, "a page of rows draws");
    const float pixel = 1080.0f / theme->design_h * theme->spacing.font_px;
    Test_Check(near(pixel, 1440.0f / 284.0f, 1e-3f), "a font pixel is one column of the 284 column grid at 4:3");
    for (size_t k = 0; k < sizeof rows / sizeof rows[0]; ++k) {
        UI_SceneRow row;
        Test_Check(row_of(UI_LAYER_MENU, rows[k].id, &row), "the row is listed");
        const float y0 = row.y0 * 1080.0f, y1 = row.y1 * 1080.0f;
        int glyphs = 0;
        for (int i = 0; i < rec.count; ++i) {
            const Draw *d = &rec.log[i];
            const float height = ui_test_cell_height(d->dst.h, d->src.h, FONT_CELL_H);
            if (d->src.w != (float)FONT_CELL_W || height < 0.0f || d->dst.y < y0 - 1.0f ||
                d->dst.y + d->dst.h > y1 + 1.0f)
                continue;
            ++glyphs;
            const bool idle = d->color[0] == 255 && d->color[1] == 255 && d->color[2] == 255 && d->color[3] == alphas[k];
            const bool focused = rows[k].id == scene.focus_id;
            Test_Check(d->pixels == gold && (focused ? chosen_shade(d, theme->color[MWUI_COLOR_ROW_FOCUS]) : idle),
                       "a row draws the gold bank in the colour of its state");
            Test_Check(near(d->dst.w, (float)FONT_CELL_W * pixel, 1.01f) && near(height, (float)FONT_CELL_H * pixel, 1.01f),
                       "every row, heading and prompt draws at the one font scale");
        }
        Test_Check(glyphs == (int)strlen("GOBACK"), "the row draws every letter");
    }
    UI_SceneClearAll();
}

/**
 * Checks that the wallpaper of a page with window viewports covers every pixel around them once and none of them, that the
 * same page with no window draws one uncut wallpaper, and that the draws after the wallpaper are not cut.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_windows(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode panel = {.kind = MWUI_PANEL, .cells = {100, 4, 84, 214}};
    const uint8_t *rock = UI_AssetsRock(assets)->rgba;
    static const float sizes[][2] = {{320, 180}, {240, 320}, {97, 61}, {7, 5}, {1, 1}};
    static uint8_t covered[320 * 320];
    for (int window = 0; window < 2; ++window) {
        static const MwuiCells bays[4] = {{18, 12, 66, 83}, {18, 129, 66, 80}, {200, 12, 66, 83}, {200, 129, 66, 80}};
        MwuiNode body[5] = {panel};
        for (int v = 0; v < 4; ++v)
            body[v + 1] = (MwuiNode){.kind = MWUI_VIEWPORT, .id = 80 + v, .window = window, .cells = bays[v]};
        const MwuiNode root = {.kind = MWUI_PAGE, .children = body, .child_count = 5};
        const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                                .backdrop = UI_BACKDROP_ROCK, .text = words};
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
            const int w = (int)sizes[s][0], h = (int)sizes[s][1];
            UI_SceneClearAll();
            Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with bays sets");
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, (float)w, (float)h) == MOTECH_OK, "a page with bays draws");
            Test_Check(g_viewport.width == 0 && g_viewport.height == 0 && g_camera.x == 0.0f && g_camera.y == 0.0f,
                       "the whole target is back after the wallpaper");
            memset(covered, 0, sizeof covered);
            for (int i = 0; i < rec.count; ++i) {
                const MoTechViewport cut = rec.log[i].viewport;
                if (rec.log[i].pixels != rock)
                    continue;
                Test_Check(window || cut.width == 0, "a page with no window draws its wallpaper uncut");
                const int x1 = cut.width ? cut.x + cut.width : w, y1 = cut.width ? cut.y + cut.height : h;
                for (int y = cut.y; y < y1; ++y)
                    for (int x = cut.x; x < x1; ++x)
                        ++covered[y * w + x];
            }
            /* A bay of a tiny target can reach its corner, so the count is that of the most covered pixel. */
            uint8_t layers = 0;
            for (int i = 0; i < w * h; ++i)
                layers = covered[i] > layers ? covered[i] : layers;
            Test_Check(layers > 0, "the wallpaper covers the target around the windows");
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    bool open = false;
                    for (int v = 0; window && v < 4; ++v) {
                        const MwuiRect bay = mwui_page_box((MwuiRect){0, 0, (float)w, (float)h}, bays[v]);
                        open = open || ((float)x >= bay.x0 &&
                                        (float)x < bay.x1 && (float)y >= bay.y0 && (float)y < bay.y1);
                    }
                    Test_Check(covered[y * w + x] == (open ? 0 : layers),
                               "the wallpaper covers each pixel around the windows once and leaves every window open");
                }
            }
        }
        UI_SceneClearAll();
    }
}

/**
 * Checks that a single digit in a tall label of a row of columns, as the scores of a results table are, draws at the one
 * font scale on every target and never as tall as its label.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_digit_in_tall_label(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode cells[] = {
        {.kind = MWUI_LABEL, .id = 71, .text_key = "=7", .min_h = 90.0f, .weight = 1.0f},
        {.kind = MWUI_LABEL, .id = 72, .text_key = "=0", .min_h = 90.0f, .weight = 1.0f, .lead = 1},
        {.kind = MWUI_LABEL, .id = 73, .text_key = "=4", .min_h = 90.0f, .weight = 1.0f, .align = MWUI_ALIGN_RIGHT},
    };
    static const MwuiNode columns[] = {{.kind = MWUI_HBOX, .min_h = 90.0f, MWUI_CHILDREN(cells)}};
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 70, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(columns)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .backdrop = UI_BACKDROP_ROCK, .text = words};
    const UI_Font *font = UI_AssetsFont(assets);
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a row of digits sets");
    static const float sizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}, {3840, 2160}, {2560, 1080}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        const float line = (float)font->metrics.line_height * theme->spacing.font_px * scale;
        const float glyph = (float)font->cell_h * line / (float)font->metrics.line_height;
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "a row of digits draws");
        UI_SceneRow row;
        Test_Check(row_of(UI_LAYER_MENU, 71, &row) && (row.y1 - row.y0) * h > 4.0f * line, "the label is far taller than a line");
        int digits = 0;
        for (int i = 0; i < rec.count; ++i) {
            if (rec.log[i].pixels != font->banks[0]->rgba)
                continue;
            ++digits;
            const float height = ui_test_cell_height(rec.log[i].dst.h, rec.log[i].src.h, FONT_CELL_H);
            Test_Check(near(height, glyph, 1.01f), "a digit is the line height at the one font scale");
            Test_Check(near(rec.log[i].dst.y + height * 0.5f, (row.y0 + row.y1) * 0.5f * h, line * 0.5f),
                       "a digit stands in the middle of its label");
        }
        Test_Check(digits == 3, "each label draws its one digit");
    }
    UI_SceneClearAll();
}

/**
 * Checks the name of a row of cells in a pane of glass at every size of the matrix: its words are the ink of the glass over their
 * soft shadow, as those of any other row, and stand flush left. A caption in its place is a line of a notice, in the sprite font and
 * with no shadow.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_name_in_glass(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { NAME = 75, CELL = 76, LETTERS = sizeof "OPTIONS" - 1 };
    const uint8_t *const ink = UI_AssetsInkFont(assets)->banks[0]->rgba, *const sprite = UI_AssetsFont(assets)->banks[0]->rgba;
    for (size_t at = 0; at < 2 * TEST_MATRIX_SIZE_COUNT; ++at) {
        const TestMatrixSize *size = &test_matrix_sizes[at / 2];
        const bool caption = at % 2 != 0;
        if (size->height < 240 || size->width < 426)
            continue;
        const MwuiNode cells[] = {
            {.kind = MWUI_LABEL, .id = NAME, .text_key = "title", .min_w = 86.0f, .lead = 1, .caption = caption},
            {.kind = MWUI_BUTTON, .id = CELL, .text_key = "back", .min_w = 86.0f}};
        const MwuiNode rows[] = {{.kind = MWUI_HBOX, MWUI_CHILDREN(cells)}};
        const MwuiNode root = {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, MWUI_CHILDREN(rows)};
        const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .text = words};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a row with a name sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, (float)size->width, (float)size->height) == MOTECH_OK, size->label);
        UI_SceneRow name, cell;
        Test_Check(row_of(UI_LAYER_MENU, NAME, &name) && row_of(UI_LAYER_MENU, CELL, &cell), "the name and its cell are listed");
        const float left = name.x0 * (float)size->width, edge = cell.x0 * (float)size->width;
        uint8_t color[4];
        rgba_of(theme->color[MWUI_COLOR_GLASS_TEXT], color);
        int faces = 0, shadows = 0, sprites = 0;
        float first = INFINITY;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const Draw *d = &rec.log[i];
            if (d->dst.x >= edge)
                continue;
            const bool face = d->pixels == ink && memcmp(d->color, color, sizeof color) == 0;
            faces += face;
            shadows += d->pixels == ink && d->color[0] == 0 && (d->color[3] == SHADOW_NEAR || d->color[3] == SHADOW_FAR);
            sprites += d->pixels == sprite;
            first = face ? fminf(first, d->dst.x) : first;
        }
        if (caption) {
            Test_Check(sprites == LETTERS && faces == 0 && shadows == 0, "a caption is drawn in the sprite font with no soft shadow");
            continue;
        }
        Test_Check(faces == LETTERS && shadows == 8 * LETTERS && sprites == 0, "a name has the ink and the soft shadow of the glass");
        Test_Check(first >= left - 1.0f && first < left + 4.0f * (float)size->height / theme->design_h, "and stands flush left");
    }
    UI_SceneClearAll();
}

/** The line of the fit check, rebuilt for each ratio. */
static char g_long_line[4096];

/**
 * Answers the long line.
 * @param user unused
 * @param key unused
 * @return the line
 */
static const char *long_words(void *user, const char *key)
{
    (void)user;
    (void)key;
    return g_long_line;
}

/**
 * Checks the text fit: a caption at a fifth of its natural width is refused as full at 1080 lines and at 1x1, and one at
 * half draws nothing at 1x1 and is no error.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_text_fit(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode rows[] = {{.kind = MWUI_LABEL, .id = 9, .text_key = "long"}};
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 1, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .text = long_words};
    UI_SceneClearAll();
    Test_Check(snprintf(g_long_line, sizeof g_long_line, "%s", "A") == 1, "the caption starts as one letter");
    Test_Check(open_scene(UI_LAYER_MENU, &scene) && UI_SceneEmit(assets, api, 1920, 1080) == MOTECH_OK, "a caption sets");
    UI_SceneRow row;
    Test_Check(row_of(UI_LAYER_MENU, 9, &row), "the caption is listed");
    /* The words stand in the middle of the row at the one font scale, whatever the height of the row. */
    const UI_Font *font = UI_AssetsFont(assets);
    const float box_w = (row.x1 - row.x0) * 1920.0f;
    const float box_h = (float)font->metrics.line_height * theme->spacing.font_px * 1080.0f / theme->design_h;
    Test_Check(box_h < (row.y1 - row.y0) * 1080.0f, "the caption stands inside its row");
    const float one = UI_TextMeasure(font, "A", box_h), per = UI_TextMeasure(font, "AA", box_h) - one;
    Test_Check(per > 0.0f, "the font advances");
    static const float ratios[] = {0.2f, 0.5f};
    for (size_t k = 0; k < 2; ++k) {
        const size_t length = (size_t)lroundf((box_w / ratios[k] - one) / per) + 1u;
        Test_Check(length < sizeof g_long_line, "the caption fits its buffer");
        memset(g_long_line, 'A', length);
        g_long_line[length] = '\0';
        Test_Check(near(box_w / UI_TextMeasure(font, g_long_line, box_h), ratios[k], 0.02f), "the caption has its ratio");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920, 1080) == (k == 0 ? MOTECH_ERR_FULL : MOTECH_OK),
                   "at 1080 lines a fifth is full and a half is drawn");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1, 1) == (k == 0 ? MOTECH_ERR_FULL : MOTECH_OK) && rec.text_quads == 0,
                   "at 1x1 a fifth is full and a half draws nothing");
    }
    UI_SceneClearAll();
}

/** The seconds of one pulse of the original: 512 steps, 20 on each of its 30 draws a second. */
static const double PULSE_SECONDS = 512.0 / 20.0 / 30.0;

/**
 * Steps the menus and draws the page.
 * @param assets the assets
 * @param api the renderer
 * @param bar_px the pixels of the focus bar skin
 * @param seconds the length of the step
 * @return the opacity of the focus bar
 */
static int bar_alpha_after(const UI_Assets *assets, const MoTechRendererApi *api, const uint8_t *bar_px, double seconds)
{
    UI_SceneStep(seconds, nullptr);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "the pulsing scene draws");
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        if (rec.log[i].pixels == bar_px)
            return rec.log[i].color[3];
    Test_Check(false, "the focus bar draws");
    return 0;
}

/**
 * Checks the focus bar under the focused row and its pulse, the triangle wave of the original.
 * @param assets the assets
 * @param api the renderer
 * @param scene a scene whose focus sits on row 4
 * @param bar_px the pixels of the focus bar skin
 */
static void check_focus_bar(const UI_Assets *assets, const MoTechRendererApi *api, const UI_Scene *scene,
                            const uint8_t *bar_px)
{
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, scene), "a scene with a focused row sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "the focus bar scene draws");
    MwuiRect box;
    UI_SceneRow row;
    Test_Check(drawn(bar_px) > 0 && bounds(bar_px, &box) > 0 && row_of(UI_LAYER_MENU, 4, &row) &&
                   near(box.x0, row.x0 * 640.0f, 1.0f) && near(box.x1, row.x1 * 640.0f, 1.0f) &&
                   near(box.y0, row.y0 * 480.0f, 1.0f) && near(box.y1, row.y1 * 480.0f, 1.0f),
               "the focus bar lies under the focused row");
    int first_bar = -1, first_row = -1;
    for (int i = 0; i < rec.count; ++i) {
        first_bar = rec.log[i].pixels == bar_px && first_bar < 0 ? i : first_bar;
        first_row = rec.log[i].pixels == UI_AssetsSkin(assets, MWUI_SKIN_BUTTON_FOCUS)->rgba && first_row < 0 ? i : first_row;
    }
    Test_Check(first_bar >= 0 && first_row > first_bar, "the focus bar is drawn before the focus skin of the row");
    int low = 255, high = 0;
    for (int tick = 0; tick < 60; ++tick) {
        const int alpha = bar_alpha_after(assets, api, bar_px, MENU_STEP);
        low = alpha < low ? alpha : low;
        high = alpha > high ? alpha : high;
    }
    Test_Check(low >= 183 && low <= 188 && high >= 252, "the focus bar pulses between 0.9 and 1.25 of 1.25 of its opacity");
    int last = bar_alpha_after(assets, api, bar_px, 0.0);
    Test_Check(abs(bar_alpha_after(assets, api, bar_px, PULSE_SECONDS) - last) <= 1, "one pulse takes 512 steps at 20 a draw");
    /* Eight samples of a triangle wave move by a quarter of its swing each, but for the two that may cross a turn. */
    const double quarter = (255.0 - 255.0 * 0.9 / 1.25) / 4.0;
    int straight = 0;
    for (int eighth = 0; eighth < 8; ++eighth) {
        const int alpha = bar_alpha_after(assets, api, bar_px, PULSE_SECONDS / 8.0);
        straight += fabs(fabs((double)(alpha - last)) - quarter) <= 1.5;
        last = alpha;
    }
    Test_Check(straight >= 6, "it climbs and falls in straight lines");
    UI_SceneClearAll();
}

/**
 * Tells whether the last draws put the whole highlight of a row over its box: the bar and the light, edge to edge.
 * @param skin_px the pixels of every skin
 * @param id the row
 * @return true for a row with both
 */
static bool highlighted(uint8_t *const *skin_px, int id)
{
    const uint8_t *const parts[] = {skin_px[MWUI_SKIN_FOCUS_BAR], skin_px[MWUI_SKIN_BUTTON_FOCUS]};
    UI_SceneRow row = {0};
    Test_Check(row_of(UI_LAYER_MENU, id, &row), "the row is listed");
    const MwuiRect box = {row.x0 * 640.0f, row.y0 * 480.0f, row.x1 * 640.0f, row.y1 * 480.0f};
    int whole = 0;
    for (size_t part = 0; part < sizeof parts / sizeof parts[0]; ++part) {
        MwuiRect on = {INFINITY, INFINITY, -INFINITY, -INFINITY};
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const MoTechRect d = rec.log[i].dst;
            const float x = d.x + 0.5f * d.w, y = d.y + 0.5f * d.h;
            const bool inside = x > box.x0 && x < box.x1 && y > box.y0 && y < box.y1;
            if (rec.log[i].pixels != parts[part] || !inside)
                continue;
            on = (MwuiRect){fminf(on.x0, d.x), fminf(on.y0, d.y), fmaxf(on.x1, d.x + d.w), fmaxf(on.y1, d.y + d.h)};
        }
        whole += near(on.x0, box.x0, 1.5f) && near(on.y0, box.y0, 1.5f) && near(on.x1, box.x1, 1.5f) && near(on.y1, box.y1, 1.5f);
    }
    return whole == 2;
}

/**
 * Checks that the last draws highlight some rows of a page, no other one, and draw no thin line in a flat colour.
 * @param skin_px the pixels of every skin
 * @param ids every row of the page
 * @param count how many there are
 * @param lit one bit for each row that has the highlight, the first row the lowest
 * @param what the words of the check
 */
static void check_lit(uint8_t *const *skin_px, const int *ids, int count, unsigned lit, const char *what)
{
    bool as_named = true;
    for (int i = 0; i < count; ++i)
        as_named = as_named && highlighted(skin_px, ids[i]) == (((lit >> (unsigned)i) & 1u) != 0u);
    Test_Check(as_named, what);
    Test_Check(lit != 0u || (drawn(skin_px[MWUI_SKIN_FOCUS_BAR]) == 0 && drawn(skin_px[MWUI_SKIN_BUTTON_FOCUS]) == 0),
               "a page with no highlight draws no part of one");
    int lines = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        lines += d->pixels == nullptr && (d->dst.w <= 3.0f || d->dst.h <= 3.0f);
    }
    Test_Check(lines == 0, "no border goes around a row");
}

/**
 * Draws the open page again after an input.
 * @param assets the assets
 * @param api the renderer
 */
static void draw_again(const UI_Assets *assets, const MoTechRendererApi *api)
{
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, 640, 480) == MOTECH_OK, "the page of bare rows draws");
}

/**
 * Moves the pointer to the middle of a row and draws the page.
 * @param assets the assets
 * @param api the renderer
 * @param id the row
 */
static void point_to(const UI_Assets *assets, const MoTechRendererApi *api, int id)
{
    static uint64_t serial = 1u << 20u;
    UI_SceneRow row;
    MwuiAction action;
    Test_Check(row_of(UI_LAYER_MENU, id, &row), "the row to point to is listed");
    const MoTechPointerEvent move = {.serial = ++serial,
                                     .kind = MOTECH_POINTER_MOVE,
                                     .point = {(row.x0 + row.x1) * 320.0f, (row.y0 + row.y1) * 240.0f}};
    Test_Check(UI_ScenePointer(&move, 640.0f, 480.0f, &action) == MOTECH_OK, "the pointer moves");
    draw_again(assets, api);
}

/**
 * Checks the highlight of the bare rows of a page, which is the one of a row with a skin. It lies over the row under the focus of a
 * pad and over the one under the pointer, also where the pointer leaves the focus alone. A row that asks for none, a disabled one,
 * words and pictures stay clean.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param skin_px the pixels of every skin
 */
static void check_bare_highlight(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                                 uint8_t *const *skin_px)
{
    enum { FIRST = 401, SECOND, KEEPS, CLEAN, SHUT, SEATED };
    constexpr unsigned ON_FIRST = 1u, ON_SECOND = 2u, ON_KEEPS = 4u;
    static const int ids[] = {FIRST, SECOND, KEEPS, CLEAN, SHUT};
    const MwuiNode rows[] = {
        {.kind = MWUI_CHOICE, .id = FIRST, .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {40, 10, 200, 24}},
        {.kind = MWUI_BUTTON, .id = SECOND, .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {40, 50, 200, 12}},
        {.kind = MWUI_BUTTON, .id = KEEPS, .bare = 1, .bar = MWUI_BAR_CURSOR, .press = MWUI_PRESS_KEEPS, .cells = {40, 80, 200, 12}},
        {.kind = MWUI_BUTTON, .id = CLEAN, .bare = 1, .cells = {40, 110, 200, 12}},
        {.kind = MWUI_BUTTON, .id = SHUT, .bare = 1, .bar = MWUI_BAR_CURSOR, .disabled = 1, .cells = {40, 140, 200, 12}},
        {.kind = MWUI_LABEL, .text_key = "=GO", .bare = 1, .cells = {40, 170, 200, 12}},
    };
    const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(rows)};
    UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                      .design_h = theme->design_h, .focus_id = FIRST, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of bare rows sets");
    draw_again(assets, api);
    check_lit(skin_px, ids, 5, ON_FIRST, "the focused choice alone has the highlight");
    MwuiAction action;
    Test_Check(UI_SceneInput(MWUI_IN_DOWN, 0, 0, &action) && action.id == SECOND, "a pad steps down");
    draw_again(assets, api);
    check_lit(skin_px, ids, 5, ON_SECOND, "and the highlight goes with the focus");

    point_to(assets, api, FIRST);
    check_lit(skin_px, ids, 5, ON_FIRST, "a hover brings the highlight with the focus");
    point_to(assets, api, KEEPS);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == FIRST, "a row that keeps leaves the focus alone");
    check_lit(skin_px, ids, 5, ON_KEEPS, "and takes the one highlight under the pointer");
    UI_ScenePointerRest();
    draw_again(assets, api);
    check_lit(skin_px, ids, 5, ON_FIRST, "a pad that takes over gives it back to the focused row");
    point_to(assets, api, KEEPS);
    Test_Check(UI_SceneInput(MWUI_IN_DOWN, 0, 0, &action) && action.id == SECOND, "a pad steps past the resting pointer");
    draw_again(assets, api);
    check_lit(skin_px, ids, 5, ON_SECOND, "and only the row of the pad is lit");
    point_to(assets, api, KEEPS);
    check_lit(skin_px, ids, 5, ON_KEEPS, "a move of the mouse takes it again");
    point_to(assets, api, FIRST);
    point_to(assets, api, SHUT);
    check_lit(skin_px, ids, 5, ON_FIRST, "a disabled row has none");
    point_to(assets, api, CLEAN);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == CLEAN, "a row that asks for none still takes the focus");
    check_lit(skin_px, ids, 5, 0u, "and stays clean");

    /* A page with a cursor for every seat names the rows itself, wherever the focus of the scene is. */
    static const int seat_ids[] = {FIRST, SEATED, CLEAN};
    const MwuiNode seats[] = {
        {.kind = MWUI_BUTTON, .id = FIRST, .bare = 1, .bar = MWUI_BAR_STANDS, .seat = 1, .cells = {10, 10, 100, 12}},
        {.kind = MWUI_BUTTON, .id = SEATED, .bare = 1, .bar = MWUI_BAR_STANDS, .seat = 2, .cells = {150, 10, 100, 12}},
        {.kind = MWUI_BUTTON, .id = CLEAN, .bare = 1, .seat = 2, .cells = {150, 40, 100, 12}},
    };
    const MwuiNode seated = {.kind = MWUI_PAGE, MWUI_CHILDREN(seats)};
    scene.root = &seated;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of seats sets");
    draw_again(assets, api);
    check_lit(skin_px, seat_ids, 3, 3u, "the cursor of every seat has its highlight");
    UI_SceneClearAll();
}

/** Gives the box of a draw. */
static MwuiRect box_of_draw(const Draw *d)
{
    return (MwuiRect){d->dst.x, d->dst.y, d->dst.x + d->dst.w, d->dst.y + d->dst.h};
}

/**
 * Tells whether a colour is a yellow or an orange that reads as a line round an option.
 * @param color the colour of a flat draw
 * @return true for one
 */
static bool yellowish(const uint8_t color[4])
{
    return color[3] > 40 && color[0] > color[1] && color[1] > color[2] && color[0] > 120 && color[0] - color[2] > 80;
}

/**
 * Counts the thin yellow lines of the last picture that run along an edge of a row, a corner of one among them. A round stage has level steps
 * alone, so lines count when some are level and some upright.
 * @param row the row in pixels
 * @param scale the pixels of a design unit
 * @return how many there are
 */
static int lines_round(MwuiRect row, float scale)
{
    const float thin = 2.0f * scale, past = 4.0f * scale, across = 0.2f * (row.x1 - row.x0), down = 0.2f * (row.y1 - row.y0);
    int levels = 0, uprights = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        if (d->pixels || !yellowish(d->color))
            continue;
        const MwuiRect at = box_of_draw(d);
        const bool beside = at.y1 > row.y0 - past && at.y0 < row.y1 + past && at.x1 > row.x0 - past && at.x0 < row.x1 + past;
        const bool level = d->dst.h <= thin && d->dst.w >= across && (fabsf(at.y0 - row.y0) <= past || fabsf(at.y1 - row.y1) <= past);
        const bool upright = d->dst.w <= thin && d->dst.h >= down && (fabsf(at.x0 - row.x0) <= past || fabsf(at.x1 - row.x1) <= past);
        levels += beside && level;
        uprights += beside && upright;
    }
    return levels > 0 && uprights > 0 ? levels + uprights : 0;
}

/**
 * Finds the soft light of the last picture.
 * @param assets the assets
 * @param out receives the box of all its parts
 * @return how many parts there are, 0 for no light
 */
static int glow_of(const UI_Assets *assets, MwuiRect *out)
{
    const MoTechImage *image = UI_AssetsImage(assets, UI_SHADE_GLOW);
    Test_Check(image != nullptr, "the assets hold the picture of the light");
    return bounds(image->rgba, out);
}

/**
 * Moves the pointer to a point of the page and draws it.
 * @param assets the assets
 * @param api the renderer
 * @param x the point across in pixels
 * @param y the point down in pixels
 */
static void point_at_px(const UI_Assets *assets, const MoTechRendererApi *api, float x, float y)
{
    static uint64_t serial = 1u << 24u;
    MwuiAction action;
    const MoTechPointerEvent move = {.serial = ++serial, .kind = MOTECH_POINTER_MOVE, .point = {x, y}};
    Test_Check(UI_ScenePointer(&move, 640.0f, 480.0f, &action) == MOTECH_OK, "the pointer moves");
    draw_again(assets, api);
}

/** The parts a soft light is drawn in. */
enum { SKIN_PARTS = 9 };

/** Counts the draws of the two arrows of a selector in the last picture of the page. */
static int arrow_draws(const uint8_t *const art[2])
{
    int draws = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        draws += rec.log[i].pixels == art[0] || rec.log[i].pixels == art[1];
    return draws;
}

/**
 * Checks the lights of one selector. On an arrow that arrow alone is drawn again at its full strength, with no glow. Between the arrows,
 * once the pointer leaves, when a pad takes over and under a notice none is. No line is ever drawn round the control or an arrow. The
 * arrows of a tab selector rest dimmer than a lit one.
 * @param theme the theme
 * @param assets the assets, with the pictures of the archive
 * @param api the renderer
 * @param root the page, whose first child is the selector and whose only pictures are the two arrows
 * @param id the row
 */
static void check_arrow_lights(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api, const MwuiNode *root, int id)
{
    const UI_Scene scene = {.root = root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                            .design_h = theme->design_h, .focus_id = id, .text = words};
    const float scale = 640.0f / theme->design_w;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of a selector sets");
    draw_again(assets, api);
    MwuiRect light, arrow[2] = {0};
    Test_Check(glow_of(assets, &light) == 0, "a focus from a pad lights no arrow");
    const bool dims = root->children[0].kind == MWUI_TABS;
    const uint8_t *const art[2] = {UI_AssetsImage(assets, UI_ART_ARROW_LEFT)->rgba, UI_AssetsImage(assets, UI_ART_ARROW_RIGHT)->rgba};
    int arrows = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        if ((rec.log[i].pixels == art[0] || rec.log[i].pixels == art[1]) && arrows++ < 2) {
            arrow[arrows - 1] = box_of_draw(&rec.log[i]);
            Test_Check(!dims || rec.log[i].color[3] < 200, "a resting arrow of a tab selector is dim");
        }
    Test_Check(arrows == 2 && arrow[0].x1 < arrow[1].x0, "it draws its two arrows");
    UI_SceneRow row;
    Test_Check(row_of(UI_LAYER_MENU, id, &row), "its row is listed");
    const MwuiRect whole = {row.x0 * 640.0f, row.y0 * 480.0f, row.x1 * 640.0f, row.y1 * 480.0f};
    const float middle = 0.5f * (whole.x0 + whole.x1), y = 0.5f * (arrow[0].y0 + arrow[0].y1);

    point_at_px(assets, api, middle, y);
    Test_Check(lines_round(whole, scale) == 0, "between the arrows no line goes round the control");
    Test_Check(arrow_draws(art) == 2, "and neither arrow is lit");
    for (int right = 0; right < 2; ++right) {
        point_at_px(assets, api, 0.5f * (arrow[right].x0 + arrow[right].x1), y);
        Test_Check(lines_round(whole, scale) == 0 && lines_round(arrow[right], scale) == 0, "on an arrow no line goes round it or the control");
        Test_Check(glow_of(assets, &light) == 0, "and no glow lies behind it");
        Test_Check(arrow_draws(art) == 3, "one arrow is lit");
        const Draw *last = &rec.log[rec.count - 1];
        Test_Check((last->pixels == art[0] || last->pixels == art[1]) && last->color[3] == 255 && near(last->dst.x, arrow[right].x0, 0.01f),
                   "which is the one under the pointer at its full strength");
    }
    UI_ScenePointerRest();
    draw_again(assets, api);
    Test_Check(arrow_draws(art) == 2, "a pad that takes over clears it");
    const float at = 0.5f * (arrow[0].x0 + arrow[0].x1);
    point_at_px(assets, api, at, y);
    point_at_px(assets, api, 320.0f, 470.0f);
    Test_Check(arrow_draws(art) == 2, "and so does the pointer over empty space");
    point_at_px(assets, api, at, y);
    static const MwuiNode notice = {.kind = MWUI_PANEL, .min_w = 10.0f, .min_h = 10.0f};
    UI_Scene over = scene;
    over.root = &notice;
    over.focus_id = 0;
    Test_Check(open_scene(UI_LAYER_NOTICE, &over), "a notice opens over it");
    draw_again(assets, api);
    Test_Check(arrow_draws(art) == 2, "a page under a notice shows none");
    UI_SceneClearAll();
}

/**
 * Checks the lights under the pointer of a tab selector, of a choice, and of one with a button over its middle, as the small selectors
 * of character select have. A choice with no arrows has none.
 * @param theme the theme
 * @param assets the assets, with the pictures of the archive
 * @param api the renderer
 */
static void check_hover_lights(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { ROW = 421, TAKE };
    static const MwuiNode tab[] = {{.kind = MWUI_TABS, .id = ROW, .text_key = "=TAB", .cells = {40, 40, 200, 16}}};
    static const MwuiNode choice[] = {
        {.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .cells = {40, 40, 200, 16}},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_LEFT, .fit = MWUI_FIT_STRETCH, .turns_back = ROW, .cells = {46, 43, 4, 10}},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_RIGHT, .fit = MWUI_FIT_STRETCH, .turns_on = ROW, .cells = {230, 43, 4, 10}},
    };
    static const MwuiNode small[] = {
        {.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .cells = {40, 40, 40, 14}},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_LEFT, .fit = MWUI_FIT_STRETCH, .turns_back = ROW, .cells = {42.2f, 43.3f, 3.4f, 7.4f}},
        {.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_RIGHT, .fit = MWUI_FIT_STRETCH, .turns_on = ROW, .cells = {74.4f, 43.3f, 3.4f, 7.4f}},
        {.kind = MWUI_BUTTON, .id = TAKE, .bare = 1, .turns_back = ROW, .press = MWUI_PRESS_KEEPS, .cells = {49, 40, 22, 14}},
    };
    static const MwuiNode pages[] = {{.kind = MWUI_PAGE, MWUI_CHILDREN(tab)},
                                     {.kind = MWUI_PAGE, MWUI_CHILDREN(choice)},
                                     {.kind = MWUI_PAGE, MWUI_CHILDREN(small)}};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i)
        check_arrow_lights(theme, assets, api, &pages[i], ROW);

    static const MwuiNode bare = {.kind = MWUI_PAGE, .children = choice, .child_count = 1};
    const UI_Scene scene = {.root = &bare, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                            .design_h = theme->design_h, .focus_id = ROW, .text = words};
    MwuiRect light;
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of a choice with no arrows sets");
    point_at_px(assets, api, 0.5f * 640.0f, 48.0f * 480.0f / (float)MWUI_PAGE_ROWS);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == ROW && glow_of(assets, &light) == 0, "a choice that shows no arrows lights none");
    UI_SceneClearAll();
}

/** Counts the draws of the warm steel of the left strap in the last picture of the page. */
static int warm_draws(const UI_Assets *assets)
{
    const uint8_t *const art = UI_AssetsImage(assets, UI_ART_CONSOLE_WARM_LEFT)->rgba;
    int draws = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        draws += rec.log[i].pixels == art;
    return draws;
}

/**
 * Checks that the steel of a strap warms up under the pointer while the cursor stays on another row, for the strap as it is built and for
 * one whose button lies elsewhere in its page, as on PLAYER AWARDS. A light that marks the cursor itself stays on its row.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_strap_warms(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { STRAP = 441, ROW };
    static ConsoleStrapPage built;
    static MwuiNode rows[4];
    const ConsoleStrap strap = {.text = "ALL AWARDS", .button = "=2", .id = STRAP};
    for (int apart = 0; apart < 2; ++apart) {
        rows[0] = (MwuiNode){.kind = MWUI_BUTTON, .id = ROW, .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {120, 40, 120, 20}};
        rows[1] = (MwuiNode){.kind = MWUI_FILL, .id = ROW, .glow = 3.0f, .lights = MWUI_LIGHTS_CHOSEN, .cells = {120, 40, 120, 20}};
        if (apart) {
            rows[2] = ConsoleStrap_Press(STRAP, 0);
            rows[2].bar = MWUI_BAR_PAGE;
            rows[2].hold = MWUI_HOLD_LEFT;
            rows[2].cells = (MwuiCells){15, 103, 62, 15};
            rows[3] = ConsoleStrap_Warm(STRAP, CONSOLE_SIDE_LEFT);
        } else {
            rows[2] = ConsoleStrap_Build(&strap, CONSOLE_SIDE_LEFT, &built);
        }
        const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_console_widen, .children = rows, .child_count = apart ? 4 : 3};
        const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .focus_id = ROW, .text = words};
        UI_SceneClearAll();
        UI_ScenePointerRest();
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a strap sets");
        draw_again(assets, api);
        Test_Check(warm_draws(assets) == 0, "the strap rests cold");
        point_to(assets, api, STRAP);
        Test_Check(UI_SceneFocus(UI_LAYER_MENU) == ROW, "the pointer leaves the cursor where it stands");
        Test_Check(warm_draws(assets) == 1, "the steel of the strap warms up under the pointer");
        MwuiRect light;
        Test_Check(glow_of(assets, &light) != 0, "and the light of the cursor stays on its row");
        point_to(assets, api, ROW);
        Test_Check(warm_draws(assets) == 0, "and cools when the pointer leaves it");
    }
    UI_SceneClearAll();
}

/**
 * Checks a soft light a page puts behind a picture: it shows under the focus, under the pointer or always as it says, and its fade is as
 * wide on every side of a wide box.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_glow_node(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { FIRST = 431, SECOND };
    static constexpr float FADE = 3.0f;
    MwuiNode rows[] = {
        {.kind = MWUI_FILL, .id = SECOND, .glow = FADE, .cells = {40, 60, 120, 20}},
        {.kind = MWUI_BUTTON, .id = FIRST, .bare = 1, .cells = {40, 20, 120, 20}},
        {.kind = MWUI_BUTTON, .id = SECOND, .bare = 1, .press = MWUI_PRESS_KEEPS, .cells = {40, 60, 120, 20}},
    };
    const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(rows)};
    static const struct {
        MwuiLights lights;
        bool rest, focus, point;
    } cases[] = {{MWUI_LIGHTS_CHOSEN, false, true, false}, {MWUI_LIGHTS_POINTED, false, false, true}, {MWUI_LIGHTS_ALWAYS, true, true, true}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        rows[0].lights = cases[i].lights;
        for (int focus = 0; focus < 2; ++focus) {
            const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                    .design_h = theme->design_h, .focus_id = focus ? SECOND : FIRST, .text = words};
            UI_SceneClearAll();
            Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a light sets");
            draw_again(assets, api);
            MwuiRect light;
            Test_Check((glow_of(assets, &light) != 0) == (focus ? cases[i].focus : cases[i].rest), "the light follows the cursor as it says");
        }
        UI_ScenePointerRest();
        const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .focus_id = FIRST, .text = words};
        UI_SceneClearAll();
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "the page sets again");
        point_to(assets, api, SECOND);
        MwuiRect light;
        Test_Check((glow_of(assets, &light) != 0) == cases[i].point, "and the pointer as it says");
    }
    MwuiRect light;
    UI_SceneRow row;
    const int parts = glow_of(assets, &light);
    Test_Check(row_of(UI_LAYER_MENU, SECOND, &row) && parts == SKIN_PARTS, "the light has nine parts");
    Test_Check(near(light.x0, row.x0 * 640.0f, 0.1f) && near(light.x1, row.x1 * 640.0f, 0.1f) && near(light.y0, row.y0 * 480.0f, 0.1f) &&
                   near(light.y1, row.y1 * 480.0f, 0.1f),
               "and fills its box");
    const uint8_t *const art = UI_AssetsImage(assets, UI_SHADE_GLOW)->rgba;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        if (d->pixels == art && d->src.x == 0.0f && d->src.y == 0.0f)
            Test_Check(near(d->dst.w, d->dst.h, 0.01f) && near(d->dst.h, FADE * 480.0f / (float)MWUI_PAGE_ROWS, 0.1f), "a corner is square and as wide as its fade");
    }
    UI_SceneClearAll();
}

/**
 * Points at every row of the page on the menu layer and checks that no thin yellow line runs along an edge of the row, and the same for the row
 * that has the focus from a pad.
 * @param assets the assets
 * @param api the renderer
 */
static void check_no_outline(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static uint64_t serial = 1u << 26u;
    const float w = 1280.0f, h = 720.0f, scale = 3.0f;
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "a registered screen takes the size of the sweep"); /* its rows stand where it drew */
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    for (int i = 0; i < count; ++i) {
        const MwuiRect at = {rows[i].x0 * w, rows[i].y0 * h, rows[i].x1 * w, rows[i].y1 * h};
        if (!rows[i].focusable || !(at.x1 - at.x0 > 8.0f) || !(at.y1 - at.y0 > 8.0f))
            continue;
        MwuiAction action;
        const MoTechPointerEvent move = {.serial = ++serial, .kind = MOTECH_POINTER_MOVE, .point = {0.5f * (at.x0 + at.x1), 0.5f * (at.y0 + at.y1)}};
        for (int pad = 0; pad < 2; ++pad) {
            if (pad)
                UI_ScenePointerRest();
            else
                Test_Check(UI_ScenePointer(&move, w, h, &action) == MOTECH_OK, "the pointer moves over a registered screen");
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "it draws with the pointer on a row");
            const int lines = lines_round(at, scale);
            if (lines != 0)
                (void)fprintf(stderr, "screen %d row %d has %d lines\n", UI_ScreenTop(UI_LAYER_MENU), rows[i].id, lines);
            Test_Check(lines == 0, "no option of a registered screen has a thin yellow line round it");
        }
    }
}

/**
 * Presses a point of a page of the size of its design and tells whether that accepted a row.
 * @param theme the theme
 * @param x the point across in pixels of the design
 * @param y the point down
 * @param id the row
 * @return true when the press activated it
 */
static bool press_accepts(const MwuiTheme *theme, float x, float y, int id)
{
    static uint64_t serial = 1u << 25u;
    MwuiAction action;
    const MoTechPointerEvent press = {.serial = ++serial, .kind = MOTECH_POINTER_PRESS, .point = {x, y}};
    Test_Check(UI_ScenePointer(&press, theme->design_w, theme->design_h, &action) == MOTECH_OK, "a press on the page is read");
    return action.kind == MWUI_ACT_ACTIVATE && action.id == id;
}

/**
 * Checks that a choice accepts a press where the 3D model in its viewport turns, with the grace of every part, and not on the rest of
 * the viewport. A model that reaches past its viewport counts for the part inside it.
 * @param theme the theme
 */
static void check_model_bound(const MwuiTheme *theme)
{
    enum { ROW = 431 };
    static const MwuiNode nodes[] = {{.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .picks = 1, .cells = {40, 20, 200, 160}},
                                     {.kind = MWUI_VIEWPORT, .graphic_of = ROW, .cells = {90, 40, 100, 100}}};
    static const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(nodes)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                            .design_h = theme->design_h, .focus_id = ROW, .text = words};
    const float w = theme->design_w, h = theme->design_h, in = MWUI_POINTER_REACH - 0.5f, out = MWUI_POINTER_REACH + 0.5f;
    const MwuiRect view = mwui_page_box((MwuiRect){0.0f, 0.0f, w, h}, nodes[1].cells);
    const float y = 0.5f * (view.y0 + view.y1), left = view.x0 + 40.0f, right = view.x0 + 60.0f;
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of a choice with a model sets");
    Test_Check(press_accepts(theme, view.x0 + 1.0f, y, ROW), "with no model the whole viewport accepts");
    UI_ModelBound model = {.id = ROW, .box = {left / w, view.y0 / h - 1.0f, right / w, (view.y1 - 20.0f) / h}};
    UI_SceneModelBound(UI_LAYER_MENU, &model);
    for (int updated = 0; updated < 2; ++updated) {
        Test_Check(press_accepts(theme, 0.5f * (left + right), y, ROW) && press_accepts(theme, left - in, y, ROW) &&
                       press_accepts(theme, right + in, y, ROW),
                   "a press on the model or near it accepts");
        Test_Check(!press_accepts(theme, left - out, y, ROW) && !press_accepts(theme, right + out, y, ROW) &&
                       !press_accepts(theme, left + 1.0f, view.y1 - 20.0f + out, ROW),
                   "and one on the bare rest of the viewport does not");
        Test_Check(press_accepts(theme, left + 1.0f, view.y0 - in, ROW) && !press_accepts(theme, left + 1.0f, view.y0 - out, ROW),
                   "a model that reaches past the viewport ends with it");
        Test_Check(UI_SceneUpdate(UI_LAYER_MENU, &scene), "the page builds again and keeps the model");
    }
    model.id = ROW + 1;
    UI_SceneModelBound(UI_LAYER_MENU, &model);
    Test_Check(press_accepts(theme, view.x0 + 1.0f, y, ROW), "the model of another choice changes nothing");
    model.id = ROW;
    UI_SceneModelBound(UI_LAYER_MENU, &model);
    UI_SceneModelBound(UI_LAYER_MENU, nullptr);
    UI_SceneModelBound(UI_LAYER_COUNT, &model);
    Test_Check(press_accepts(theme, view.x0 + 1.0f, y, ROW), "and a page with no model has its whole viewport again");
    UI_SceneClearAll();
}

/** The parts of the highlight of one row as they were drawn, and the box they fill. */
typedef struct Light {
    Draw part[96];
    int count;
    MwuiRect box;
} Light;

/**
 * Draws a page of one focused bare row and keeps its highlight.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param skin_px the pixels of every skin
 * @param rows the height of the row on the menu grid
 * @return the highlight
 */
static Light light_of(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api, uint8_t *const *skin_px,
                      float rows)
{
    enum { ROW = 411 };
    const MwuiNode node[] = {{.kind = MWUI_CHOICE, .id = ROW, .bare = 1, .bar = MWUI_BAR_CURSOR, .cells = {40, 10, 200, rows}}};
    const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(node)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                            .design_h = theme->design_h, .focus_id = ROW, .text = words};
    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page of one row sets");
    draw_again(assets, api);
    Light light = {.count = 0};
    UI_SceneRow row;
    Test_Check(row_of(UI_LAYER_MENU, ROW, &row), "its row is listed");
    light.box = (MwuiRect){row.x0 * 640.0f, row.y0 * 480.0f, row.x1 * 640.0f, row.y1 * 480.0f};
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        if (d->pixels != skin_px[MWUI_SKIN_FOCUS_BAR] && d->pixels != skin_px[MWUI_SKIN_BUTTON_FOCUS])
            continue;
        Test_Check(light.count < (int)(sizeof light.part / sizeof light.part[0]), "the parts of a highlight fit");
        light.part[light.count++] = *d;
    }
    UI_SceneClearAll();
    return light;
}

/**
 * Checks a row whose highlight is a bar with round ends: one bar over its box while the pointer or a pad is on it, with ends of one shape in a
 * short and in a wide box, white words that stand still on it, and gold ones and no bar without it.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param skin_px the pixels of every skin
 */
static void check_round_bar(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api, uint8_t *const *skin_px)
{
    enum { ROUND = 441, OTHER };
    const MoTechImage *bar = UI_AssetsImage(assets, GLASS_SHADE_BAR_LIT);
    Test_Check(bar != nullptr, "the assets hold the bar");
    static const float widths[] = {60.0f, 180.0f};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        const MwuiNode rows[] = {
            {.kind = MWUI_BUTTON, .id = ROUND, .bare = 1, .bar = MWUI_BAR_CURSOR, .round = 1, .cells = {40, 20, widths[i], 12}},
            {.kind = MWUI_LABEL, .id = ROUND, .text_key = "=GO", .bare = 1, .thin = 1, .round = 1, .bank = UI_FONT_STYLE_THIN_GOLD,
             .cells = {40, 20, widths[i], 12}},
            {.kind = MWUI_BUTTON, .id = OTHER, .bare = 1, .cells = {40, 60, 60, 12}},
        };
        const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(rows)};
        for (int on = 0; on < 2; ++on) {
            const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                    .design_h = theme->design_h, .focus_id = on ? ROUND : OTHER, .text = words};
            UI_SceneClearAll();
            Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a round bar sets");
            draw_again(assets, api);
            UI_SceneRow row;
            Test_Check(row_of(UI_LAYER_MENU, ROUND, &row), "its row is listed");
            int bars = 0, white = 0, letters = 0;
            for (int d = 0; d < rec.count && d < MAX_DRAWS; ++d) {
                const Draw *draw = &rec.log[d];
                const float y = draw->dst.y + 0.5f * draw->dst.h;
                if (draw->pixels == bar->rgba) {
                    const float end = (float)GLASS_SHADE_BAR_END * draw->dst.h / (float)bar->height;
                    Test_Check(draw->slice && near(draw->border.left, end, 0.1f) && near(draw->border.right, end, 0.1f), "its ends keep their shape");
                    Test_Check(near(draw->dst.x, row.x0 * 640.0f, 0.1f) && near(draw->dst.w, (row.x1 - row.x0) * 640.0f, 0.1f), "it fills the row");
                    ++bars;
                } else if (draw->pixels != nullptr && y > row.y0 * 480.0f && y < row.y1 * 480.0f) {
                    ++letters;
                    white += draw->color[0] == 255 && draw->color[1] == 255 && draw->color[2] == 255 && draw->color[3] == 255;
                }
            }
            Test_Check(bars == on && drawn(skin_px[MWUI_SKIN_FOCUS_BAR]) == 0 && drawn(skin_px[MWUI_SKIN_BUTTON_FOCUS]) == 0, "the chosen row has the one bar");
            Test_Check(letters == 2 && white == (on ? letters : 0), "and its words are white on it and dim without it");
        }
    }
    UI_SceneClearAll();
}

/**
 * Checks that a tall row has the highlight of an option row, stretched down with it: the same parts of the same pictures, each over
 * the same share of the height, and the same fade at its sides. A row lower than an option row keeps the fade of four texels.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 * @param skin_px the pixels of every skin
 */
static void check_tall_highlight(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api,
                                 uint8_t *const *skin_px)
{
    const float scale = 480.0f / theme->design_h, grid = 480.0f / (float)MWUI_PAGE_ROWS;
    const float option = theme->spacing.row_h * scale / grid;
    const Light low = light_of(theme, assets, api, skin_px, 0.5f * option), row = light_of(theme, assets, api, skin_px, option);
    const Light tall = light_of(theme, assets, api, skin_px, 4.0f * option);
    const float row_h = row.box.y1 - row.box.y0, tall_h = tall.box.y1 - tall.box.y0;
    Test_Check(near(row_h, theme->spacing.row_h * scale, 0.1f) && near(tall_h, 4.0f * row_h, 0.1f), "the tall row is four option rows high");
    Test_Check(row.count > 1 && tall.count == row.count, "a tall row has the parts of an option row");
    const float texel = mwui_skin_texel(mwui_theme_skin(theme, MWUI_SKIN_BUTTON_FOCUS)) * scale;
    for (int i = 0; i < row.count; ++i) {
        const Draw *a = &row.part[i], *b = &tall.part[i];
        Test_Check(a->pixels == b->pixels && a->slice == b->slice && near(a->src.y, b->src.y, 0.01f) && near(a->src.h, b->src.h, 0.1f),
                   "each from the same place of the same picture");
        Test_Check(near(a->dst.x, b->dst.x, 0.01f) && near(a->dst.w, b->dst.w, 0.01f) &&
                       near((a->dst.y - row.box.y0) / row_h, (b->dst.y - tall.box.y0) / tall_h, 0.01f) &&
                       near(a->dst.h / row_h, b->dst.h / tall_h, 0.01f),
                   "over the same share of its height");
        Test_Check(!a->slice || (near(a->border.top, 4.0f * texel, 0.1f) && near(b->border.top, 16.0f * texel, 0.1f) &&
                                 near(b->border.bottom, b->border.top, 0.01f) && near(a->border.left, b->border.left, 0.01f)),
                   "and its light fades in over four times as much");
    }
    int slices = 0;
    for (int i = 0; i < low.count; ++i) {
        slices += low.part[i].slice;
        Test_Check(!low.part[i].slice || near(low.part[i].border.top, 4.0f * texel, 0.1f), "a low row keeps its fade");
    }
    Test_Check(slices == 1, "and has the light");
}

static float half_alpha(void *user, int id)
{
    (void)user;
    (void)id;
    return 0.5f;
}

/* The game side of the screens this test registers: the registry reports the openings and closings, and the trials screens
 * read the player and the trial map the game holds. */
int G_MenuAction(int owner, const MwuiAction *action)
{
    HonorsWish wish;
    return owner == HONORS_OWNER_AWARDS ? Honors_Action(owner, action, &wish) : MOTECH_OK;
}
void G_MenuOpened(int owner) { (void)owner; }
void G_MenuClosed(int owner) { (void)owner; }
/** No page here has a fighter to choose. */
void G_SelectSnapshot(int owner, UI_SelectState *state)
{
    (void)owner;
    (void)state;
}
static int s_trial_fighters = 1; /* 2 for a two player trial */
static int s_notice = PAUSE_NOTICE_ARENA;
static bool s_trial_run;         /* the map of a run stands in place of the mission tree */

static int s_trial_focus = 4;    /* the stage under the cursor */

/** The notice before a match. */
void G_PauseSnapshot(PauseView *view)
{
    *view = (PauseView){.notice = s_notice, .place = "PROVING GROUNDS"};
}
int G_TrialsCatalog(TrialsCatalog *catalog)
{
    /* Every third trial is still shut and the others are open or finished, so a stage of each light is drawn. */
    *catalog = (TrialsCatalog){.map = s_trial_run ? fake_run_map() : nullptr, .focus = s_trial_focus, .fighters = s_trial_fighters,
                               .loadout = {.badge = {205, 206}, .badges = 2}};
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i)
        catalog->stage[i] = i % 3 == 2 ? TRIAL_STAGE_SHUT : i % 3 == 1 ? TRIAL_STAGE_PENDING : TRIAL_STAGE_FINISHED;
    return MOTECH_OK;
}
const char *G_TrialsName(void) { return "PROVING GROUNDS"; }
const char *G_TrialsMode(void) { return "BLOOD LUST"; }
const char *G_TrialsHeading(void) { return "TRIAL OF BASTILLE"; }
const char *G_TrialsGoal(void) { return "ACQUIRE 5 FRAGS"; }
int G_BadgesPlayer(BadgesPlayer *out)
{
    *out = (BadgesPlayer){.name = "BETA", .rank = "ROOKIE"};
    out->medal[1] = true;
    return MOTECH_OK;
}
const char *G_BadgesMedalName(int medal) { return medal == 1 ? "A MEDAL" : ""; }
/** The words of a strap and the keycap of the TAB key, as with a keyboard that binds it. */
int prompt_strap(const char *text, char *out, size_t capacity)
{
    const int length = snprintf(out, capacity, "%s%s" MWUI_CAP_MARK "cap/=TAB" MWUI_CAP_MARK, text, text[0] ? " " : "");
    return length >= 0 && (size_t)length < capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}
int prompt_turn(int right, char *out, size_t capacity)
{
    const int length = snprintf(out, capacity, "%s", right ? "< OR >" : "MOVE STICK");
    return length >= 0 && (size_t)length < capacity ? MOTECH_OK : MOTECH_ERR_INVALID;
}

static int g_results_seats = 2; /* the players of the finished match */

/** A finished match whose values have one, two and three digits, with medals and a saved player. */
void G_ResultsSnapshot(ResultsView *view)
{
    *view = (ResultsView){.goal = RESULTS_GOAL_DEATHMATCH, .seats = g_results_seats, .level = "Grim Retreat",
                          .save = "PLAYER SAVED",
                          .rows = 3, .row = {RESULTS_ROW_REMATCH, RESULTS_ROW_ARENAS, RESULTS_ROW_QUIT}};
    for (int i = 0; i < g_results_seats; ++i) {
        view->seat[i] = (ResultsSeat){.name = "PLAYER1", .title = "NOVICE", .portrait = RESULTS_PORTRAIT_FIRST + i,
                                      .team = RESULTS_TEAM_NONE, .frags = i ? 10 + i : 1, .deaths = i, .hit_percent = i ? i : 100,
                                      .objective = 100 * i, .medals = i % 3, .medal = {RESULTS_MEDAL_FIRST, RESULTS_MEDAL_LAST}};
    }
}

/** A finished trial: the match above with its one player. */
void G_ResultsTrialSnapshot(ResultsView *view)
{
    G_ResultsSnapshot(view);
    view->seats = 1;
}

/** The words of the buttons on the match results, the first of which has the focus. */
static const char g_results_first[] = "REMATCH", g_results_others[] = "ARENASQUIT";

/**
 * Tells whether a draw is a letter of a button of the results: between the save line and the end of the glass. The banks of the test
 * font share one sheet, so the place tells.
 */
static bool results_button(const Draw *d, const uint8_t *white, float h)
{
    const float y = (d->dst.y + d->dst.h * 0.5f) * (float)MWUI_PAGE_ROWS / h;
    return d->pixels == white && y > 189.0f && y < 208.0f;
}

/**
 * Draws both results pages in 4:3 windows and in wide ones and checks their bounds against the side of a cell, which is one
 * of the page's rows of the height in all of them. The glass runs from edge to edge between the same rows. The gold lines stand
 * between equal columns past the fighter, the buttons keep clear of both sides and the level name ends with the table.
 * @param assets the assets
 * @param api the renderer
 */
static void check_results_bounds(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float sizes[][2] = {{640, 480},   {1024, 768},  {1280, 800}, {3344, 2074},
                                     {1920, 1080}, {2560, 1080}, {3440, 1440}};
    static const int owners[] = {RESULTS_OWNER_RESULTS, RESULTS_OWNER_PREVIEW};
    static const uint8_t gold[3] = {0xEE, 0x9C, 0x00};
    enum { SIZES = sizeof sizes / sizeof sizes[0], OWNERS = sizeof owners / sizeof owners[0], LINES = 4 };
    const UI_Font *font = UI_AssetsFont(assets);
    const uint8_t *rock = UI_AssetsRock(assets)->rgba, *white = font->banks[UI_FONT_STYLE_THIN_WHITE]->rgba;
    for (int c = 0; c < (int)SIZES * (int)OWNERS; ++c) {
        const float w = sizes[c % SIZES][0], h = sizes[c % SIZES][1], cell = h / (float)MWUI_PAGE_ROWS;
        const float side = 0.04f * w, rest = w - 2.0f * side, column = 0.62f * rest / 5.0f, wide = w / (float)MWUI_PAGE_COLUMNS;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(owners[c / SIZES]) == MOTECH_OK, "the results open");
        for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
            UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "the results draw");
        /* The rock behind a trial result draws first, so the glass is the last draw of the rock. */
        MoTechRect glass = {0};
        for (int i = 0; i < rec.count; ++i)
            if (rec.log[i].pixels == rock)
                glass = rec.log[i].dst;
        Test_Check(near(glass.x, 0.0f, 1e-3f) && near(glass.w, w, 1e-3f), "the glass runs from edge to edge");
        Test_Check(near(glass.y, 13.0f * cell, 1.0f) && near(glass.h, 195.0f * cell, 1.0f),
                   "the glass keeps its rows in every window");
        int lines[LINES] = {0}, actions = 0;
        float level = 0.0f;
        for (int i = 0; i < rec.count; ++i) {
            const Draw *d = &rec.log[i];
            const float right = d->dst.x + d->dst.w;
            if (results_button(d, white, h)) {
                ++actions;
                Test_Check(d->dst.x >= side && right <= w - side, "the buttons keep clear of both sides");
            }
            if (d->pixels == white && d->dst.y > glass.y + glass.h)
                level = fmaxf(level, right);
            if (d->pixels != nullptr || memcmp(d->color, gold, sizeof gold) != 0)
                continue;
            int at = 0;
            while (at < LINES && !near(d->dst.x + 0.5f * d->dst.w, side + 0.38f * rest + (float)(at + 1) * column, 1.0f))
                ++at;
            Test_Check(at < LINES && near(d->dst.w, wide, 1.0f), "a gold line is one cell wide between two equal columns");
            if (at < LINES)
                ++lines[at];
        }
        for (int i = 0; i < LINES; ++i)
            Test_Check(lines[i] > 0, "every gold line draws");
        Test_Check(actions == (int)(strlen(g_results_first) + strlen(g_results_others)), "every button draws");
        Test_Check(level <= w - side + 1.0f && level >= w - side - 4.0f * cell, "the level name ends with the table");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Draws the match results and checks the frame of the page: black over the whole window, the rock in the plain glass alone,
 * no glow of a console, the gold lines on no heading, the buttons inside the foot of the glass and the level name under it.
 * The first button has the focus, and the others stand at the light of an idle row.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_results_frame(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const uint8_t gold[3] = {0xEE, 0x9C, 0x00}, black[4] = {0, 0, 0, 255};
    const UI_Font *font = UI_AssetsFont(assets);
    const uint8_t *rock = UI_AssetsRock(assets)->rgba, *white = font->banks[UI_FONT_STYLE_THIN_WHITE]->rgba;
    const MoTechImage *glow[] = {UI_AssetsImage(assets, UI_ART_GLASS_LEFT), UI_AssetsImage(assets, UI_ART_GLASS_RIGHT)};
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(RESULTS_OWNER_RESULTS) == MOTECH_OK, "the match results open");
    for (int tick = 0; tick < 2 * STEPS_IN; ++tick) {
        UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1280.0f, 720.0f) == MOTECH_OK && drawn(rock) == 1 && drawn(white) > 0,
                   "the glass and its words unfold together from the first tick");
    }
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
        const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
        const MwuiRect glass = mwui_page_box((MwuiRect){0, 0, w, h}, (MwuiCells){0, 13, MWUI_PAGE_COLUMNS, 195});
        /* The banks of the test font share one sheet, so a heading is told by its place: it starts above the table. */
        const float table = mwui_page_box((MwuiRect){0, 0, w, h}, (MwuiCells){0, 36, 1, 1}).y0;
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "the match results draw");
        Test_Check(rec.log[0].pixels == nullptr && memcmp(rec.log[0].color, black, 4) == 0 &&
                       near(rec.log[0].dst.w, w, 1e-3f) && near(rec.log[0].dst.h, h, 1e-3f),
                   "black covers the whole window first");
        Test_Check(drawn(rock) == 1, "the rock draws once");
        for (size_t i = 0; i < sizeof glow / sizeof glow[0]; ++i)
            Test_Check(glow[i] && drawn(glow[i]->rgba) == 0, "no console glow stands at a side of the glass");
        int level = 0, headings = 0, lines = 0, actions = 0, focused = 0;
        for (int i = 0; i < rec.count; ++i) {
            const Draw *d = &rec.log[i];
            const float x = d->dst.x + d->dst.w * 0.5f, y = d->dst.y + d->dst.h * 0.5f;
            if (d->pixels == rock)
                Test_Check(near(d->dst.x, glass.x0, 1.0f) && near(d->dst.y, glass.y0, 1.0f) &&
                               near(d->dst.x + d->dst.w, glass.x1, 1.0f) && near(d->dst.y + d->dst.h, glass.y1, 1.0f),
                           "the rock shows in the glass alone");
            if (results_button(d, white, h)) {
                ++actions;
                const bool chosen = chosen_shade(d, theme->color[MWUI_COLOR_ROW_FOCUS]);
                focused += chosen;
                Test_Check(chosen || d->color[3] == 100, "no action is dimmer than an idle one");
                Test_Check(y > glass.y0 && y < glass.y1 && x > glass.x0 && x < glass.x1, "the actions stand in the glass");
            }
            if (d->pixels == white && y > glass.y1) {
                ++level;
                Test_Check(x < glass.x1 && x > (glass.x0 + glass.x1) * 0.5f, "the level name ends at the right corner");
            } else if (d->pixels == white && d->dst.y < table) {
                ++headings;
                Test_Check(y > glass.y0, "the headings stand in the glass");
            }
            if (d->pixels != nullptr || memcmp(d->color, gold, sizeof gold) != 0)
                continue;
            ++lines;
            for (int k = 0; k < rec.count; ++k)
                Test_Check(rec.log[k].pixels != white || rec.log[k].dst.y >= table ||
                               fabsf(rec.log[k].dst.x + rec.log[k].dst.w * 0.5f - x) > d->dst.w,
                           "no gold line runs under a letter of a heading");
        }
        Test_Check(level > 0 && headings > 0 && lines > 0, "the page draws all of its parts");
        Test_Check(focused == (int)strlen(g_results_first) && actions - focused == (int)strlen(g_results_others),
                   "the first button has the focus and the others stand at one light");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Draws the match results of one to eight players and checks that every name and value, of one digit or of three, draws at
 * one height, that no glyph is as tall as its row and that the three actions draw at the alpha of their state.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_results_words(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    const UI_Font *font = UI_AssetsFont(assets);
    for (g_results_seats = 1; g_results_seats <= RESULTS_TABLE_MOST; ++g_results_seats) {
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(RESULTS_OWNER_RESULTS) == MOTECH_OK, "the match results open");
        for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
            UI_SceneStep(MENU_STEP, nullptr);
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
            const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
            const float scale = 3.0f * fminf(w / 4.0f, h / 3.0f) / theme->design_h;
            const float line = (float)font->metrics.line_height * theme->spacing.font_px * scale;
            float low = INFINITY, high = 0.0f;
            int values = 0, lit = 0, idle = 0;
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "the match results draw");
            Test_Check(rec.count <= MAX_DRAWS, "the recorder holds the match results");
            for (int i = 0; i < rec.count; ++i) {
                const Draw *d = &rec.log[i];
                if (results_button(d, font->banks[UI_FONT_STYLE_THIN_WHITE]->rgba, h)) {
                    lit += chosen_shade(d, theme->color[MWUI_COLOR_ROW_FOCUS]);
                    idle += d->color[3] == 100;
                }
                /* The save line reads the small font at the same alpha and stands under the table. */
                if (d->pixels != font->banks[0]->rgba || d->color[3] != RESULTS_ALPHA_VALUE ||
                    d->dst.y >= mwui_page_box((MwuiRect){0, 0, w, h}, (MwuiCells){0, 181, 1, 1}).y0)
                    continue;
                ++values;
                low = fminf(low, d->dst.h);
                high = fmaxf(high, d->dst.h);
            }
            Test_Check(values >= g_results_seats * ((int)strlen("PLAYER1") + 5), "every name and value draws");
            Test_Check(high - low <= 1.01f, "every name and value draws at one height");
            Test_Check(high <= (float)font->cell_h * line / (float)font->metrics.line_height + 1.01f,
                       "no digit is taller than the one font scale");
            Test_Check(lit == (int)strlen(g_results_first) && idle == (int)strlen(g_results_others),
                       "the focused action is lit and the two beside it are idle");
        }
    }
    g_results_seats = 2;
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Finds a bay beside a rack on the console of the left side.
 * @param cells its box at 4:3
 * @param w the width of the window
 * @param h the height of the window
 * @return its box in a window of that size, in pixels
 */
static MwuiRect bay_at(MwuiCells cells, float w, float h)
{
    const MwuiRect window = {0, 0, w, h};
    const MwuiWiden *widen = PageConsoleWiden(true);
    return mwui_square_box(window, widen, bay_extra_cells(window, widen, cells, (MwuiGrow)PAGE_BAY_GROWS), MWUI_HOLD_LEFT);
}

/**
 * Opens every screen of the slices this test links and draws it at every matrix size. A text key that answers nullptr is the
 * error of the draw, so a draw that succeeds means no registered key was left without words. The mission tree must place the bay of
 * its fighter on the menu grid.
 */
static void check_registered_screens(const UI_Assets *assets, const MoTechRendererApi *api)
{
    UI_ScreensSelect();
    UI_ScreensTrials();
    UI_ScreensMatchup();
    UI_ScreensHonors();
    UI_ScreensContent();
    UI_ScreensResults();
    static const struct {
        int owner;
        int first_view; /* the node id of the first bay, then one more for each next bay */
        int views;
    } screens[] = {
        {TRIALS_OWNER_CATALOG, TRIALS_ID_VIEW_UPPER, 1},
        {TRIALS_OWNER_OPTIONS, TRIALS_ID_VIEW_UPPER, 1},
        {HONORS_OWNER_HUB, 0, 0},
        {HONORS_OWNER_AWARDS, 0, 0},
        {HONORS_OWNER_CAREER, 0, 0},
        {TRIALS_OWNER_SUBMENU, 0, 0},
        {TRIALS_OWNER_NOTICE, 0, 0},
        {TRIALS_OWNER_INTRO, 0, 0},
        {TRIALS_OWNER_MATCHUP, 0, 0},
        {20035, 0, 0},
        {RESULTS_OWNER_RESULTS, 0, 0},
    };
    static const MwuiCells bays[2] = {CONSOLE_BAY_FIGHTER, CONSOLE_BAY_ARENA};
    for (size_t k = 0; k < sizeof screens / sizeof screens[0]; ++k) {
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(screens[k].owner) == MOTECH_OK, "a registered screen opens");
        for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
            UI_SceneStep(MENU_STEP, nullptr);
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; ++s) {
            const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK,
                       "a registered screen draws every row, so no text key of it answers nullptr");
            UI_SceneRow rows[UI_SCENE_MAX_BOXES];
            const int count = UI_SceneRows(UI_ScreenTop(UI_LAYER_MENU) >= 0 ? UI_LAYER_MENU : UI_LAYER_NOTICE, rows,
                                           UI_SCENE_MAX_BOXES);
            Test_Check(count > 0, "a registered screen lists its rows");
            int found = 0;
            for (int i = 0; i < count; ++i) {
                for (int v = 0; v < screens[k].views; ++v) {
                    const MwuiRect bay = bay_at(bays[v], w, h);
                    if (rows[i].id != screens[k].first_view + v)
                        continue;
                    Test_Check(rows[i].kind == MWUI_VIEWPORT &&
                                   near(rows[i].x0 * w, bay.x0, 0.5f) && near(rows[i].y0 * h, bay.y0, 0.5f) &&
                                   near(rows[i].x1 * w, bay.x1, 0.5f) && near(rows[i].y1 * h, bay.y1, 0.5f),
                               "a console screen's viewport lies on its bay of the frame");
                    ++found;
                }
            }
            Test_Check(found == screens[k].views, "every bay of a console screen is a viewport node of its tree");
        }
        check_no_outline(assets, api);
        static const float tiny[][2] = {{1, 1}, {32, 9}, {419, 1999}, {1337, 777}, {20000, 10984}};
        for (size_t s = 0; s < sizeof tiny / sizeof tiny[0]; ++s) {
            reset(-1);
            const int status = UI_SceneEmit(assets, api, tiny[s][0], tiny[s][1]);
            if (status != MOTECH_OK)
                (void)fprintf(stderr, "screen %d at %gx%g answered %d\n", screens[k].owner, (double)tiny[s][0],
                              (double)tiny[s][1], status);
            Test_Check(status == MOTECH_OK, "a registered screen draws at the smallest and the oddest sizes");
        }
        UI_ScreenReset();
        UI_SceneClearAll();
    }
}

/** Tells whether two boxes of cells are the same. */
static bool same_cells(MwuiCells a, MwuiCells b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

/** Tells whether the game clips the fighter of a seat on the mission tree to a box of a window, pixel for pixel. */
static bool fighter_fills(int seat, float w, float h, MwuiRect box)
{
    MwuiRect game;
    return UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW + seat, w, h, &game) == MOTECH_OK && near(game.x0, box.x0, 0.5f) &&
           near(game.y0, box.y0, 0.5f) && near(game.x1, box.x1, 0.5f) && near(game.y1, box.y1, 0.5f);
}

/** A window of a page on the 3D: its row, its box, and the corner of the fighter in it, -1 for the arena. */
typedef struct View {
    int id;
    MwuiCells cells;
    int corner;
} View;

/**
 * Opens a page and checks at 16:9 and at 3344x2074 that each of its views lies on its box. The game must clip each fighter and the arena to the
 * very box of the window, or a rim shows between the two.
 */
static void check_views(const UI_Assets *assets, const MoTechRendererApi *api, int owner, const View *views, int count)
{
    static const float sizes[][2] = {{1920.0f, 1080.0f}, {3344.0f, 2074.0f}};
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "a trial screen opens");
    for (int step = 0; step < 2 * STEPS_IN; ++step)
        UI_SceneStep(MENU_STEP, nullptr);
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "a trial screen draws");
        for (int v = 0; v < count; ++v) {
            const MwuiRect bay = bay_at(views[v].cells, w, h);
            UI_SceneRow row;
            MwuiRect arena;
            Test_Check(row_of(UI_LAYER_MENU, views[v].id, &row) && row.kind == MWUI_VIEWPORT, "every bay has its view");
            Test_Check(near(row.x0 * w, bay.x0, 0.5f) && near(row.y0 * h, bay.y0, 0.5f) && near(row.x1 * w, bay.x1, 0.5f) && near(row.y1 * h, bay.y1, 0.5f),
                       "which lies on it");
            if (views[v].corner >= 0)
                Test_Check(fighter_fills(views[v].corner, w, h, bay), "the fighter fills the window of its bay");
            else
                Test_Check(UI_ArenaViewportRect(views[v].id, true, w, h, &arena) == MOTECH_OK && near(arena.x0, bay.x0, 0.5f) && near(arena.y1, bay.y1, 0.5f) &&
                               near(arena.x1, bay.x1, 0.5f) && near(arena.y0, bay.y0, 0.5f),
                           "and so does the arena");
        }
    }
}

/**
 * Checks the left console of a trial on the mission tree and on the options over it: one player has the fighter beside a rack over the arena, and
 * two have a window each.
 * @param assets the assets
 * @param api the renderer
 */
static void check_trial_bays(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "back"}};
    static const MwuiNode panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    static const View alone[] = {{TRIALS_ID_VIEW_UPPER, CONSOLE_BAY_FIGHTER, 0}, {MAP_PREVIEW_VIEW, CONSOLE_BAY_PREVIEW, -1}};
    static const View both[] = {{TRIALS_ID_VIEW_UPPER, CONSOLE_BAY_WIDE, 0}, {TRIALS_ID_VIEW_SECOND, CONSOLE_BAY_WIDE_SECOND, 2}};
    static const MwuiCells arena = CONSOLE_BAY_ARENA;
    UI_ScreensPause();
    for (s_trial_fighters = 1; s_trial_fighters <= 2; ++s_trial_fighters) {
        const bool pair = s_trial_fighters == 2;
        UI_SelectStateGet()->narrow_bays = true; /* as the game says in every frame of the tree */
        UI_SelectStateGet()->bays = pair ? UI_SELECT_BAYS_WIDE : UI_SELECT_BAYS_RACKED;
        check_views(assets, api, TRIALS_OWNER_CATALOG, pair ? both : alone, 2);

        ConsoleFrame_Set(&(ConsoleFrame){.up = true, .fighters = s_trial_fighters});
        const MwuiNode *framed = ConsoleFrame_Wrap(&panel);
        Test_Check(framed != nullptr, "the options over the tree wear the console");
        const MwuiNode *bays = &framed->children[2], *last = &bays->children[bays->child_count - 1];
        const bool shows_arena = last->kind == MWUI_VIEWPORT && same_cells(last->cells, arena);
        Test_Check(bays->child_count == (pair ? CONSOLE_PAIR_NODES : 2 + CONSOLE_FRAME_BADGES + 1) && shows_arena == !pair,
                   "the lower bay of the options holds the arena under one fighter and the second of two");
        ConsoleFrame_Set(nullptr);
    }
    s_trial_fighters = 1;
    UI_SelectStateGet()->narrow_bays = false;
    UI_SelectStateGet()->bays = UI_SELECT_BAYS_RACKED;
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Opens a notice, draws it in a window and finds its prompt, the one row it has.
 * @param assets the assets
 * @param api the renderer
 * @param owner the screen
 * @param id the row of its prompt
 * @param w the width of the window
 * @param h the height of the window
 * @return the box of the prompt in pixels
 */
static MwuiRect prompt_of(const UI_Assets *assets, const MoTechRendererApi *api, int owner, int id, float w, float h)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "a notice opens");
    for (int step = 0; step < 2 * STEPS_IN; ++step)
        UI_SceneStep(MENU_STEP, nullptr);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "a notice draws");
    UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    MwuiRect prompt = {0};
    int found = 0;
    for (int i = 0; i < count; ++i) {
        if (!rows[i].focusable)
            continue;
        prompt = (MwuiRect){rows[i].x0 * w, rows[i].y0 * h, rows[i].x1 * w, rows[i].y1 * h};
        Test_Check(rows[i].id == id, "the prompt is the row of the notice");
        ++found;
    }
    Test_Check(found == 1 && UI_SceneFocus(UI_LAYER_MENU) == id, "and the only one, with the focus on it");
    return prompt;
}

/**
 * Checks that the match entry screen and the intro of The Netherscape end with one prompt in one place, in the middle of the glass
 * of every window.
 * @param assets the assets
 * @param api the renderer
 */
static void check_notice_prompts(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float windows[][2] = {{640, 480}, {1440, 1080}, {1080, 1920}, {1920, 1080}, {3344, 2074}, {2560, 1080}};
    for (size_t s = 0; s < sizeof windows / sizeof windows[0]; ++s) {
        const float w = windows[s][0], h = windows[s][1];
        const MwuiRect window = {0, 0, w, h};
        const MwuiRect intro = prompt_of(assets, api, TRIALS_OWNER_INTRO, TRIALS_ID_OK, w, h);
        s_notice = PAUSE_NOTICE_GAUNTLET;
        const MwuiRect entry = prompt_of(assets, api, PAUSE_SCREEN_START, PAUSE_ROW_NOTICE_START, w, h);
        Test_Check(near(intro.x0, entry.x0, 0.5f) && near(intro.y0, entry.y0, 0.5f) && near(intro.x1, entry.x1, 0.5f) &&
                       near(intro.y1, entry.y1, 0.5f),
                   "both notices have their prompt in one place");
        const MwuiRect glass = mwui_square_box(window, &k_console_widen, (MwuiCells){90, 18, 187, 184}, MWUI_HOLD_SPAN);
        Test_Check(near(intro.x0 + intro.x1, glass.x0 + glass.x1, 1.0f), "in the middle of the glass");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** The window shapes a bay beside a rack is checked in and the cells it is wider than at 4:3 in each. */
static const struct {
    float w, h;
    float extra;
} g_shapes[] = {{1080, 1920, 0}, {1280, 1024, 0}, {1440, 1080, 0},  {1420, 1000, 19},
                {1620, 1080, 34}, {1920, 1200, 34}, {1920, 1080, 34}, {2400, 1080, 34}, {2520, 1080, 34}};
enum { SHAPES = sizeof g_shapes / sizeof g_shapes[0] };

/** The box around every draw of an archive picture in the last frame. */
static MwuiRect drawn_box(const uint8_t *pixels)
{
    MwuiRect box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < rec.count; ++i) {
        const MoTechRect at = rec.log[i].dst;
        if (rec.log[i].pixels != pixels)
            continue;
        box = (MwuiRect){fminf(box.x0, at.x), fminf(box.y0, at.y), fmaxf(box.x1, at.x + at.w), fmaxf(box.y1, at.y + at.h)};
    }
    return box;
}

/** The windows the drawer over a map of the Trials is checked in, and the parts of the page that show 3D. */
static const float k_drawer_windows[][2] = {{640, 480}, {1440, 1080}, {1080, 1920}, {1920, 1080}, {3344, 2074}, {2560, 1080}, {2400, 1080}};
enum { DRAWER_WINDOWS = sizeof k_drawer_windows / sizeof k_drawer_windows[0], DRAWER_VIEWS = 3 };

/** Steps the drawer until it and the map under it rest and builds the page after each step, as the game does. */
static void rest_drawer(float w, float h)
{
    static const MwuiWiden every = {0};
    for (int tick = 0; TrialDrawer_Step(MENU_STEP, mwui_square_columns(w, h, &every)).moved; ++tick)
        Test_Check(tick < 300 && UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK, "a slide ends and builds the page on its way");
}

/** Reads the windows of the page on the 3D: the two fighters and the arena, with no area for one it has not. */
static void read_views(float w, float h, MwuiRect views[DRAWER_VIEWS])
{
    const int ids[DRAWER_VIEWS] = {TRIALS_ID_VIEW_UPPER, TRIALS_ID_VIEW_SECOND, s_trial_fighters == 2 ? MAP_PREVIEW_DRAWER_VIEW : MAP_PREVIEW_VIEW};
    UI_SceneRow row;
    for (int v = 0; v < DRAWER_VIEWS; ++v)
        views[v] = row_of(UI_LAYER_MENU, ids[v], &row) ? (MwuiRect){row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h} : (MwuiRect){0};
}

/** Tells whether a draw is the number of a fighter with no rack, which stands over the window in its upper inner corner. */
static bool is_number(MoTechRect at, MwuiRect view)
{
    const float side = 10.0f / 79.0f * (view.y1 - view.y0) + 1.5f;
    return (s_trial_run || s_trial_fighters == 2) && at.x >= view.x1 - side && at.x + at.w <= view.x1 + 1.0f && at.y >= view.y0 - 1.0f && at.y + at.h <= view.y0 + side;
}

/** Counts the pictures of the last frame that lie over a window on the 3D. The steel is cut around its own openings. */
static int drawn_over(const MwuiRect views[DRAWER_VIEWS], const uint8_t *left, const uint8_t *right)
{
    int over = 0;
    for (int i = 0; i < rec.count; ++i) {
        const MoTechRect at = rec.log[i].dst;
        if (rec.log[i].viewport.width != 0 || rec.log[i].pixels == left || rec.log[i].pixels == right)
            continue; /* a part of the backdrop, which the windows are cut out of, or the steel */
        for (int v = 0; v < DRAWER_VIEWS; ++v)
            over += !is_number(at, views[v]) && at.x + at.w > views[v].x0 + 1.0f && at.x < views[v].x1 - 1.0f && at.y + at.h > views[v].y0 + 1.0f && at.y < views[v].y1 - 1.0f;
    }
    return over;
}

/**
 * Checks a map of the Trials in one window, with the preview of the chosen stage beside one fighter. The mission tree of one has no drawer. Beside
 * two fighters the drawer asks about the match and shows the preview. With a drawer out, the map keeps its size and is drawn over no fighter and not over the arena, and the pointer takes the
 * drawer and the left console before the map.
 * @param assets the assets
 * @param api the renderer
 * @param w the width of the window
 * @param h its height
 */
static void check_drawer_picture(const UI_Assets *assets, const MoTechRendererApi *api, float w, float h)
{
    const uint8_t *left = UI_AssetsImage(assets, UI_ART_CONSOLE_LEFT)->rgba;
    const float cell = fminf(w / (float)MWUI_PAGE_COLUMNS, h / (float)MWUI_PAGE_ROWS);
    const bool pair = s_trial_fighters == 2;
    UI_SceneRow before, after;
    MwuiRect views[DRAWER_VIEWS], stood[DRAWER_VIEWS];

    TrialDrawer_Shut();
    rest_drawer(w, h);
    Test_Check(UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the map stands alone");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "it draws with the drawer away");
    const int chosen = UI_SceneFocus(UI_LAYER_MENU);
    read_views(w, h, views);
    Test_Check(row_of(UI_LAYER_MENU, chosen, &before) && near(views[2].x1 - views[2].x0, pair ? 0.0f : 66.0f * cell, 1.0f) && drawn_over(views, left, nullptr) == 0,
               "with the arena of the stage in the left console of one fighter");
    if (!pair && !s_trial_run)
        return;
    memcpy(stood, views, sizeof stood);

    TrialDrawer_Show(pair ? TRIAL_DRAWER_MATCH : TRIAL_DRAWER_LIST);
    rest_drawer(w, h);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "it draws with the drawer out");
    const uint8_t *right = UI_AssetsImage(assets, UI_ART_CONSOLE_RIGHT)->rgba;
    const MwuiRect drawer = drawn_box(right), console = drawn_box(left);
    read_views(w, h, views);
    Test_Check(near(drawer.x1 - drawer.x0, 100.0f * cell, 1.5f) && near(drawer.y1 - drawer.y0, 217.0f * cell, 1.5f), "the drawer is a whole console");
    Test_Check(memcmp(stood, views, 2 * sizeof stood[0]) == 0, "the fighters stay where they are");
    Test_Check(near(views[2].x1 - views[2].x0, 66.0f * cell, 1.0f) && (pair ? views[2].x0 > drawer.x0 : views[2].x1 < console.x1), "and the arena is in its console");
    Test_Check(row_of(UI_LAYER_MENU, chosen, &after) && UI_SceneFocus(UI_LAYER_MENU) == (pair ? (int)TRIALS_ID_ENTER : chosen), "the cursor is on ENTER MATCH, or on the stage beside a list");
    Test_Check(near(after.y0, before.y0, 1e-4f) && near(after.y1, before.y1, 1e-4f) && near(after.x1 - after.x0, before.x1 - before.x0, 2.0f / w),
               "the map keeps its size");
    Test_Check(after.x1 * w <= drawer.x0 - 5.0f * cell + 1.5f && after.x0 * w >= console.x1 - 1.0f, "and the stage is clear of both consoles");
    Test_Check(drawn_over(views, left, right) == 0, "nothing lies over a fighter or the arena, though the map glides under both consoles");
    Test_Check(UI_SceneHitAt(0.5f * (drawer.x0 + drawer.x1) / w, 0.5f) == 0 && UI_SceneHitAt(0.5f * (drawer.x0 + drawer.x1) / w, pair ? 0.75f : 0.25f) == 0,
               "the plate and the window with no row of the drawer take the pointer and do nothing");
    Test_Check(TrialDrawer_Glide() == 0.0f || UI_SceneHitAt(0.5f * (views[0].x0 + views[0].x1) / w, 0.5f * (views[0].y0 + views[0].y1) / h) == 0,
               "and no stage under the left console");
}

/**
 * Checks every frame of a slide of the drawer: the outer trim of the right console is drawn over all that slides under it, so after it nothing
 * reaches its column but the flat black of the margin. Counts what slid under the trim, so that a slide which never reaches it proves nothing.
 * @param assets the assets
 * @param api the renderer
 * @param w the width of the window
 * @param h its height
 * @param glyphs receives the glyphs of words and dots found under the trim, over all frames
 * @param bars receives the bars found under the trim, over all frames
 */
static void check_trim_over_slide(const UI_Assets *assets, const MoTechRendererApi *api, float w, float h, int *glyphs, int *bars)
{
    static const MwuiWiden every = {0};
    const uint8_t *plate = UI_AssetsImage(assets, UI_ART_CONSOLE_PLAIN_RIGHT)->rgba;
    const uint8_t *bar = UI_AssetsImage(assets, GLASS_SHADE_BAR_LIT)->rgba;
    const UI_Font *font = UI_AssetsPromptFont(assets);
    bool moved = true;
    for (int tick = 0; moved && TrialDrawer_Shift() > 0.0f; ++tick) {
        reset(-1);
        Test_Check(tick < 300 && UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "a frame of the slide draws");
        int trim = -1;
        for (int i = 0; i < rec.count; ++i)
            trim = rec.log[i].pixels == plate ? i : trim;
        Test_Check(trim >= 0, "the outer trim stands over the sliding drawer");
        const MoTechRect column = rec.log[trim].dst;
        for (int i = 0; i < rec.count; ++i) {
            const MoTechRect at = rec.log[i].dst;
            const bool reaches = at.x + at.w > column.x + 0.5f && at.y + at.h > column.y + 0.5f && at.y < column.y + column.h - 0.5f;
            if (i == trim || !reaches)
                continue;
            Test_Check(i < trim || (rec.log[i].pixels == nullptr && at.x >= column.x + column.w - 0.5f),
                       "no word, bar or dot of the drawer paints over the trim");
            *glyphs += i < trim && is_glyph(&rec.log[i], font);
            *bars += i < trim && rec.log[i].pixels == bar;
        }
        moved = TrialDrawer_Step(MENU_STEP, mwui_square_columns(w, h, &every)).moved;
        Test_Check(UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the page is built on its way");
    }
}

/**
 * Checks that the drawer slides under its outer trim on its way out and on its way in.
 * @param assets the assets
 * @param api the renderer
 * @param w the width of the window
 * @param h its height
 */
static void check_drawer_under_trim(const UI_Assets *assets, const MoTechRendererApi *api, float w, float h)
{
    static const MwuiWiden every = {0};
    const bool pair = s_trial_fighters == 2;
    int glyphs = 0, bars = 0;
    TrialDrawer_Shut();
    rest_drawer(w, h);
    TrialDrawer_Show(pair ? TRIAL_DRAWER_MATCH : TRIAL_DRAWER_LIST);
    Test_Check(UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the drawer sets out");
    check_trim_over_slide(assets, api, w, h, &glyphs, &bars);
    rest_drawer(w, h);
    TrialDrawer_Hide();
    Test_Check(TrialDrawer_Step(MENU_STEP, mwui_square_columns(w, h, &every)).moved && UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK,
               "the drawer turns back and leaves its place");
    check_trim_over_slide(assets, api, w, h, &glyphs, &bars);
    Test_Check(glyphs > 0 && (!pair || bars > 0), "the words, and the bar of ENTER MATCH, did slide under the trim");
}

/**
 * Checks the drawer over the four maps of the Trials in every shape of window.
 * @param assets the assets
 * @param api the renderer
 */
static void check_trial_drawer(const UI_Assets *assets, const MoTechRendererApi *api)
{
    s_trial_focus = 19; /* a stage in the last column, for which the map glides in every window */
    for (int map = 0; map < 4; ++map) {
        s_trial_fighters = 1 + map % 2;
        s_trial_run = map >= 2;
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "a map opens");
        for (int step = 0; step < 2 * STEPS_IN; ++step)
            UI_SceneStep(MENU_STEP, nullptr);
        for (size_t s = 0; s < DRAWER_WINDOWS; ++s)
            check_drawer_picture(assets, api, k_drawer_windows[s][0], k_drawer_windows[s][1]);
        if (s_trial_fighters == 2 || s_trial_run) {
            check_drawer_under_trim(assets, api, 1440.0f, 900.0f);
            check_drawer_under_trim(assets, api, 640.0f, 480.0f);
        }
    }
    TrialDrawer_Shut();
    s_trial_focus = 4;
    s_trial_fighters = 1;
    s_trial_run = false;
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** Tells whether a draw is a glyph: a picture of one of the style banks of a font. */
static bool is_glyph(const Draw *draw, const UI_Font *font)
{
    for (int b = 0; b < font->metrics.bank_count; b++)
        if (draw->pixels == font->banks[b]->rgba)
            return true;
    return false;
}

/** The clear columns every glyph of the button check ends in, as the glyphs of the cartridge menu font end in clear columns. */
enum { FONT_TRAIL = 2 };

/** The glyphs of the words of one row in the last frame: how many, and the box around their inked columns. */
typedef struct Inked {
    int glyphs;
    MwuiRect box;
} Inked;

/** Gathers the glyphs of the last frame whose middle is level with a row and no further than a row width from it. */
static Inked inked_at(const UI_Font *font, MwuiRect row)
{
    Inked ink = {0, {INFINITY, INFINITY, -INFINITY, -INFINITY}};
    const float reach = row.x1 - row.x0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const MoTechRect at = rec.log[i].dst;
        const float x = at.x + 0.5f * at.w, y = at.y + 0.5f * at.h;
        if (!is_glyph(&rec.log[i], font) || y <= row.y0 || y >= row.y1 || x <= row.x0 - reach || x >= row.x1 + reach)
            continue;
        ++ink.glyphs;
        const float inked = at.w * (float)(FONT_CELL_W - FONT_TRAIL) / (float)FONT_CELL_W;
        ink.box = (MwuiRect){fminf(ink.box.x0, at.x), fminf(ink.box.y0, at.y), fmaxf(ink.box.x1, at.x + inked), fmaxf(ink.box.y1, at.y + at.h)};
    }
    return ink;
}

/**
 * Checks the words of the buttons of a map of a run in one window, with letters too wide for the buttons at their own size. A row of
 * the drawer is framed by its bar between the two round ends, and its words stand in the middle of that frame. The words of the strap
 * stand in the area of its press.
 * @param assets assets whose letters are that wide
 * @param api the renderer
 * @param w the width of the window
 * @param h its height
 */
static void check_button_words(const UI_Assets *assets, const MoTechRendererApi *api, float w, float h)
{
    static const struct {
        int id, letters;
        TrialDrawerHolds holds;
    } rows[] = {{TRIALS_ID_INVENTORY, 9, TRIAL_DRAWER_LIST}, {TRIALS_ID_LOADOUT, 7, TRIAL_DRAWER_LIST}, {TRIALS_ID_OPTIONS, 7, TRIAL_DRAWER_LIST},
                {TRIALS_ID_ENTER, 10, TRIAL_DRAWER_MATCH}, {TRIALS_ID_GO_BACK, 6, TRIAL_DRAWER_MATCH}};
    static uint64_t serial = 1u << 21u;
    const UI_Font *font = UI_AssetsPromptFont(assets);
    const MoTechImage *bar = UI_AssetsImage(assets, GLASS_SHADE_BAR_LIT);
    UI_SceneRow row;

    for (int out = 0; out < 2; ++out) {
        if (out)
            TrialDrawer_Show(TRIAL_DRAWER_LIST);
        else
            TrialDrawer_Shut();
        rest_drawer(w, h);
        Test_Check(UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the map of a run is built");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS && row_of(UI_LAYER_MENU, TRIALS_ID_PULL, &row),
                   "it draws with its strap");
        const MwuiRect strap = {row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h};
        const Inked says = inked_at(font, strap);
        Test_Check(says.glyphs >= (out ? 4 : 7) && says.box.x0 >= strap.x0 - 0.5f && says.box.x1 <= strap.x1 + 0.5f,
                   "LOADOUT or HIDE stands inside its strap");
    }
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        if (TrialDrawer_Holds() != rows[i].holds) {
            TrialDrawer_Show(rows[i].holds);
            Test_Check(UI_ScreenRefresh(TRIALS_OWNER_CATALOG) == MOTECH_OK && UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "the drawer holds the row");
        }
        Test_Check(row_of(UI_LAYER_MENU, rows[i].id, &row), "the row of the drawer stands");
        const MoTechPointerEvent move = {.serial = ++serial,
                                         .kind = MOTECH_POINTER_MOVE,
                                         .point = {(row.x0 + row.x1) * 0.5f * w, (row.y0 + row.y1) * 0.5f * h}};
        MwuiAction action;
        Test_Check(UI_ScenePointer(&move, w, h, &action) == MOTECH_OK, "the pointer moves onto it");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "it draws with its bar");
        const MwuiRect at = {row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h};
        MwuiRect frame = {0};
        int bars = 0;
        for (int d = 0; d < rec.count && d < MAX_DRAWS; ++d) {
            const Draw *draw = &rec.log[d];
            if (draw->pixels != bar->rgba)
                continue;
            ++bars;
            frame = (MwuiRect){draw->dst.x + draw->border.left, draw->dst.y, draw->dst.x + draw->dst.w - draw->border.right,
                               draw->dst.y + draw->dst.h};
        }
        const Inked ink = inked_at(font, at);
        Test_Check(bars == 1 && ink.glyphs == rows[i].letters, "the chosen row has its bar and all of its word");
        const bool inside = ink.box.x0 >= frame.x0 - 0.5f && ink.box.x1 <= frame.x1 + 0.5f && ink.box.y0 >= frame.y0 - 0.5f &&
                            ink.box.y1 <= frame.y1 + 0.5f;
        if (!inside)
            (void)fprintf(stderr, "row %d in %.0f by %.0f: words %.1f to %.1f, frame %.1f to %.1f\n", rows[i].id, (double)w, (double)h,
                          (double)ink.box.x0, (double)ink.box.x1, (double)frame.x0, (double)frame.x1);
        Test_Check(inside, "its word lies strictly inside the frame of the button");
        Test_Check(fabsf((ink.box.x0 - frame.x0) - (frame.x1 - ink.box.x1)) <= 1.5f, "and in the middle of it");
    }
    UI_ScenePointerRest();
}

/**
 * Checks the words of the buttons of a map of a run in every shape of window, 16:9 and 4:3 among them. Every glyph ends in clear
 * columns, so only words centred by their ink stand in the middle.
 * @param skins the skins of the assets
 * @param banks the atlases of the font
 * @param metrics the record of the font, whose letters this check sets further apart
 * @param art the wallpapers
 * @param api the renderer
 */
static void check_trial_button_words(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *const banks[],
                                     const UI_FontMetrics *metrics, const MoTechImage art[UI_ART_COUNT], const MoTechRendererApi *api)
{
    static uint8_t px[8 * 4 * 4];
    const MoTechImage picture = {8, 4, px};
    static const char *const plates[] = {UI_ART_CONSOLE_PLAIN_LEFT, UI_ART_CONSOLE_PLAIN_RIGHT, UI_ART_CONSOLE_WARM_LEFT,
                                         UI_ART_CONSOLE_WARM_RIGHT, UI_ART_CONSOLE_REST};
    UI_FontMetrics wide = *metrics;
    wide.letter_spacing = FONT_CELL_W - 1; /* a word of the list at its own size is wider than its row */
    UI_Assets *assets = nullptr;
    static uint8_t trailed_px[UI_FONT_BANKS_MAX][(UI_FONT_COLUMNS * FONT_CELL_W) * (UI_FONT_ROWS * FONT_CELL_H) * 4];
    MoTechImage trailed[UI_FONT_BANKS_MAX];
    const MoTechImage *trailed_banks[UI_FONT_BANKS_MAX];
    for (int b = 0; b < wide.bank_count; ++b) {
        memcpy(trailed_px[b], banks[b]->rgba, sizeof trailed_px[b]);
        for (size_t texel = 0; texel < sizeof trailed_px[b] / 4; ++texel)
            if (texel % FONT_CELL_W >= FONT_CELL_W - FONT_TRAIL)
                trailed_px[b][4 * texel + 3] = 0;
        trailed[b] = (MoTechImage){banks[b]->width, banks[b]->height, trailed_px[b]};
        trailed_banks[b] = &trailed[b];
    }
    Test_Check(UI_AssetsBorrow(skins, trailed_banks, &wide, art, &assets) == MOTECH_OK, "assets with wide letters");
    memset(px, 255, sizeof px);
    for (int i = 0; i < 220; ++i) {
        char key[8];
        Test_Check(snprintf(key, sizeof key, "%04d", i) == 4 && UI_AssetsAddImage(assets, key, &picture) == MOTECH_OK,
                   "a picture of the archive is added");
    }
    for (size_t i = 0; i < sizeof plates / sizeof plates[0]; ++i)
        Test_Check(UI_AssetsAddImage(assets, plates[i], &picture) == MOTECH_OK, "a plate of a console is added");

    s_trial_run = true;
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the map of a run opens");
    for (int step = 0; step < 2 * STEPS_IN; ++step)
        UI_SceneStep(MENU_STEP, nullptr);
    for (size_t s = 0; s < DRAWER_WINDOWS; ++s)
        check_button_words(assets, api, k_drawer_windows[s][0], k_drawer_windows[s][1]);
    TrialDrawer_Shut();
    s_trial_run = false;
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_AssetsFree(assets);
}

/**
 * Checks the matchup: ENTER MATCH and GO BACK are its rows, and the first has the focus and always has the yellow background behind its words, which stay inside it. The game clips each
 * fighter and the arena to their windows, and nothing is drawn over the arena.
 * @param assets the assets
 * @param api the renderer
 */
static void check_matchup(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float windows[][2] = {{640, 480}, {1440, 1080}, {1080, 1920}, {1280, 1024}, {1920, 1200}, {1920, 1080}, {2560, 1080}};
    const UI_Font *font = UI_AssetsPromptFont(assets);
    UI_ScreenReset();
    UI_SceneClearAll();
    UI_SelectStateGet()->bays = UI_SELECT_BAYS_MATCHUP;
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_MATCHUP) == MOTECH_OK, "the matchup opens");
    for (int step = 0; step < 2 * STEPS_IN; ++step)
        UI_SceneStep(MENU_STEP, nullptr);
    for (size_t s = 0; s < sizeof windows / sizeof windows[0]; ++s) {
        const float w = windows[s][0], h = windows[s][1];
        UI_SceneRow rows[UI_SCENE_MAX_BOXES], row;
        int takes = 0;
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "it draws in every window");
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
        for (int i = 0; i < count; ++i)
            takes += rows[i].focusable;
        Test_Check(row_of(UI_LAYER_MENU, MATCHUP_ID_GO_BACK, &row) && row.focusable, "GO BACK is a row");
        const MwuiRect back = {row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h};
        const Inked way = inked_at(font, back);
        Test_Check(way.glyphs == 6 && way.box.x0 > back.x0 && way.box.x1 < back.x1, "with its words inside");
        Test_Check(takes == 2 && UI_SceneFocus(UI_LAYER_MENU) == MATCHUP_ID_ENTER && row_of(UI_LAYER_MENU, MATCHUP_ID_ENTER, &row), "and ENTER MATCH is the other one, with the focus");
        const MwuiRect enter = {row.x0 * w, row.y0 * h, row.x1 * w, row.y1 * h};
        const uint8_t *yellow = UI_AssetsSkin(assets, MWUI_SKIN_FOCUS_BAR)->rgba;
        const MwuiRect lit = drawn_box(yellow);
        const Inked ink = inked_at(font, enter);
        Test_Check(near(lit.x0, enter.x0, 1.0f) && near(lit.x1, enter.x1, 1.0f) && near(lit.y0, enter.y0, 1.0f) && near(lit.y1, enter.y1, 1.0f),
                   "with the yellow background behind it");
        Test_Check(ink.glyphs == 10 && ink.box.x0 > enter.x0 && ink.box.x1 < enter.x1, "and its words inside");
        for (int corner = 0; corner < MATCHUP_CORNERS; ++corner) {
            MwuiRect game;
            Test_Check(row_of(UI_LAYER_MENU, MATCHUP_ID_FIGHTER + corner, &row) && UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW + corner, w, h, &game) == MOTECH_OK &&
                           near(row.x0 * w, game.x0, 0.5f) && near(row.x1 * w, game.x1, 0.5f) && near(row.y0 * h, game.y0, 0.5f) && near(row.y1 * h, game.y1, 0.5f),
                       "each fighter stands in the window the game draws it in");
        }
        MwuiRect arena;
        Test_Check(row_of(UI_LAYER_MENU, TRIALS_ID_VIEW_MATCHUP, &row) && UI_ArenaViewportRect(TRIALS_ID_VIEW_MATCHUP, true, w, h, &arena) == MOTECH_OK &&
                       near(row.x0 * w, arena.x0, 0.5f) && near(row.x1 * w, arena.x1, 0.5f) && near(row.y0 * h, arena.y0, 0.5f) && near(row.y1 * h, arena.y1, 0.5f),
                   "and so does the arena");
        for (int i = 0; i < rec.count; ++i) {
            const MoTechRect at = rec.log[i].dst;
            const bool over = at.x + at.w > arena.x0 + 1.0f && at.x < arena.x1 - 1.0f && at.y + at.h > arena.y0 + 1.0f && at.y < arena.y1 - 1.0f;
            const bool backdrop = rec.log[i].viewport.width != 0, steel = rec.log[i].pixels == UI_AssetsImage(assets, UI_ART_CONSOLE_LEFT)->rgba ||
                                                                          rec.log[i].pixels == UI_AssetsImage(assets, UI_ART_CONSOLE_RIGHT)->rgba;
            Test_Check(!over || backdrop || steel, "nothing is drawn over the arena");
        }
    }
    UI_SelectStateGet()->bays = UI_SELECT_BAYS_RACKED;
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** What a page with a console looks like. */
typedef struct ConsoleLook {
    int upper;     /* the id of the view on the first fighter, 0 for one the page does not name */
    int first_row; /* the first id of the rows on the glass */
    bool narrow;   /* the bays keep the width of the cartridge */
    bool wide;     /* the fighters fill the window and have no rack */
    bool drawer;   /* the edge of a drawer closes the page in place of the bar */
} ConsoleLook;

/**
 * Draws the open page at every shape of window with no rebuild between them and checks its left console from the edge of the
 * window inward: the bay, the rack against it, the steel past the rack, the glass past that and between the glass and the right end
 * every row the cursor stands on.
 * @param assets the assets
 * @param api the renderer
 * @param look what the page looks like
 */
static void check_console_shapes(const UI_Assets *assets, const MoTechRendererApi *api, ConsoleLook look)
{
    const int upper = look.upper, first_row = look.first_row;
    const bool narrow = look.narrow;
    const uint8_t *rack = UI_AssetsImage(assets, UI_ART_RACK_LEFT_UPPER)->rgba;
    const uint8_t *steel = UI_AssetsImage(assets, UI_ART_CONSOLE_LEFT)->rgba;
    const uint8_t *bar = UI_AssetsImage(assets, UI_ART_CONSOLE_BAR)->rgba, *rock = UI_AssetsRock(assets)->rgba;
    for (int s = 0; s < 2 * SHAPES; ++s) {
        /* up through the shapes and back down */
        const int at = s < SHAPES ? s : 2 * SHAPES - 1 - s;
        const float w = g_shapes[at].w, h = g_shapes[at].h, extra = narrow ? 0.0f : g_shapes[at].extra;
        const float cell = fminf(w / (float)MWUI_PAGE_COLUMNS, h / (float)MWUI_PAGE_ROWS);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "the page draws in the new window");
        MwuiRect game;
        Test_Check(UI_SelectViewportRect(UI_SELECT_ID_TREE_VIEW, w, h, &game) == MOTECH_OK, "the game has a box for the fighter");
        Test_Check(near(game.x1 - game.x0, (look.wide ? 66.0f : 34.0f + extra) * cell, 1.0f), "which is as wide as the window has room for");
        const MwuiRect console = drawn_box(steel), glass = drawn_box(rock);
        const MwuiRect right = look.drawer ? mwui_square_box((MwuiRect){0, 0, w, h}, PageConsoleWiden(narrow), (MwuiCells){TRIAL_DRAWER_REST, 2, 25, 217}, MWUI_HOLD_RIGHT)
                                           : drawn_box(bar);
        MwuiRect racked = drawn_box(rack);
        if (look.wide) { /* the steel of the opening, a cell of it in the box of a rack, stands against the window */
            Test_Check(drawn(rack) == 0, "no rack stands beside a fighter who fills his window");
            const float end = game.x0 + 66.0f * cell;
            racked = (MwuiRect){end, game.y0, end + cell, game.y1};
        } else {
            Test_Check(near(racked.x0, game.x1, 0.01f) && near(racked.x1 - racked.x0, 33.0f * cell, 1.0f), "the rack stands against the bay");
        }
        Test_Check(drawn(bar) == (look.drawer ? 0 : 1), "the bar closes a page with no drawer");
        Test_Check(near(console.x1 - console.x0, (100.0f + extra) * cell, 1.0f) && racked.x1 < console.x1, "in the steel around both");
        Test_Check(glass.x0 > racked.x1 && near(glass.x0 - racked.x1, 5.0f * cell, 1.0f), "the glass starts past the rack");
        Test_Check(glass.x1 - glass.x0 >= (look.drawer ? 178.0f : 187.0f) * cell - 1.0f, "and is never narrower than at 4:3");
        UI_SceneRow rows[UI_SCENE_MAX_BOXES];
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
        int found = 0, views = 0;
        for (int i = 0; i < count; ++i) {
            if (upper != 0 && rows[i].id == upper) {
                Test_Check(near(rows[i].x0 * w, game.x0, 0.5f) && near(rows[i].x1 * w, game.x1, 0.5f) &&
                               near(rows[i].y0 * h, game.y0, 0.5f) && near(rows[i].y1 * h, game.y1, 0.5f),
                           "which is the window of the page on him");
                ++views;
            }
            if (!rows[i].focusable || rows[i].id < first_row)
                continue;
            /* Where the page is as slim as its grid, the room of the options reaches one cell under the bar, and a stage of the last column
             * that is not chosen two cells under the edge of the drawer. */
            Test_Check(rows[i].x0 * w >= glass.x0 && rows[i].x1 * w <= right.x0 + (look.drawer ? 2.0f : 1.0f) * cell + 1.0f, "every row stands clear on the glass");
            ++found;
        }
        Test_Check(found > 0 && views == (upper != 0), "there are rows on it");
    }
}

/** The page of rows the options of the check show. */
static const MwuiNode *build_framed(void *state, int *focus_id)
{
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "=ROW"}, {.kind = MWUI_BUTTON, .id = 2, .text_key = "=BACK"}};
    static const MwuiNode panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(rows)};
    (void)state;
    *focus_id = 1;
    return ConsoleFrame_Wrap(&panel);
}

/** Answers no key, since the rows of build_framed are literal words. */
static const char *no_words(void *state, const char *key)
{
    (void)state, (void)key;
    return nullptr;
}

/**
 * Checks the console of the mission tree, of the map of a run and of the options at every shape of window.
 * @param assets the assets
 * @param api the renderer
 */
static void check_wide_consoles(const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { FRAMED_OWNER = 902 };
    const UI_ScreenDef framed = {.owner = FRAMED_OWNER, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "framed",
                                 .build = build_framed, .text = no_words, .type = &UI_SCREEN_MENU, .console_type = &UI_SCREEN_OPTIONS_STEEL};
    static const struct {
        int owner, view, first_row;
        bool paused; /* the options stand over a paused match, not over the mission tree */
    } pages[] = {{TRIALS_OWNER_CATALOG, TRIALS_ID_VIEW_UPPER, TRIALS_ID_LEVEL_FIRST, false},
                 {FRAMED_OWNER, 0, 1, false},
                 {FRAMED_OWNER, 0, 1, true}};
    Test_Check(UI_ScreenRegister(&framed) == MOTECH_OK, "the options page registers");
    for (int map = 0; map < 4; ++map) {
        s_trial_fighters = 1 + map % 2;
        s_trial_run = map >= 2;
        for (size_t p = 0; p < sizeof pages / sizeof pages[0]; ++p) {
            /* The options over another page than a map of the Trials may still have the wide bay of a lone fighter. */
            const bool pair = s_trial_fighters == 2, wide = (s_trial_run && !pages[p].paused) || pair;
            const bool narrow = pages[p].owner != FRAMED_OWNER || pages[p].paused || wide;
            UI_SelectStateGet()->narrow_bays = narrow; /* as the game says in every frame */
            UI_SelectStateGet()->bays = wide ? UI_SELECT_BAYS_WIDE : UI_SELECT_BAYS_RACKED;
            ConsoleFrame_Set(&(ConsoleFrame){
                .up = pages[p].owner == FRAMED_OWNER, .narrow = narrow, .wide = wide, .fighters = s_trial_fighters});
            UI_ScreenReset();
            UI_SceneClearAll();
            Test_Check(UI_ScreenOpen(pages[p].owner) == MOTECH_OK, "a page with a rack opens");
            for (int step = 0; step < 2 * STEPS_IN; ++step)
                UI_SceneStep(MENU_STEP, nullptr);
            check_console_shapes(assets, api, (ConsoleLook){.upper = pages[p].view, .first_row = pages[p].first_row, .narrow = narrow, .wide = wide,
                                                            .drawer = pages[p].owner == TRIALS_OWNER_CATALOG});
        }
    }
    s_trial_fighters = 1;
    s_trial_run = false;
    UI_SelectStateGet()->narrow_bays = false;
    UI_SelectStateGet()->bays = UI_SELECT_BAYS_RACKED;
    ConsoleFrame_Set(nullptr);
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Draws the mission tree at 4:3, 16:10 and 16:9 and checks that the keycap of its strap stands in the middle of the round
 * socket of the left console and that the words of the strap end short of it.
 * @param assets the assets
 * @param api the renderer
 */
static void check_strap_socket(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float sizes[][2] = {{1440, 1080}, {1680, 1050}, {1920, 1080}, {3344, 2074}};
    const uint8_t *words = UI_AssetsPromptFont(assets)->banks[UI_FONT_STYLE_THIN_STRAP]->rgba;
    SteelCap cap;
    Test_Check(steel_cap_for_key_name("tab", &cap) == 0, "the TAB cap resolves");
    reset(-1);
    Test_Check(steel_cap_emit(&cap, api, (MoTechRect){0, 0, 19, 13}, (MoTechColor){255, 255, 255, 255}) == MOTECH_OK,
               "a cap draws from the sheet");
    const uint8_t *sheet = rec.log[0].pixels;
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the mission tree opens");
    for (int step = 0; step < 2 * STEPS_IN; ++step)
        UI_SceneStep(MENU_STEP, nullptr);
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        const MwuiRect socket = mwui_square_box((MwuiRect){0, 0, w, h}, &k_console_widen, (MwuiCells)PAGE_SOCKET_LEFT,
                                                MWUI_HOLD_LEFT);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && rec.count <= MAX_DRAWS, "the mission tree draws");
        int caps = 0, letters = 0;
        for (int i = 0; i < rec.count; ++i) {
            const Draw *d = &rec.log[i];
            const float x = d->dst.x + d->dst.w * 0.5f, y = d->dst.y + d->dst.h * 0.5f;
            if (d->pixels == sheet) {
                ++caps;
                Test_Check(near(x, (socket.x0 + socket.x1) * 0.5f, 1.0f) && near(y, (socket.y0 + socket.y1) * 0.5f, 1.0f),
                           "the keycap stands in the middle of the socket");
                Test_Check(d->dst.x >= socket.x0 - 1.0f && d->dst.x + d->dst.w <= socket.x1 + 1.0f,
                           "the keycap is no wider than the socket");
                Test_Check(d->dst.w >= 0.9f * (socket.x1 - socket.x0), "and fills it");
            }
            if (d->pixels == words && x < socket.x1 && y > socket.y0 && y < socket.y1) {
                ++letters;
                Test_Check(d->dst.x + d->dst.w <= socket.x0 + 1.0f, "the words of the strap end short of the socket");
            }
        }
        Test_Check(caps == 1 && letters > 0, "the strap draws its words and one keycap");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Checks the row of the press prompt on the press page at 16:9 and 4:3: grown with its words, in the middle of the picture,
 * under the logo and inside the page. The row is listed without a draw, since the test assets hold no logo.
 * @param assets the assets
 * @param api the renderer
 */
static void check_title_prompt(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const float sizes[][2] = {{1920, 1080}, {640, 480}};
    UI_ScreensTitle();
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1];
        UI_ScreenReset();
        UI_SceneClearAll();
        Test_Check(UI_ScreenOpen(TITLE_OWNER_PRESS) == MOTECH_OK, "the press page opens");
        /* An open sets the target to the design size, so the frame comes after it. The page is not yet visible and draws
         * nothing, so the missing logo is never asked for. */
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "a frame sets the target size");
        UI_SceneRow row;
        Test_Check(row_of(UI_LAYER_MENU, TITLE_ID_PRESS, &row), "the press page lists its prompt");
        const float scale = fminf(w / 426.0f, h / 240.0f), page_h = h / scale;
        /* The room the weights share: the page less four gaps of 2, the prompt row and the least height of the logo. */
        const float shared = page_h - 8.0f - TITLE_PROMPT_H - 15.0f;
        const float logo_bottom = TITLE_LOGO_TOP * shared + 2.0f + 15.0f + TITLE_LOGO_HEIGHT * shared;
        Test_Check(near((row.x1 - row.x0) * w, TITLE_PROMPT_W * scale, 0.5f) &&
                       near((row.y1 - row.y0) * h, TITLE_PROMPT_H * scale, 0.5f) &&
                       near((row.x0 + row.x1) * 0.5f, 0.5f, 0.001f),
                   "the prompt row is centred and grown with its words");
        Test_Check(row.y0 * page_h >= logo_bottom + 2.0f && row.y1 < 1.0f,
                   "the prompt stands clear under the logo and inside the page");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/**
 * Checks PLAYER AWARDS at 16:9, 21:9 and 4:3: with no award beside the medals the places of the cartridge stand in the middle of the
 * glass, one distance from each other, and the rock shows in the glass alone.
 * @param assets the assets
 * @param api the renderer
 */
static void check_awards(const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { SOCKETS = 49 }; /* the player holds one of the 50 medals */
    static const struct {
        float w, h;
    } sizes[] = {{1920, 1080}, {1920, 810}, {640, 480}};
    const uint8_t *rock = UI_AssetsRock(assets)->rgba;
    const uint8_t *socket = UI_AssetsImage(assets, UI_ART_SOCKET)->rgba;
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(HONORS_OWNER_AWARDS) == MOTECH_OK, "PLAYER AWARDS opens");
    for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
        UI_SceneStep(MENU_STEP, nullptr);
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s].w, h = sizes[s].h, cell = h / 222.0f, wider = w / cell - 284.0f;
        int sockets = 0, large = 0;
        float first = INFINITY, last = 0.0f;
        float rock_end = 18.0f * cell;
        int rock_first = -1, rock_last = -1, rock_most = 0;
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "PLAYER AWARDS draws");
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const Draw *d = &rec.log[i];
            if (d->pixels == rock) {
                Test_Check(near(d->dst.x, 90.0f * cell, 1.0f) && near(d->dst.x + d->dst.w, (277.0f + wider) * cell, 1.0f) &&
                               near(d->dst.y, rock_end, 1.0f),
                           "the rock shows in the glass alone, band under band");
                rock_end = d->dst.y + d->dst.h;
                rock_first = rock_first < 0 ? d->color[3] : rock_first;
                rock_last = d->color[3];
                rock_most = d->color[3] > rock_most ? d->color[3] : rock_most;
            }
            if (!d->pixels || d->pixels == rock)
                continue;
            if (d->pixels == socket) {
                Test_Check(d->color[3] == 255 && near(d->dst.w, d->dst.h, 1.01f), "a socket is whole and round");
                if (d->dst.x < 90.0f * cell) {
                    ++large;
                    Test_Check(near(d->dst.w, 36.0f * cell, 1.01f), "the one under the cursor stands large in the bay");
                    continue;
                }
                ++sockets;
                first = fminf(first, d->dst.x + d->dst.w * 0.5f);
                last = fmaxf(last, d->dst.x + d->dst.w * 0.5f);
            }
        }
        Test_Check(near(rock_end, 201.0f * cell, 1.0f) && rock_first < 16 && rock_last < 16 && rock_most == 255,
                   "the glass reaches both its ends, clear at each and whole between them");
        Test_Check(sockets == SOCKETS && large == 1 && near((first + last) * 0.5f, (183.0f + wider * 0.5f) * cell, 1.0f) &&
                       near(last - first, 5.0f * 28.5f * cell, 1.01f),
                   "the places of the medals keep their distance in the middle of the glass");
    }
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** The awards of the page, none of them earned. */
static int s_locked = 0;
static int locked_count(void) { return s_locked; }
static bool locked_read(int index, HonorsAward *out)
{
    *out = (HonorsAward){.name = "AN AWARD", .goal = "A GOAL", .owner = "A GAME", .picture = "award/0", .locked = "award/0/locked"};
    return index >= 0 && index < locked_count();
}
static HonorsMedal locked_medal(int medal)
{
    (void)medal;
    return (HonorsMedal){0};
}

/** Tells whether the button of the first award is on PLAYER AWARDS, so a press of the strap was heard. */
static bool awards_open(void)
{
    UI_SceneRow row;
    return row_of(UI_LAYER_MENU, HONORS_ID_ITEM_FIRST + HONORS_ITEM_AWARD, &row);
}

/**
 * Checks PLAYER AWARDS with awards that are not earned at 16:9, 21:9 and 4:3, at rest and while it shifts: each is its whole dark medal,
 * also in the columns that run on under the steel at both sides, and the picture of the award itself is not drawn.
 * @param assets the assets, whose "award/0" is the picture of every award
 * @param api the renderer
 */
static void check_awards_locked(const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const HonorsSource source = {.count = locked_count, .read = locked_read, .medal = locked_medal};
    static const float sizes[][2] = {{1920, 1080}, {1920, 810}, {640, 480}};
    const uint8_t *dark = UI_AssetsImage(assets, "award/0/locked")->rgba, *own = UI_AssetsImage(assets, "award/0")->rgba;
    const uint8_t *socket = UI_AssetsImage(assets, UI_ART_SOCKET)->rgba;
    s_locked = 160; /* more columns than the widest window holds */
    Honors_SetSource(&source);
    UI_ScreenReset();
    UI_SceneClearAll();
    Honors_Enter(HONORS_OWNER_AWARDS);
    Test_Check(UI_ScreenOpen(HONORS_OWNER_AWARDS) == MOTECH_OK, "PLAYER AWARDS opens with awards");
    for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
        UI_SceneStep(MENU_STEP, nullptr);
    Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, 0, 0.0f, 0.0f) == MOTECH_OK && Honors_Step(1.0) == MOTECH_OK, "the strap brings them in");
    Test_Check(awards_open(), "and they stand");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const float w = sizes[s][0], h = sizes[s][1], cell = h / 222.0f, left = 102.0f * cell, right = w - 20.0f * cell;
        Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK && Honors_Step(1.0) == MOTECH_OK, "the page takes the size of the window");
        int ran_left = 0, ran_right = 0;
        for (int frame = 0; frame < 12; ++frame) {
            int left_side = 0, right_side = 0, large = 0, all = 0;
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "the page draws");
            for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
                const Draw *d = &rec.log[i];
                Test_Check(d->pixels != own, "no ghost of the picture of an award");
                if (d->pixels != dark && d->pixels != socket)
                    continue;
                Test_Check(d->color[3] == 255, "a badge that is not earned is whole");
                const bool bay = d->dst.y + d->dst.h * 0.5f > 60.0f * cell && near(d->dst.w, 36.0f * cell, 1.01f);
                large += bay;
                all += !bay;
                left_side += !bay && d->dst.x < left;
                right_side += !bay && d->dst.x + d->dst.w > right;
            }
            Test_Check(large == 1, "one stands large in the bay");
            Test_Check(all > left_side + right_side, "the others stand on the glass");
            /* While the page shifts, the gap between two columns may lie on an end of the glass. */
            Test_Check(frame > 0 || (right_side > 0 && left_side == 0), "and run on under the steel at the right from the left end");
            ran_left += left_side;
            ran_right += right_side;
            if (frame % 4 == 0)
                Test_Check(UI_ScreenInput(MWUI_IN_NEXT_PAGE, 0, 0.0f, 0.0f) == MOTECH_OK, "the page shifts");
            UI_SceneStep(MENU_STEP, nullptr);
            Test_Check(Honors_Step(MENU_STEP) == MOTECH_OK, "a step is taken");
        }
        Test_Check(ran_left > 0 && ran_right > 9, "and under that at both sides while the page shifts");
    }
    Honors_SetSource(nullptr);
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** Where the awards of a picture stand: how many are seen beside the steel, and the left edge of the first of them. */
typedef struct AwardsSeen {
    int count;
    float first;
} AwardsSeen;

/**
 * Draws PLAYER AWARDS and finds the awards that are seen, as a picture or as a coin. No coin may lie on steel.
 * @param assets the assets
 * @param api the renderer
 * @param w the width of the window
 * @param h its height
 * @return what is seen
 */
static AwardsSeen awards_seen(const UI_Assets *assets, const MoTechRendererApi *api, float w, float h)
{
    const uint8_t *dark = UI_AssetsImage(assets, "award/0/locked")->rgba, *bar = UI_AssetsImage(assets, UI_ART_CONSOLE_BAR)->rgba;
    const float cell = h / 222.0f, left = 102.0f * cell, right = w - 20.0f * cell, steel = w - 12.0f * cell;
    AwardsSeen seen = {.first = INFINITY};
    HonorsCoin coin;
    int last_award = -1, bar_at = -1;
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, w, h) == MOTECH_OK, "the page draws");
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        bar_at = d->pixels == bar ? i : bar_at;
        if (d->pixels != dark)
            continue;
        last_award = i;
        if (d->dst.x < steel) {
            ++seen.count;
            seen.first = fminf(seen.first, d->dst.x);
        }
    }
    Test_Check(bar_at > last_award, "the steel of the right console is drawn over every award");
    for (int i = 0; Honors_Coin(HONORS_OWNER_AWARDS, w, h, i, &coin); ++i) {
        /* The picture of the camera is 296 cells wide from 6 left of the page, and the coin stands at HONORS_STAND_MEDAL in it. */
        const float middle = coin.picture.x0 + (coin.picture.x1 - coin.picture.x0) * (HONORS_STAND_MEDAL.x + 6.0f) / 296.0f;
        Test_Check(middle - 9.5f * cell > left - 2.0f && middle + 9.5f * cell < right + 2.0f, "no coin lies on steel");
        if (coin.item >= HONORS_ITEM_AWARD) {
            ++seen.count;
            seen.first = fminf(seen.first, middle - 7.0f * cell);
        }
    }
    return seen;
}

/**
 * Checks the swap of PLAYER AWARDS at 16:9 and 4:3, with the awards of one row and with more columns: they come from behind the right
 * steel and are all behind it again before the page lets them go, and the medals stand at the left end of the glass beside them.
 * @param assets the assets
 * @param api the renderer
 */
static void check_awards_swap(const UI_Assets *assets, const MoTechRendererApi *api)
{
    enum { SLIDE = 24 };
    static const HonorsSource source = {.count = locked_count, .read = locked_read, .medal = locked_medal};
    static const float sizes[][2] = {{1920, 1080}, {640, 480}};
    static const int counts[] = {4, 13};
    const uint8_t *socket = UI_AssetsImage(assets, UI_ART_SOCKET)->rgba;
    Honors_SetSource(&source);
    for (int test = 0; test < 4; ++test) {
        const float w = sizes[test % 2][0], h = sizes[test % 2][1], cell = h / 222.0f, right = w - 20.0f * cell;
        s_locked = counts[test / 2];
        UI_ScreenReset();
        UI_SceneClearAll();
        Honors_Enter(HONORS_OWNER_AWARDS);
        Test_Check(UI_ScreenOpen(HONORS_OWNER_AWARDS) == MOTECH_OK, "PLAYER AWARDS opens");
        for (int tick = 0; tick < 2 * STEPS_IN; ++tick)
            UI_SceneStep(MENU_STEP, nullptr);
        (void)awards_seen(assets, api, w, h);
        Test_Check(Honors_Step(MENU_STEP) == MOTECH_OK && awards_seen(assets, api, w, h).count == 0, "it starts with the medals alone");
        for (int way = 1; way >= -1; way -= 2) {
            AwardsSeen before = awards_seen(assets, api, w, h);
            Test_Check(UI_ScreenInput(MWUI_IN_OPTIONS, 0, 0.0f, 0.0f) == MOTECH_OK, "the strap is pressed");
            for (int tick = 1; tick <= SLIDE + 2; ++tick) {
                UI_SceneStep(MENU_STEP, nullptr);
                Test_Check(Honors_Step(AWARD_FOLD_SECONDS / SLIDE) == MOTECH_OK, "a step is taken");
                const AwardsSeen now = awards_seen(assets, api, w, h);
                Test_Check((now.count - before.count) * way >= 0, "the awards come, or go, and none turns round");
                Test_Check(!before.count || !now.count || (before.first - now.first) * (float)way > -2.0f, "they slide one way");
                Test_Check(before.count || !now.count || now.first > right - 80.0f * cell, "the first one is seen beside the right steel");
                Test_Check(way > 0 || tick < SLIDE - 1 || !now.count, "and they are behind it before the slide ends");
                before = now;
            }
            Test_Check((before.count > 0) == (way > 0), "the strap brings them in and takes them away");
            float first = INFINITY;
            for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
                if (rec.log[i].pixels == socket && rec.log[i].dst.x > 90.0f * cell)
                    first = fminf(first, rec.log[i].dst.x);
            const float middle = 0.5f * (w + 82.0f * cell) - 2.5f * 28.5f * cell - 7.0f * cell;
            Test_Check(near(first, way > 0 ? 104.5f * cell : middle, 1.01f), "the medals stand at the left end beside them and in the middle alone");
        }
    }
    Honors_SetSource(nullptr);
    UI_ScreenReset();
    UI_SceneClearAll();
}

/** How many gold fills of a width stand in the last frame, and the left edge of the last of them. */
static int fills_of(float width, float *x)
{
    int found = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        if (rec.log[i].pixels == nullptr && near(rec.log[i].dst.w, width, 1.0f)) {
            ++found;
            if (x)
                *x = rec.log[i].dst.x;
        }
    }
    return found;
}

/**
 * Finds the picture of a width among the draws of the frame.
 * @param width the width in pixels
 * @return its alpha, or -1 when no such picture is drawn
 */
static int late_alpha(float width)
{
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        if (rec.log[i].pixels && fabsf(rec.log[i].dst.w - width) < 0.5f)
            return rec.log[i].color[3];
    return -1;
}

/** The colours of the three parts of the page that folds. */
enum { FOLD_STEEL_RGB = 0x102030, FOLD_GLASS_RGB = 0x405060, FOLD_ROW_RGB = 0x708090 };

/**
 * Finds the one fill of a colour in the last frame.
 * @param rgb the colour as 0xRRGGBB
 * @param out receives its box, untouched when there is none
 * @return true when it is drawn
 */
static bool fill_box(unsigned rgb, MoTechRect *out)
{
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        const unsigned seen = (unsigned)d->color[0] << 16u | (unsigned)d->color[1] << 8u | (unsigned)d->color[2];
        if (d->pixels == nullptr && seen == rgb) {
            *out = d->dst;
            return true;
        }
    }
    return false;
}

/** Whether a box is where another one is after a scale about a point. */
static bool scaled_box(MoTechRect box, MoTechRect rest, float cx, float cy, float sx, float sy)
{
    const bool across = near(box.x, cx + (rest.x - cx) * sx, 1.0f) && near(box.w, rest.w * sx, 1.0f);
    return across && near(box.y, cy + (rest.y - cy) * sy, 1.0f) && near(box.h, rest.h * sy, 1.0f);
}

/**
 * Checks a page with no console and no panel: it folds whole. Its glass follows the curve of a calm pane about its own middle, its
 * rows spring about the middle of the picture, what stays stands from the first picture through the wait, and a render stands on
 * the curve at its own time.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_folding_page(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode body[] = {
        {.kind = MWUI_FILL, .rgb = FOLD_STEEL_RGB, .stays = 1, .cells = {10, 20, 55, 30}},
        {.kind = MWUI_FILL, .rgb = FOLD_GLASS_RGB, .pane = 1, .cells = {80, 40, 100, 150}},
        {.kind = MWUI_FILL, .rgb = FOLD_ROW_RGB, .cells = {90, 150, 40, 20}},
    };
    static const MwuiNode root = {.kind = MWUI_PAGE, MWUI_CHILDREN(body)};
    static const double phases[] = {0.0, 0.25, 0.5, 0.75, 1.0};
    const float tw = 1136.0f, th = 888.0f; /* four pixels a cell */
    const MoTechRect steel = {40, 80, 220, 120}, glass = {320, 160, 400, 600}, row = {360, 600, 160, 80};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_RESULTS, .design_w = theme->design_w, .design_h = theme->design_h,
                            .backdrop = UI_BACKDROP_BLACK, .text = words};
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the page sets");
    const double out = menu_anim_seconds(&MENU_ANIM_FOLD_OUT), opened = STEPS_IN * MENU_STEP;
    for (int tick = 0; tick < STEPS_IN + STEPS_OUT + STEPS_BARE; ++tick) {
        if (tick == STEPS_IN) {
            Test_Check(UI_SceneSettled(UI_LAYER_MENU) && UI_SceneQueue(UI_LAYER_MENU, &scene), "it stands and gives way to the next");
        }
        UI_SceneStep(MENU_STEP, nullptr);
        for (size_t p = 0; p < sizeof phases / sizeof phases[0]; ++p) {
            const double at = (tick + phases[p]) * MENU_STEP;
            const bool closes = tick >= STEPS_IN;
            const MenuPose pose = menu_anim_pose(closes ? &MENU_ANIM_FOLD_OUT : &MENU_ANIM_CALM_IN, closes ? at - opened : at);
            const bool gone = !(pose.rows.x > 0.0f) || (closes && at - opened > out - 1e-6);
            MoTechRect box = {0};
            menu_lag_set((1.0 - (phases[p])) * MENU_STEP);
            reset(-1);
            Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "a folding page draws");
            Test_Check(fill_box(FOLD_STEEL_RGB, &box) && scaled_box(box, steel, 0.0f, 0.0f, 1.0f, 1.0f), "what stays never moves");
            if (gone) {
                Test_Check(!fill_box(FOLD_GLASS_RGB, &box) && !fill_box(FOLD_ROW_RGB, &box), "nothing else stands in the hold");
                continue;
            }
            Test_Check(fill_box(FOLD_GLASS_RGB, &box) &&
                           scaled_box(box, glass, glass.x + glass.w * 0.5f, glass.y + glass.h * 0.5f,
                                      pose.glass.x1 - pose.glass.x0, pose.glass.y1 - pose.glass.y0),
                       "the glass folds about its own middle and never passes its size");
            Test_Check(fill_box(FOLD_ROW_RGB, &box) && scaled_box(box, row, tw * 0.5f, th * 0.5f, pose.rows.x, pose.rows.y),
                       "a row springs about the middle of the picture");
        }
    }
    menu_lag_set(0.0);
    UI_SceneClearAll();
}

/** How many black fills of a width stand in the last frame. */
static int shut_of(float width)
{
    int found = 0;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
        const Draw *d = &rec.log[i];
        const bool black = d->color[0] == 0 && d->color[1] == 0 && d->color[2] == 0 && d->color[3] == 255;
        found += d->pixels == nullptr && black && near(d->dst.w, width, 1.0f);
    }
    return found;
}

/**
 * Checks the windows of a console page while its doors move: one the game draws nothing in is shut black, so what lies behind never shows,
 * and one that slides stays open. Both are open once the doors stand.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_door_windows(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode body[] = {
        {.kind = MWUI_VIEWPORT, .id = 1, .window = 1, .hold = MWUI_HOLD_LEFT, .cells = {18, 15, 66, 80}},
        {.kind = MWUI_VIEWPORT, .id = 2, .window = 1, .slides = 1, .hold = MWUI_HOLD_LEFT, .cells = {18, 128, 50, 79}},
    };
    static const MwuiNode root = {.kind = MWUI_PAGE, .chrome = 1, MWUI_CHILDREN(body)};
    const float tw = 1136.0f, th = 888.0f; /* four pixels a cell */
    const UI_Scene page = {.root = &root, .theme = theme, .type = &UI_SCREEN_CONSOLE, .design_w = theme->design_w, .design_h = theme->design_h,
                           .backdrop = UI_BACKDROP_BLACK, .text = words};
    UI_SceneClearAll();
    menu_lag_set(0.0);
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &page), "a page with windows sets");
    int shut = 0;
    for (int tick = 0; tick < 2 * STEPS_DOORS_IN && !UI_SceneSettled(UI_LAYER_MENU); ++tick) {
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && shut_of(50.0f * 4.0f) == 0, "a window that slides is never shut");
        shut += shut_of(66.0f * 4.0f);
        UI_SceneStep(MENU_STEP, nullptr);
    }
    reset(-1);
    Test_Check(shut > 0 && UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && shut_of(66.0f * 4.0f) == 0, "doors that stand open the other one");
    Test_Check(UI_SceneDismiss(UI_LAYER_MENU), "the page leaves");
    UI_SceneStep(MENU_STEP, nullptr);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && shut_of(66.0f * 4.0f) == 1 && shut_of(50.0f * 4.0f) == 0,
               "and its window is shut from the first picture of the doors");
    UI_SceneClearAll();
}

/**
 * Checks the console doors: the sides of a page that names its consoles slide in from past the screen with the middle
 * hidden, a page of the same consoles changes in place, another set closes and opens them, and a pause panel is up and
 * gone in one frame.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_consoles(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode body[] = {
        {.kind = MWUI_FILL, .gold = 1, .hold = MWUI_HOLD_LEFT, .cells = {0, 0, 71, 222}},
        {.kind = MWUI_FILL, .gold = 1, .hold = MWUI_HOLD_RIGHT, .cells = {213, 0, 71, 222}},
        {.kind = MWUI_FILL, .gold = 1, .cells = {100, 50, 40, 100}},
        {.kind = MWUI_FILL, .gold = 1, .hold = MWUI_HOLD_LEFT, .pane = 1, .cells = {71, 0, 22, 222}},
    };
    static const MwuiNode late_body[] = {
        {.kind = MWUI_FILL, .gold = 1, .hold = MWUI_HOLD_LEFT, .cells = {0, 0, 71, 222}},
        {.kind = MWUI_IMAGE, .text_key = "portrait", .fit = MWUI_FIT_STRETCH, .late = 1, .cells = {100, 50, 30, 30}},
    };
    static const MwuiNode late_root = {.kind = MWUI_PAGE, .chrome = 3, MWUI_CHILDREN(late_body)};
    static const MwuiNode first_root = {.kind = MWUI_PAGE, .chrome = 1, MWUI_CHILDREN(body)};
    static const MwuiNode same_root = {.kind = MWUI_PAGE, .chrome = 1, MWUI_CHILDREN(body)};
    static const MwuiNode other_root = {.kind = MWUI_PAGE, .chrome = 2, MWUI_CHILDREN(body)};
    const float tw = 1136.0f, th = 888.0f; /* four pixels a cell */
    const float side = 71.0f * 4.0f, middle = 40.0f * 4.0f;
    const UI_Scene first = {.root = &first_root, .theme = theme, .type = &UI_SCREEN_CONSOLE, .design_w = theme->design_w, .design_h = theme->design_h,
                            .backdrop = UI_BACKDROP_BLACK, .text = words};
    UI_Scene same = first, other = first;
    same.root = &same_root;
    other.root = &other_root;
    float left = 0.0f, right = 0.0f;
    int events = 0;

    UI_SceneClearAll();
    menu_lag_set(0.0);
    Test_Check(!UI_SceneKeepsDoors(UI_LAYER_MENU, 1) && !UI_SceneKeepsDoors(-1, 1), "no page keeps the doors of an empty layer");
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &first), "a console page sets");
    Test_Check(UI_SceneKeepsDoors(UI_LAYER_MENU, 1) && !UI_SceneKeepsDoors(UI_LAYER_MENU, 2) && !UI_SceneKeepsDoors(UI_LAYER_MENU, 0),
               "a page of the same consoles alone keeps its doors");
    for (int tick = 0; tick < STEPS_DOORS_LEAD; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && fills_of(middle, nullptr) == 0 &&
                       !UI_SceneSettled(UI_LAYER_MENU),
                   "the rock is bare while the doors slide out of the picture");
    }
    UI_SceneStep(MENU_STEP, &events);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && fills_of(middle, nullptr) == 0,
               "the middle stays hidden while the doors move");
    Test_Check(fills_of(side, &left) == 2 && !UI_SceneSettled(UI_LAYER_MENU), "both doors are on their way");
    Test_Check(fills_of(22.0f * 4.0f, nullptr) == 0, "a pane of glass held to a side stays off the door of that side");
    for (int tick = STEPS_DOORS_LEAD + 1; tick < STEPS_DOORS_IN; ++tick)
        UI_SceneStep(MENU_STEP, &events);
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && fills_of(middle, nullptr) == 1 && UI_SceneSettled(UI_LAYER_MENU),
               "shut doors show the middle");
    Test_Check(fills_of(side, &right) == 2 && near(right, tw - side, 1.0f), "the right door rests at its own side");

    Test_Check(UI_SceneQueue(UI_LAYER_MENU, &same) && UI_SceneSettled(UI_LAYER_MENU), "the same consoles change in place");
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(((unsigned)events & (unsigned)MWUI_EVENT_OPEN_SOUND) != 0u &&
                   ((unsigned)events & (unsigned)MWUI_EVENT_CLOSE_SOUND) != 0u,
               "a change in place keeps its cues");

    Test_Check(UI_SceneQueue(UI_LAYER_MENU, &other) && !UI_SceneSettled(UI_LAYER_MENU), "other consoles part the doors");
    Test_Check(UI_SceneKeepsDoors(UI_LAYER_MENU, 1), "a closing that has not moved is taken back by a page of its consoles");
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(!UI_SceneKeepsDoors(UI_LAYER_MENU, 1) && !UI_SceneKeepsDoors(UI_LAYER_MENU, 2), "doors that have parted bring in what follows");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && fills_of(middle, nullptr) == 0 && fills_of(side, &right) == 2 &&
                   near(right, tw - side + 0.667f * MENU_DOOR_TRAVEL * tw, 1.5f),
               "a leaving door is two thirds of the original's travel out after its first picture");
    int ticks = 1;
    for (; ticks < 32 && !UI_SceneSettled(UI_LAYER_MENU); ++ticks)
        UI_SceneStep(MENU_STEP, &events);
    Test_Check(ticks == STEPS_DOORS_OUT + STEPS_DOORS_IN - 1,
               "doors part, and the next ones start to slide on the tick they are gone");

    /* A late picture waits out the doors and the 15 frames after them, then fades in and stays. */
    UI_Scene late = first;
    late.root = &late_root;
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &late), "a page with a late picture sets");
    for (int tick = 1; tick <= STEPS_DOORS_IN + STEPS_LATE + 2; ++tick) {
        UI_SceneStep(MENU_STEP, &events);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK, "the page draws at every tick");
        const int after = tick - STEPS_DOORS_IN;
        const float in = after < 0 ? 0.0f : menu_late_share((after + 1) * MENU_STEP);
        Test_Check(abs(late_alpha(30.0f * 4.0f) - (in > 1e-3f ? (int)lroundf(255.0f * in) : -1)) <= 1,
                   "a late picture comes in by a fourth a tick after its wait");
        const UI_SceneStage standing = after + 1 >= STEPS_LATE ? UI_STAGE_COMPLETE : UI_STAGE_SHUT;
        const UI_SceneStage next = after + 1 >= 0 ? standing : UI_STAGE_MOVING;
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) == (after >= 0) && UI_SceneNextStage(UI_LAYER_MENU) == next,
                   "the stage of the next tick is known a tick before: shut with the doors, complete with the pictures");
    }
    Test_Check(UI_SceneShow(UI_LAYER_MENU, &late) && UI_SceneNextStage(UI_LAYER_MENU) == UI_STAGE_COMPLETE,
               "a page shown at once has everything on it");
    Test_Check(UI_SceneNextStage(-1) == UI_STAGE_MOVING && UI_SceneNextStage(UI_LAYER_COUNT) == UI_STAGE_MOVING,
               "a layer out of range never stands");

    /* A page with no late picture is complete with its doors, with no frame between. */
    UI_SceneClearAll();
    Test_Check(UI_SceneNextStage(UI_LAYER_MENU) == UI_STAGE_COMPLETE && UI_SceneSet(UI_LAYER_MENU, &first), "a page sets");
    for (int tick = 1; tick <= STEPS_DOORS_IN + 1; ++tick) {
        const UI_SceneStage next = tick >= STEPS_DOORS_IN ? UI_STAGE_COMPLETE : UI_STAGE_MOVING;
        Test_Check(UI_SceneNextStage(UI_LAYER_MENU) == next, "the page is complete with the tick that shuts its doors");
        UI_SceneStep(MENU_STEP, &events);
        Test_Check(UI_SceneSettled(UI_LAYER_MENU) == (next == UI_STAGE_COMPLETE), "and that tick shuts them");
    }

    static const MwuiNode pause_rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "back"}};
    static const MwuiNode pause_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(pause_rows)};
    UI_Scene pause = first;
    pause.root = &pause_root;
    pause.type = &UI_SCREEN_PAUSE;
    pause.backdrop = UI_BACKDROP_PAUSE;
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &pause) && UI_SceneSettled(UI_LAYER_MENU), "a pause panel is up at once");
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(UI_SceneDismiss(UI_LAYER_MENU), "it dismisses");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && rec.count == 0, "nothing of it is left on the screen");
    UI_SceneStep(MENU_STEP, &events);
    Test_Check(!UI_SceneHeld(UI_LAYER_MENU) && ((unsigned)events & (unsigned)MWUI_EVENT_CLOSED) != 0u,
               "and the next tick clears the layer");
}

/**
 * Checks steel in the middle of a page of consoles: it slides with the door it names, what stays stands from the first picture to
 * the last also while the doors are gone, and a picture is drawn through its colour.
 * @param theme the theme
 * @param assets the assets
 * @param api the renderer
 */
static void check_middle_doors(const MwuiTheme *theme, const UI_Assets *assets, const MoTechRendererApi *api)
{
    static const MwuiNode body[] = {
        {.kind = MWUI_FILL, .rgb = FOLD_STEEL_RGB, .stays = 1, .cells = {0, 0, 284, 20}},
        {.kind = MWUI_FILL, .rgb = FOLD_GLASS_RGB, .stays = 1, .door = MWUI_DOOR_LEFT, .cells = {82, 40, 60, 100}},
        {.kind = MWUI_FILL, .rgb = FOLD_ROW_RGB, .stays = 1, .door = MWUI_DOOR_RIGHT, .cells = {142, 40, 60, 100}},
        {.kind = MWUI_IMAGE, .text_key = "portrait", .fit = MWUI_FIT_STRETCH, .rgb = 0x334455, .cells = {100, 50, 30, 30}},
    };
    static const MwuiNode root = {.kind = MWUI_PAGE, .chrome = 1, MWUI_CHILDREN(body)};
    const float tw = 1136.0f, th = 888.0f; /* four pixels a cell */
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_CONSOLE, .design_w = theme->design_w,
                            .design_h = theme->design_h, .backdrop = UI_BACKDROP_ROCK, .text = words};
    UI_SceneClearAll();
    menu_lag_set(0.0);
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "a page of middle steel sets");
    for (int tick = 1; tick <= STEPS_DOORS_IN; ++tick) {
        MoTechRect still = {0}, left = {0}, right = {0};
        UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, tw, th) == MOTECH_OK && fill_box(FOLD_STEEL_RGB, &still) && near(still.x, 0.0f, 0.5f),
                   "what stays never moves");
        const float shown = menu_anim_pose(&MENU_ANIM_DOORS_IN, tick * MENU_STEP).doors;
        const float out = (1.0f - shown) * MENU_DOOR_TRAVEL * tw;
        const bool seen = fill_box(FOLD_GLASS_RGB, &left) && fill_box(FOLD_ROW_RGB, &right);
        Test_Check(seen || shown < 1e-3f, "steel shows as soon as its door does");
        Test_Check(!seen || (near(left.x, 328.0f - out, 1.0f) && near(right.x, 568.0f + out, 1.0f)), "each half slides with its door");
    }
    bool tinted = false;
    for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i)
        tinted = tinted || (rec.log[i].pixels && fabsf(rec.log[i].dst.w - 120.0f) < 0.5f && rec.log[i].color[0] == 0x33 &&
                            rec.log[i].color[1] == 0x44 && rec.log[i].color[2] == 0x55 && rec.log[i].color[3] == 255);
    Test_Check(tinted, "a picture is drawn through its colour once the doors are shut");
    UI_SceneClearAll();
}

/** One key binding row of the keycap page: words with a cap among them and a cap as its value. */
#define CAP_ROW(a, b) \
    {.kind = MWUI_CHOICE, .min_w = 400, .text_key = "=BIND " MWUI_CAP_MARK "cap/=" a MWUI_CAP_MARK, \
     .value_key = "=" MWUI_CAP_MARK "cap/=" b MWUI_CAP_MARK}

/**
 * A page of ten rows with twenty keycaps draws all its words first and all its caps after them, from one sheet, so the
 * image changes a handful of times and not twice a cap.
 * @param assets the assets
 * @param api the recording renderer
 */
static void keycap_page(const UI_Assets *assets, const MoTechRendererApi *api)
{
    ui_test_pack_load();
    static const MwuiNode rows[] = {
        CAP_ROW("A", "B"), CAP_ROW("C", "D"), CAP_ROW("E", "F"), CAP_ROW("G", "H"), CAP_ROW("I", "J"),
        CAP_ROW("K", "L"), CAP_ROW("M", "N"), CAP_ROW("O", "P"), CAP_ROW("Q", "R"), CAP_ROW("S", "T"),
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(rows)};
    const MwuiTheme *theme = mwui_theme_shared();
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .text = words};
    SteelCap cap;
    Test_Check(steel_cap_for_binding("a", &cap) == 0, "the letter cap resolves");
    reset(-1);
    Test_Check(steel_cap_emit(&cap, api, (MoTechRect){0, 0, 16, 16}, (MoTechColor){255, 255, 255, 255}) == MOTECH_OK,
               "a cap draws from the sheet");
    const uint8_t *sheet = rec.log[0].pixels;

    UI_SceneClearAll();
    Test_Check(open_scene(UI_LAYER_MENU, &scene), "the keycap page sets");
    reset(-1);
    const int emitted = UI_SceneEmit(assets, api, 1920, 1080);
    Test_Check(emitted == MOTECH_OK && rec.count <= MAX_DRAWS, "the keycap page draws");
    int caps = 0, changes = 0;
    const uint8_t *held = nullptr;
    for (int i = 0; i < rec.count; ++i) {
        const uint8_t *pixels = rec.log[i].pixels;
        if (!pixels)
            continue;
        changes += pixels != held;
        held = pixels;
        caps += pixels == sheet;
    }
    Test_Check(caps == 20, "every cap of the page draws from the sheet");
    Test_Check(changes <= 6, "the words and the caps each stay one run");
    UI_SceneClearAll();
    SteelPack_Unload();
}

/**
 * Gives the words of a page with one bar, whose level is the longest a row shows.
 * @param user unused
 * @param key the text key
 * @return the words
 */
static const char *bar_words(void *user, const char *key)
{
    (void)user;
    return strcmp(key, "val") == 0 ? "100%" : "MASTER VOLUME:";
}

/**
 * Tells whether a draw is flat and opaque in the color of a theme.
 * @param d the draw
 * @param color the color of the theme
 * @return true for a flat draw in it
 */
static bool is_flat(const Draw *d, uint32_t color)
{
    uint8_t rgba[4];
    rgba_of(color, rgba);
    return !d->pixels && memcmp(d->color, rgba, sizeof rgba) == 0;
}

/**
 * Checks over one pulse that the words and the bar of the chosen row of glass swing between 0.9 and 1.25 times their colour.
 * The green channel tells it, which the peak does not clip.
 * @param assets the assets
 * @param api the renderer
 * @param color the colour of the chosen words
 */
static void check_words_swing(const UI_Assets *assets, const MoTechRendererApi *api, uint32_t color)
{
    int low = 255, high = 0, words_seen = 0;
    for (int tick = 0; tick < 60; ++tick) {
        UI_SceneStep(MENU_STEP, nullptr);
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920.0f, 1080.0f) == MOTECH_OK, "the swinging page draws");
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const Draw *d = &rec.log[i];
            if (!chosen_shade(d, color))
                continue;
            words_seen += d->pixels != nullptr;
            low = d->color[1] < low ? d->color[1] : low;
            high = d->color[1] > high ? d->color[1] : high;
        }
    }
    uint8_t base[4];
    rgba_of(color, base);
    Test_Check(words_seen > 0, "the words of the chosen row draw in its colour");
    Test_Check(abs(low - (int)lroundf((float)base[1] * 0.9f)) <= 3 && abs(high - (int)lroundf((float)base[1] * 1.25f)) <= 3,
               "they swing between 0.9 and 1.25 times it");
}

/**
 * Checks the bar of a row as the cartridge draws it: an outline and a flat fill in the color of the words, and clear glass between.
 * @param assets the assets
 * @param api the renderer
 * @param theme the theme
 */
static void check_bar_look(const UI_Assets *assets, const MoTechRendererApi *api, const MwuiTheme *theme)
{
    enum { TOP, FOOT, LEFT, RIGHT, FILL, PARTS };
    static const MwuiNode rows[] = {{.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "val"},
                                    {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}};
    static const MwuiNode greyed[] = {{.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "val", .disabled = 1},
                                      {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}};
    static const MwuiNode live = {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, MWUI_CHILDREN(rows)};
    static const MwuiNode grey = {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, MWUI_CHILDREN(greyed)};
    static const struct {
        const MwuiNode *root;
        int focus;
        MwuiColor color;
    } looks[] = {{&live, 4, MWUI_COLOR_GLASS_TEXT}, {&live, 3, MWUI_COLOR_GLASS_TEXT_FOCUS}, {&grey, 4, MWUI_COLOR_GLASS_TEXT_DISABLED}};
    for (size_t k = 0; k < sizeof looks / sizeof looks[0]; ++k) {
        const UI_Scene scene = {.root = looks[k].root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .focus_id = looks[k].focus, .text = words, .level = level_of};
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a bar sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920.0f, 1080.0f) == MOTECH_OK, "the page draws");
        MoTechRect part[PARTS] = {0};
        int count = 0, others = 0;
        const uint32_t color = theme->color[looks[k].color];
        const bool swings = looks[k].color == MWUI_COLOR_GLASS_TEXT_FOCUS;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const Draw *d = &rec.log[i];
            const bool in_colour = swings ? !d->pixels && chosen_shade(d, color) : is_flat(d, color);
            if (in_colour && count++ < PARTS)
                part[count - 1] = d->dst;
            others += is_flat(d, 0xFF000000u | (uint32_t)sys_progress_bed[0] * 0x010101u);
        }
        Test_Check(count == PARTS && others == 0, "a bar is its outline and its fill in the color of its words, with no bed");
        const float line = part[TOP].h, foot = part[FOOT].y + part[FOOT].h, end = part[TOP].x + part[TOP].w;
        Test_Check(line >= 1.0f && part[FOOT].h == line && part[LEFT].w == line && part[RIGHT].w == line &&
                       part[RIGHT].x + line == end && part[LEFT].x == part[TOP].x && part[LEFT].y == part[TOP].y + line &&
                       part[LEFT].y + part[LEFT].h == part[FOOT].y,
                   "the outline is one thin line around the bar");
        const MoTechRect fill = part[FILL];
        Test_Check(fill.x > part[LEFT].x + line && fill.y > part[LEFT].y && fill.y + fill.h < foot - line, "a gap runs around the fill");
        Test_Check(near(fill.w, (end - fill.x - (fill.x - part[TOP].x)) * 0.5f, 1.0f), "the fill is as wide as its level");
        if (swings)
            check_words_swing(assets, api, color);
    }
    UI_SceneClearAll();
}

/**
 * Checks at every size of the matrix that the level of a bar is drawn in the menu font of the rows and that no glyph of it, its
 * outline included, leaves the frame of the bar, in a page of low rows and in one of full rows.
 * @param assets the assets
 * @param api the renderer
 * @param theme the theme
 */
static void check_level_in_bar(const UI_Assets *assets, const MoTechRendererApi *api, const MwuiTheme *theme)
{
    enum { LEVEL_GLYPHS = 5 * (sizeof "100%" - 1) };
    static const MwuiNode rows[] = {{.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "val"}};
    static const MwuiNode roots[] = {{.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, MWUI_CHILDREN(rows)},
                                     {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, MWUI_CHILDREN(rows)}};
    const uint8_t *ink = UI_AssetsInkFont(assets)->banks[0]->rgba;
    for (size_t at = 0; at < 2 * TEST_MATRIX_SIZE_COUNT; ++at) {
        const TestMatrixSize *size = &test_matrix_sizes[at / 2];
        const UI_Scene scene = {.root = &roots[at % 2], .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .text = bar_words, .level = level_of};
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a bar sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, (float)size->width, (float)size->height) == MOTECH_OK && rec.count <= MAX_DRAWS,
                   size->label);
        MoTechRect frame = {0};
        int inked = 0;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            const MoTechRect part = rec.log[i].dst;
            inked += rec.log[i].pixels == ink;
            if (!is_flat(&rec.log[i], theme->color[MWUI_COLOR_GLASS_TEXT]))
                continue;
            if (!(frame.w > 0.0f))
                frame = part;
            frame.h = fmaxf(frame.h, part.y + part.h - frame.y);
        }
        Test_Check(frame.w > 0.0f, "the bar has its outline");
        /* The level is the last line in ink. In another font its place here is taken by the label, which stands off the bar. */
        int seen = 0, glyphs = 0;
        for (int i = 0; i < rec.count && i < MAX_DRAWS; ++i) {
            if (rec.log[i].pixels != ink || ++seen <= inked - LEVEL_GLYPHS)
                continue;
            const MoTechRect g = rec.log[i].dst;
            Test_Check(g.x >= frame.x && g.y >= frame.y && g.x + g.w <= frame.x + frame.w && g.y + g.h <= frame.y + frame.h,
                       "no glyph of a level leaves its bar");
            ++glyphs;
        }
        Test_Check(glyphs == LEVEL_GLYPHS, "the bar has its level");
    }
    UI_SceneClearAll();
}

static const char *choice_words(void *user, const char *key)
{
    (void)user;
    return strcmp(key, "val") == 0 ? "ON" : "WARS";
}

/**
 * Checks that a greyed value of a live row is drawn in the disabled color, on glass and on a skinned panel, while its label keeps the
 * color of the row, with the cursor on the row and off it.
 * @param assets the assets
 * @param api the renderer
 * @param theme the theme
 */
static void check_value_disabled(const UI_Assets *assets, const MoTechRendererApi *api, const MwuiTheme *theme)
{
    enum { VALUE_GLYPHS = 2 };
    static const MwuiNode rows[2][2] = {
        {{.kind = MWUI_CHOICE, .id = 3, .text_key = "title", .value_key = "val"}, {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}},
        {{.kind = MWUI_CHOICE, .id = 3, .text_key = "title", .value_key = "val", .value_disabled = 1},
         {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}}};
    static const MwuiNode roots[2][2] = {
        {{.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, MWUI_CHILDREN(rows[0])},
         {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, MWUI_CHILDREN(rows[1])}},
        {{.kind = MWUI_PANEL, .min_w = 200, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(rows[0])},
         {.kind = MWUI_PANEL, .min_w = 200, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(rows[1])}}};
    static const MwuiColor disabled[2] = {MWUI_COLOR_GLASS_TEXT_DISABLED, MWUI_COLOR_ROW_DISABLED};
    for (int k = 0; k < 8; ++k) {
        const int skinned = k / 4, grey = k / 2 % 2, focus = k % 2 ? 3 : 4;
        const UI_Scene scene = {.root = &roots[skinned][grey], .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                .design_h = theme->design_h, .focus_id = focus, .text = choice_words};
        Test_Check(open_scene(UI_LAYER_MENU, &scene), "a page with a choice sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, api, 1920.0f, 1080.0f) == MOTECH_OK && rec.count <= MAX_DRAWS, "the page draws");
        const uint32_t argb = theme->color[disabled[skinned]];
        const uint8_t want[4] = {(uint8_t)(argb >> 16U), (uint8_t)(argb >> 8U), (uint8_t)argb, (uint8_t)(argb >> 24U)};
        /* Glass words come from the ink font and the others from the menu font, so any textured draw in the color counts. */
        int greyed = 0;
        for (int i = 0; i < rec.count; ++i)
            greyed += rec.log[i].pixels && memcmp(rec.log[i].color, want, sizeof want) == 0;
        Test_Check(greyed == (grey ? VALUE_GLYPHS : 0), "only a greyed value takes the disabled color");
    }
    UI_SceneClearAll();
}

/**
 * Runs the scene checks through a recording renderer table.
 * @return MOTECH_OK or a negative MoTechStatus
 */
int main(void)
{
    static uint8_t font_px[(UI_FONT_COLUMNS * FONT_CELL_W) * (UI_FONT_ROWS * FONT_CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * FONT_CELL_W, UI_FONT_ROWS * FONT_CELL_H, font_px};
    static uint8_t white_px[sizeof font_px];
    memset(white_px, 255, sizeof white_px);
    const MoTechImage white_atlas = {atlas.width, atlas.height, white_px};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, FONT_CELL_W, FONT_CELL_H);
    metrics.widths[0] = 0;
    /* The thin words of a page read the later banks of the font. */
    metrics.bank_count = UI_FONT_STYLE_THIN_WHITE + 1;
    const MoTechImage *const banks[UI_FONT_STYLE_THIN_WHITE + 1] = {&atlas, &white_atlas, &atlas, &atlas,
                                                                    &atlas, &atlas,       &atlas};

    static uint8_t rock_px[ROCK_W * ROCK_H * 4], inset_px[INSET_W * INSET_H * 4];
    memset(rock_px, 200, sizeof rock_px);
    memset(inset_px, 90, sizeof inset_px);
    const MoTechImage art[UI_ART_COUNT] = {[UI_ART_ROCK] = {ROCK_W, ROCK_H, rock_px},
                                           [UI_ART_ROCK_INSET] = {INSET_W, INSET_H, inset_px}};

    /* Skins: one PNG sized image per skin of the theme, as the loader would give. */
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK && assets, "assets wrap borrowed images");
    MoTechImage holed[MWUI_SKIN_COUNT];
    memcpy(holed, skins, sizeof holed);
    holed[MWUI_SKIN_SOCKET].rgba = nullptr;
    UI_Assets *refused = nullptr;
    Test_Check(UI_AssetsBorrow(holed, banks, &metrics, art, &refused) == MOTECH_ERR_NOT_FOUND && !refused,
               "a skin with no pixels is refused and nothing stands in for it");

    const MoTechRendererApi api = api_of();
    check_level_in_bar(assets, &api, theme);
    check_bar_look(assets, &api, theme);
    check_value_disabled(assets, &api, theme);
    static const MwuiNode rows[] = {
        {.kind = MWUI_LABEL, .text_key = "title"},
        {.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "val"},
        {.kind = MWUI_BUTTON, .id = 4, .text_key = "back"},
    };
    /* A panel with a skin of its own keeps the row skins and the focus bar a pane of glass does without. */
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 1, .min_w = 200, .skin = MWUI_SKIN_SIDEBAR,
                                  MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = 4, .text = words, .level = level_of};
    UI_SceneClearAll();
    Test_Check(!UI_SceneActive() && UI_SceneTopLayer() == -1, "no scene before a set");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && rec.count == 0,
               "no scene draws nothing and is not an error");
    Test_Check(!UI_SceneSet(UI_LAYER_MENU, &(UI_Scene){.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .text = words}),
               "a scene with no design size is refused");
    Test_Check(!UI_SceneSet(UI_LAYER_COUNT, &scene), "a layer out of range is refused");
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene) && UI_SceneActive() && UI_SceneTopLayer() == UI_LAYER_MENU,
               "a scene sets");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == 4, "the focus starts where the scene says");
    for (int i = 0; i < STEPS_IN; ++i)
        UI_SceneStep(MENU_STEP, nullptr);

    reset(-1);
    const int emitted = UI_SceneEmit(assets, &api, 640, 480);
    if (emitted != MOTECH_OK)
        (void)fprintf(stderr, "scene emit answered status %d\n", emitted);
    Test_Check(emitted == MOTECH_OK, "the scene draws");
    Test_Check(drawn(skin_px[MWUI_SKIN_SIDEBAR]) > 0 && drawn(skin_px[MWUI_SKIN_BUTTON]) > 0 &&
                   drawn(skin_px[MWUI_SKIN_BUTTON_FOCUS]) > 0,
               "the panel, the slider row and the focused button wear their skins");
    /* each inked glyph draws one quad and no shadow but the level of the slider, drawn five times; the blank of GO BACK draws none */
    Test_Check(rec.text_quads == (int)(strlen("OPTIONS") + strlen("OPTIONS") + 5 * strlen("ON") + strlen("GOBACK")),
               "every word of the tree is drawn through the atlas");

    reset(2);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_IO, "a failed draw is the error of the frame");

    static const MwuiNode lost_rows[] = {{.kind = MWUI_BUTTON, .id = 9, .text_key = "missing"}};
    static const MwuiNode lost = {.kind = MWUI_PANEL, .id = 1, MWUI_CHILDREN(lost_rows)};
    const UI_Scene lost_scene = {.root = &lost, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                                 .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &lost_scene), "the second scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_NOT_FOUND,
               "a text key with no words is an error and not a blank row");

    Test_Check(open_scene(UI_LAYER_MENU, &scene), "the first scene sets again");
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
    static const MwuiNode notice = {.kind = MWUI_PANEL, .id = 20, .skin = MWUI_SKIN_SIDEBAR, MWUI_CHILDREN(notice_rows)};
    const UI_Scene notice_scene = {.root = &notice, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                   .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &scene) && open_scene(UI_LAYER_NOTICE, &notice_scene) &&
                   UI_SceneTopLayer() == UI_LAYER_NOTICE,
               "a notice layer sets over the menu layer");
    Test_Check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_FOCUS && action.id == 21 &&
                   UI_SceneFocus(UI_LAYER_NOTICE) == 21,
               "the topmost layer takes the input, and with no row lit the first accept only lights one");
    Test_Check(UI_SceneInput(MWUI_IN_ACCEPT, 0, 0, &action) && action.kind == MWUI_ACT_ACTIVATE && action.id == 21,
               "the next accept activates it");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK && drawn(skin_px[MWUI_SKIN_SIDEBAR]) >= 2,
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

    /* The node kinds: image, cover image, grid, text entry, viewport, bar and cap. */
    static uint8_t image_px[8 * 4 * 4];
    memset(image_px, 255, sizeof image_px);
    const MoTechImage picture = {8, 4, image_px};
    Test_Check(UI_AssetsAddImage(assets, "portrait", &picture) == MOTECH_OK, "a borrowed image is added under its key");
    Test_Check(UI_AssetsAddImage(assets, "portrait", &picture) == MOTECH_ERR_EXISTS, "a second add of a key is refused");
    /* The pictures of the menu archive, which the mission tree and Badges draw. The medal socket, the glow at the
     * sides of a console's glass, the steel and the rack have pixels of their own. */
    static uint8_t socket_px[sizeof image_px];
    const MoTechImage socket = {8, 4, socket_px};
    static uint8_t glow_px[sizeof image_px];
    const MoTechImage glow = {8, 4, glow_px};
    static const char *const own[] = {UI_ART_CONSOLE_LEFT, UI_ART_CONSOLE_RIGHT, UI_ART_CONSOLE_BAR, UI_ART_RACK_LEFT_UPPER};
    enum { OWN = sizeof own / sizeof own[0] };
    static uint8_t own_px[OWN][sizeof image_px];
    memset(own_px, 255, sizeof own_px);
    for (int i = 0; i < 220; ++i) {
        char key[8];
        Test_Check(snprintf(key, sizeof key, "%04d", i) == 4, "an archive key is formatted");
        const bool side = strcmp(key, UI_ART_GLASS_LEFT) == 0 || strcmp(key, UI_ART_GLASS_RIGHT) == 0;
        MoTechImage art_of_key = strcmp(key, UI_ART_SOCKET) == 0 ? socket : side ? glow : picture;
        for (int k = 0; k < OWN; ++k)
            if (strcmp(key, own[k]) == 0)
                art_of_key.rgba = own_px[k];
        Test_Check(UI_AssetsAddImage(assets, key, &art_of_key) == MOTECH_OK, "a picture of the archive is added");
    }
    Test_Check(UI_AssetsAddImage(assets, UI_ART_CONSOLE_PLAIN_LEFT, &picture) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_CONSOLE_PLAIN_RIGHT, &picture) == MOTECH_OK,
               "and the consoles with no strap");
    static uint8_t warm_px[sizeof image_px];
    const MoTechImage warm = {8, 4, warm_px};
    memset(warm_px, 255, sizeof warm_px);
    Test_Check(UI_AssetsAddImage(assets, UI_ART_CONSOLE_WARM_LEFT, &warm) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_CONSOLE_WARM_RIGHT, &picture) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_CONSOLE_REST, &picture) == MOTECH_OK,
               "and the warm steel of their straps and the resting edge");
    static uint8_t dark_px[sizeof image_px], award_px[sizeof image_px];
    const MoTechImage dark = {8, 4, dark_px}, award = {8, 4, award_px};
    Test_Check(UI_AssetsAddImage(assets, "award/0/locked", &dark) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, "award/0", &award) == MOTECH_OK,
               "both pictures of an award are added");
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
        {.kind = MWUI_CAP, .id = 44, .value_key = "menu.accept", .min_w = 20, .min_h = 14},
    };
    static const MwuiNode kinds = {.kind = MWUI_PANEL, .id = 30, MWUI_CHILDREN(kinds_rows)};
    const UI_Scene kinds_scene = {.root = &kinds, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .text = words, .level = level_of};
    Test_Check(open_scene(UI_LAYER_MENU, &kinds_scene), "a scene of the node kinds sets");
    UI_SceneRow all[16];
    const int all_count = UI_SceneRows(UI_LAYER_MENU, all, 16);
    Test_Check(all_count == 11, "the panel, image, grid, four cells, entry, viewport, bar and cap are all solved");
    const UI_SceneRow *view = nullptr, *cell31 = nullptr, *cell34 = nullptr, *cap = nullptr;
    for (int i = 0; i < all_count; ++i) {
        view = all[i].id == 43 ? &all[i] : view;
        cell31 = all[i].id == 31 ? &all[i] : cell31;
        cell34 = all[i].id == 34 ? &all[i] : cell34;
        cap = all[i].id == 44 ? &all[i] : cap;
    }
    Test_Check(view && view->kind == MWUI_VIEWPORT && !view->focusable && view->x1 > view->x0 && view->y1 > view->y0,
               "a viewport reserves a box and takes no focus");
    Test_Check(cap && cap->kind == MWUI_CAP && !cap->focusable && cap->x1 > cap->x0 && cap->y1 > cap->y0,
               "a keycap reserves a box and takes no focus");
    Test_Check(cell31 && cell34 && cell34->x0 > cell31->x0 && cell34->y0 > cell31->y0 &&
                   fabsf((cell31->x1 - cell31->x0) - (cell34->x1 - cell34->x0)) < 1e-4f,
               "a grid lays its children in equal cells row by row");
    static const MwuiNode kinds_plain_rows[] = {
        {.kind = MWUI_IMAGE, .id = 40, .text_key = "portrait", .min_w = 32, .min_h = 16},
        {.kind = MWUI_GRID, .id = 41, .columns = 2, MWUI_CHILDREN(cells)},
        {.kind = MWUI_TEXT_ENTRY, .id = 42, .text_key = "title", .value_key = "=ZED"},
        {.kind = MWUI_VIEWPORT, .id = 43, .min_w = 60, .min_h = 60},
        {.kind = MWUI_BAR, .id = 3, .text_key = "title", .value_key = "val"},
    };
    static const MwuiNode kinds_plain = {.kind = MWUI_PANEL, .id = 30, MWUI_CHILDREN(kinds_plain_rows)};
    const UI_Scene kinds_plain_scene = {.root = &kinds_plain, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                        .design_h = theme->design_h, .text = words, .level = level_of};
    Test_Check(open_scene(UI_LAYER_MENU, &kinds_plain_scene), "the kinds with no cap set");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the kinds draw");
    /* A word in glass is drawn nine times, eight of them its shadow, and the level of a bar five times, four of them its outline. */
    Test_Check(rec.text_quads == (int)(9 * (4 * strlen("GOBACK") + strlen("OPTIONS") + strlen("ZED") + strlen("OPTIONS")) +
                                       5 * strlen("ON")),
               "a literal key draws its own words and the image and the viewport draw none");
    Test_Check(drawn(image_px) == 1, "a contained image draws once");

    static const MwuiNode cover_rows[] = {
        {.kind = MWUI_IMAGE, .id = 45, .text_key = "portrait", .min_w = 80, .min_h = 80, .fit = MWUI_FIT_COVER},
    };
    static const MwuiNode cover_root = {.kind = MWUI_PANEL, .id = 46, MWUI_CHILDREN(cover_rows)};
    const UI_Scene cover_scene = {.root = &cover_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &cover_scene), "a scene with a covering image sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the covering image draws");
    UI_SceneRow cover_row;
    const Draw *cover_draw = nullptr;
    for (int i = 0; i < rec.count; ++i)
        cover_draw = rec.log[i].pixels == image_px ? &rec.log[i] : cover_draw;
    Test_Check(row_of(UI_LAYER_MENU, 45, &cover_row) && cover_draw &&
                   near(cover_draw->dst.w, (cover_row.x1 - cover_row.x0) * 640.0f, 0.5f) &&
                   near(cover_draw->dst.h, (cover_row.y1 - cover_row.y0) * 480.0f, 0.5f) &&
                   near(cover_draw->dst.w / cover_draw->src.w, cover_draw->dst.h / cover_draw->src.h, 1e-3f) &&
                   cover_draw->src.w < 8.0f + 1e-3f && cover_draw->src.h <= 4.0f + 1e-3f,
               "a covering image fills its whole box with one uniform scale and crops the overflow");

    static const MwuiNode lost_image_rows[] = {{.kind = MWUI_IMAGE, .id = 50, .text_key = "unloaded"}};
    static const MwuiNode lost_image = {.kind = MWUI_PANEL, .id = 49, MWUI_CHILDREN(lost_image_rows)};
    const UI_Scene lost_image_scene = {.root = &lost_image, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                       .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &lost_image_scene) && UI_SceneEmit(assets, &api, 640, 480) == MOTECH_ERR_NOT_FOUND,
               "an image the assets do not hold is an error and not a blank");
    Test_Check(UI_AssetsPrepare(assets, nullptr, &lost_image) == MOTECH_ERR_NOT_FOUND,
               "preparing an unheld image with no VFS is refused");
    static const MwuiNode bad_grid = {.kind = MWUI_GRID, .id = 60, .columns = 0, MWUI_CHILDREN(cells)};
    Test_Check(!UI_SceneSet(UI_LAYER_HUD, &(UI_Scene){.root = &bad_grid, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                                      .design_h = theme->design_h, .text = words}) ||
                   UI_SceneRows(UI_LAYER_HUD, all, 16) == -1,
               "a grid with no columns does not solve");
    UI_SceneClearAll();

    check_panels_centred(theme, assets, &api);
    check_uniform_aspect(theme, assets, &api);
    check_square_pixels(theme, assets, &api);
    check_wallpapers(theme, assets, &api, &scene);
    check_glass(theme, assets, &api);
    check_static(theme, assets, &api);
    check_smooth(theme, assets, &api);
    check_calm(theme, assets, &api);
    check_lifecycle(theme, assets, &api, &scene, skin_px[MWUI_SKIN_SIDEBAR]);
    check_switch_sizes(theme, assets, &api, &scene, skin_px[MWUI_SKIN_SIDEBAR]);
    check_still(assets, &api, &scene, skin_px);
    check_presented_hold(assets, &api, &scene, skin_px[MWUI_SKIN_SIDEBAR]);
    check_sweep_and_fill(theme, assets, &api);
    check_soft_pane(theme, assets, &api, image_px);
    check_pause_rows(theme, assets, &api, UI_AssetsFont(assets)->banks[UI_FONT_STYLE_HIGHLIGHT]->rgba, skin_px);
    check_folding_page(theme, assets, &api);
    check_consoles(theme, assets, &api);
    check_door_windows(theme, assets, &api);
    check_middle_doors(theme, assets, &api);
    check_row_words(theme, assets, &api);
    check_windows(theme, assets, &api);
    check_digit_in_tall_label(theme, assets, &api);
    check_name_in_glass(theme, assets, &api);
    check_text_fit(theme, assets, &api);
    check_focus_bar(assets, &api, &scene, skin_px[MWUI_SKIN_FOCUS_BAR]);
    check_bare_highlight(theme, assets, &api, skin_px);
    check_tall_highlight(theme, assets, &api, skin_px);
    ui_test_pack_load(); /* a strap of a registered screen draws a keycap, up to the last results check */
    check_registered_screens(assets, &api);
    check_strap_socket(assets, &api);
    check_trial_bays(assets, &api);
    check_notice_prompts(assets, &api);
    check_matchup(assets, &api);
    check_wide_consoles(assets, &api);
    check_trial_drawer(assets, &api);
    check_trial_button_words(skins, banks, &metrics, art, &api);
    check_title_prompt(assets, &api);
    check_awards(assets, &api);
    check_awards_locked(assets, &api);
    check_awards_swap(assets, &api);
    check_honors_doors(assets, &api);
    check_results_words(theme, assets, &api);
    check_results_frame(theme, assets, &api);
    SteelPack_Unload();
    check_results_bounds(assets, &api);
    Test_Check(RomText(ROM_TEXT_OK) && strcmp(RomText(ROM_TEXT_OK), "OK") == 0 && RomText(ROM_TEXT_NAME) &&
                   RomText(ROM_TEXT_CREATE_PLAYER) && !RomText(-1),
               "the cartridge strings of the sweep resolve and an unknown id answers nullptr");

    /* Plain prompt button draws no skin and no focus bar, in the subtle prompt color, with smooth alpha modulation. */
    static const MwuiNode plain_rows[] = {{.kind = MWUI_BUTTON, .id = 5, .text_key = "back", .plain = 1}};
    static const MwuiNode plain_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(plain_rows)};
    const UI_Scene plain_scene = {.root = &plain_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .focus_id = 5, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &plain_scene), "a plain prompt scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the plain prompt draws");
    Test_Check(drawn(skin_px[MWUI_SKIN_BUTTON]) == 0 && drawn(skin_px[MWUI_SKIN_BUTTON_FOCUS]) == 0 &&
                   drawn(skin_px[MWUI_SKIN_FOCUS_BAR]) == 0,
               "a plain prompt draws no button box or focus bar");
    float plain_glyph_h = 0.0f;
    for (int i = 0; i < rec.count; ++i)
        plain_glyph_h = gold_bank(assets, rec.log[i].pixels) ? fmaxf(plain_glyph_h, rec.log[i].dst.h) : plain_glyph_h;
    UI_SceneClearAll();

    static const MwuiNode large_rows[] = {{.kind = MWUI_BUTTON, .id = 5, .text_key = "back", .plain = 1,
                                           .min_h = TITLE_PROMPT_H, .letters = TITLE_PROMPT_LETTERS}};
    static const MwuiNode large_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(large_rows)};
    const UI_Scene large_scene = {.root = &large_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .focus_id = 5, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &large_scene), "a large plain prompt scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the large plain prompt draws");
    float large_glyph_h = 0.0f;
    for (int i = 0; i < rec.count; ++i)
        large_glyph_h = gold_bank(assets, rec.log[i].pixels) ? fmaxf(large_glyph_h, rec.log[i].dst.h) : large_glyph_h;
    Test_Check(plain_glyph_h > 0.0f && near(large_glyph_h / plain_glyph_h, TITLE_PROMPT_LETTERS, 0.02f),
               "a plain prompt with larger letters draws its glyphs that much taller");
    UI_SceneRow large_row;
    Test_Check(row_of(UI_LAYER_MENU, 5, &large_row), "the large plain prompt lists its row");
    for (int i = 0; i < rec.count; ++i) {
        const Draw *glyph = &rec.log[i];
        if (!gold_bank(assets, glyph->pixels))
            continue;
        Test_Check(glyph->dst.x >= large_row.x0 * 640.0f - 0.5f && glyph->dst.x + glyph->dst.w <= large_row.x1 * 640.0f + 0.5f &&
                       glyph->dst.y >= large_row.y0 * 480.0f - 0.5f &&
                       glyph->dst.y + glyph->dst.h <= large_row.y1 * 480.0f + 0.5f,
                   "no glyph of the large prompt leaves its row");
    }
    UI_SceneClearAll();

    /* A long line in a narrow box shrinks. Even lines beside it shrink by the same share, others keep their size. */
    for (int even = 0; even <= 1; ++even) {
        const MwuiNode lines[] = {
            {.kind = MWUI_LABEL, .text_key = "=GO BACK GO BACK", .bare = 1, .letters = 1.0f, .even = even,
             .cells = {0, 60, 40, 30}},
            {.kind = MWUI_LABEL, .text_key = "=GO", .bare = 1, .letters = 1.0f, .even = even, .cells = {180, 60, 100, 30}},
        };
        const MwuiNode line_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(lines)};
        const UI_Scene line_scene = {.root = &line_page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words};
        Test_Check(open_scene(UI_LAYER_MENU, &line_scene), "a scene of two lines sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the two lines draw");
        float narrow_h = 0.0f, wide_h = 0.0f;
        for (int i = 0; i < rec.count; ++i) {
            const Draw *glyph = &rec.log[i];
            float *height = glyph->dst.x < 320.0f ? &narrow_h : &wide_h;
            *height = gold_bank(assets, glyph->pixels) ? fmaxf(*height, glyph->dst.h) : *height;
        }
        Test_Check(narrow_h > 0.0f && wide_h > 0.0f, "both lines have glyphs");
        Test_Check(even ? near(narrow_h, wide_h, 0.5f) : wide_h > narrow_h + 1.0f,
                   "even lines are one size and other lines are sized alone");
        UI_SceneClearAll();
    }

    /* A line capped by other words is no taller than those in a box of the same size. A longer line still shrinks past them. */
    static const struct {
        const char *words, *tall_as;
    } capped[] = {{"=GO", nullptr}, {"=GO BACK GO BACK", nullptr}, {"=GO", "GO BACK GO BACK"},
                  {"=GO BACK GO BACK GO BACK", "GO BACK GO BACK"}};
    float capped_h[4] = {0};
    for (int c = 0; c < 4; ++c) {
        const MwuiNode lines[] = {{.kind = MWUI_LABEL, .text_key = capped[c].words, .tall_as = capped[c].tall_as, .bare = 1,
                                   .letters = 1.0f, .fits = 1, .cells = {100, 60, 40, 30}}};
        const MwuiNode line_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(lines)};
        const UI_Scene line_scene = {.root = &line_page, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                     .design_h = theme->design_h, .text = words};
        Test_Check(open_scene(UI_LAYER_MENU, &line_scene), "a scene of a capped line sets");
        reset(-1);
        Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the capped line draws");
        for (int i = 0; i < rec.count; ++i)
            capped_h[c] = gold_bank(assets, rec.log[i].pixels) ? fmaxf(capped_h[c], rec.log[i].dst.h) : capped_h[c];
        UI_SceneClearAll();
    }
    Test_Check(capped_h[0] > capped_h[1] + 1.0f, "a short line alone is taller than a longer one");
    Test_Check(near(capped_h[2], capped_h[1], 0.5f), "a capped short line is as tall as its cap");
    Test_Check(capped_h[3] > 0.0f && capped_h[3] < capped_h[1] - 1.0f, "a longer line shrinks past its cap");

    const UI_Scene faded_plain_scene = {.root = &plain_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                        .design_h = theme->design_h, .focus_id = 5, .text = words, .level = half_alpha};
    Test_Check(open_scene(UI_LAYER_MENU, &faded_plain_scene), "a faded plain prompt scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the faded plain prompt draws");
    bool saw_faded_glyph = false;
    for (int i = 0; i < rec.count; ++i) {
        if (gold_bank(assets, rec.log[i].pixels) && rec.log[i].color[0] > 0 && rec.log[i].color[3] >= 120 &&
            rec.log[i].color[3] <= 135)
            saw_faded_glyph = true;
    }
    Test_Check(saw_faded_glyph, "a plain prompt modulates glyph alpha smoothly from scene level");
    UI_SceneClearAll();

    /* An image node with pixel_aspect scales its displayed width proportionally. */
    static const MwuiNode aspect_rows[] = {
        {.kind = MWUI_IMAGE, .id = 47, .text_key = "portrait", .min_w = 100, .min_h = 100, .pixel_aspect = 1.25f},
    };
    static const MwuiNode aspect_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(aspect_rows)};
    const UI_Scene aspect_scene = {.root = &aspect_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                   .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &aspect_scene), "an aspect image scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the aspect image draws");
    const Draw *aspect_draw = nullptr;
    for (int i = 0; i < rec.count; ++i)
        aspect_draw = rec.log[i].pixels == image_px ? &rec.log[i] : aspect_draw;
    Test_Check(aspect_draw && near(aspect_draw->dst.w / aspect_draw->dst.h, 2.5f, 0.01f),
               "pixel_aspect scales the displayed width of a contained image");
    UI_SceneClearAll();

    /* A node with an alpha draws its image and its words at that alpha of 255, and a node with none draws opaque. */
    static const MwuiNode alpha_rows[] = {
        {.kind = MWUI_IMAGE, .id = 48, .text_key = "portrait", .min_w = 40, .min_h = 40, .alpha = 0x96},
        {.kind = MWUI_LABEL, .id = 0, .text_key = "title", .alpha = 175},
    };
    static const MwuiNode alpha_root = {.kind = MWUI_VBOX, MWUI_CHILDREN(alpha_rows)};
    const UI_Scene alpha_scene = {.root = &alpha_root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w,
                                  .design_h = theme->design_h, .text = words};
    Test_Check(open_scene(UI_LAYER_MENU, &alpha_scene), "an alpha scene sets");
    reset(-1);
    Test_Check(UI_SceneEmit(assets, &api, 640, 480) == MOTECH_OK, "the alpha scene draws");
    bool saw_image_alpha = false, saw_glyph_alpha = false, saw_opaque_glyph = false;
    for (int i = 0; i < rec.count; ++i) {
        saw_image_alpha = saw_image_alpha || (rec.log[i].pixels == image_px && rec.log[i].color[3] == 0x96);
        saw_glyph_alpha = saw_glyph_alpha || (gold_bank(assets, rec.log[i].pixels) && rec.log[i].color[0] == 255 &&
                                              rec.log[i].color[3] == 175);
        saw_opaque_glyph = saw_opaque_glyph || (gold_bank(assets, rec.log[i].pixels) && rec.log[i].color[0] == 255 &&
                                                rec.log[i].color[3] == 255);
    }
    Test_Check(saw_image_alpha, "an image node draws at its alpha");
    Test_Check(saw_glyph_alpha && !saw_opaque_glyph, "a label node draws its glyphs at its alpha");
    UI_SceneClearAll();

    check_hover_lights(theme, assets, &api);
    check_glow_node(theme, assets, &api);
    check_strap_warms(theme, assets, &api);
    check_round_bar(theme, assets, &api, skin_px);
    check_model_bound(theme);
    keycap_page(assets, &api);

    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(skin_px[i]);
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine's submission of a declarative menu (render/native_ui_mesh.h) driven by Screen 25 of the game mod
 * (ui/mwui_screen_notice.h): the draws it hands the sink, the focus skin, a skin with no image and the refusals. */
#define _GNU_SOURCE
#include "render/native_ui_mesh.h"
#include "ui/mwui_screen_notice.h"
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static uint8_t g_pixels[8 * 1080 * 4]; /* the largest skin, the backdrop column */
static R_MaterialHandle g_material[MWUI_SKIN_COUNT];

static void register_skins(const MwuiTheme *theme) {
    for (int skin = MWUI_SKIN_PANEL; skin < MWUI_SKIN_COUNT; ++skin) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        const R_TextureHandle tex = R_RegisterTexture((uint32_t)spec->width, (uint32_t)spec->height, g_pixels);
        R_MaterialDef def = R_MaterialDefault(tex);
        def.state.depth_test = false;
        def.state.depth_write = false;
        g_material[skin] = R_RegisterMaterial(&def);
    }
}

static int g_missing_skin = MWUI_SKIN_NONE;

static R_MaterialHandle material_of(void *user, MwuiSkin skin, int *w, int *h) {
    const MwuiTheme *theme = user;
    if ((int)skin == g_missing_skin)
        return R_MATERIAL_NONE;
    *w = theme->skin[skin].width;
    *h = theme->skin[skin].height;
    return g_material[skin];
}

typedef struct {
    int draws, vertices;
    float min_x, max_x, min_y, max_y;
    int refuse_after;
} Taken;

static bool take(void *user, R_NativeDraw *draw) {
    Taken *t = user;
    t->draws++;
    t->vertices += (int)draw->vertex_count;
    for (size_t i = 0; i < draw->vertex_count; ++i) {
        const float x = (draw->vertices[i].position[0] + 1.0f) * 0.5f * draw->ref_width;
        const float y = (1.0f - draw->vertices[i].position[1]) * 0.5f * draw->ref_height;
        if (x < t->min_x) t->min_x = x;
        if (x > t->max_x) t->max_x = x;
        if (y < t->min_y) t->min_y = y;
        if (y > t->max_y) t->max_y = y;
    }
    R_NativeDrawFree(draw);
    return t->refuse_after < 0 || t->draws <= t->refuse_after;
}

static Taken fresh(void) { return (Taken){0, 0, 1e9f, -1e9f, 1e9f, -1e9f, -1}; }

static int notice_boxes(int lines, float tw, float th, MwuiBox *boxes, int cap, float *scale_out) {
    const MwuiTheme *theme = mwui_theme_shared();
    /* One scale fits the 320 by 240 design into the target whatever its shape. */
    const float scale = fminf(tw / 320.0f, th / 240.0f);
    MwuiRect view;
    const MwuiRect window = {0, 0, tw, th};
    *scale_out = scale;
    if (!mwui_screen_notice_view(lines, theme, window, scale, &view))
        return -1;
    /* The boxes point at the root node, so it outlives the call. */
    static MwuiNode root;
    root = mwui_screen_notice(lines);
    return mwui_layout(&root, theme, view, scale, boxes, cap);
}

static void notice_panel_is_one_draw(float tw, float th, const char *name) {
    char what[96];
    MwuiBox boxes[8];
    float scale;
    const MwuiTheme *theme = mwui_theme_shared();
    const int n = notice_boxes(2, tw, th, boxes, 8, &scale);
    snprintf(what, sizeof what, "%s: the notice of two lines lays out as a panel and two lines", name);
    check(n == 3, what);
    Taken t = fresh();
    int skipped = -1;
    snprintf(what, sizeof what, "%s: the notice is emitted", name);
    check(native_ui_mesh_emit(boxes, n, theme, scale, 0, tw, th, material_of, (void *)theme, take, &t, &skipped), what);
    snprintf(what, sizeof what, "%s: the panel is one draw of its nine cells with the edge strips tiled and the lines draw no skin", name);
    check(t.draws == 1 && t.vertices >= 36 && t.vertices % 4 == 0 && skipped == 0, what);
    snprintf(what, sizeof what, "%s: the panel is centred in the target", name);
    check(fabsf((t.min_x + t.max_x) * 0.5f - tw * 0.5f) < 0.5f && fabsf((t.min_y + t.max_y) * 0.5f - th * 0.5f) < 0.5f,
          what);
    snprintf(what, sizeof what, "%s: the panel stays inside the target", name);
    check(t.min_x >= -0.01f && t.max_x <= tw + 0.01f && t.min_y >= -0.01f && t.max_y <= th + 0.01f, what);
}

static void notice_tree(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    check(mwui_screen_notice(0).child_count == 1 && mwui_screen_notice(9).child_count == MWUI_NOTICE_MAX_LINES &&
              mwui_screen_notice(3).child_count == 3,
          "the notice keeps one to eight lines");
    check(mwui_screen_notice(1).id == MWUI_NOTICE_SCREEN && mwui_screen_notice(1).skin == MWUI_SKIN_PANEL,
          "the notice is Screen 25 on the panel skin");
    float w, h;
    check(mwui_measure(&(MwuiNode){.kind = MWUI_PANEL, .min_w = 156}, theme, 1.0f, &w, &h) && w >= 156.0f, "a measure holds the minimum");
    const MwuiNode root = mwui_screen_notice(2);
    check(mwui_measure(&root, theme, 1.0f, &w, &h) && w >= MWUI_NOTICE_PANEL_W && h > 2 * theme->spacing.row_h,
          "the notice measures at least the Main Menu's width and two rows");
    check(!mwui_measure(&root, theme, 0.0f, &w, &h) && !mwui_measure(NULL, theme, 1.0f, &w, &h) &&
              !mwui_measure(&root, theme, 1.0f, NULL, &h),
          "a measure refuses a scale of zero and a missing argument");
    MwuiRect view;
    check(!mwui_screen_notice_view(2, theme, (MwuiRect){0, 0, 100, 100}, 1.0f, NULL) &&
              !mwui_screen_notice_view(2, theme, (MwuiRect){0, 0, 100, 100}, 0.0f, &view),
          "a notice view refuses no output and a scale of zero");
}

static void focus_and_missing_skins(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 1}, {.kind = MWUI_BUTTON, .id = 2}};
    const MwuiNode root = {.kind = MWUI_VBOX, .children = rows, .child_count = 2};
    MwuiBox boxes[4];
    const int n = mwui_layout(&root, theme, (MwuiRect){0, 0, 200, 100}, 1.0f, boxes, 4);
    Taken t = fresh();
    int skipped = 0;
    check(n == 3 && native_ui_mesh_emit(boxes, n, theme, 1.0f, 2, 200, 100, material_of, (void *)theme, take, &t, &skipped) &&
              t.draws == 2 && skipped == 0,
          "two buttons are two draws");
    g_missing_skin = MWUI_SKIN_BUTTON_FOCUS;
    t = fresh();
    check(native_ui_mesh_emit(boxes, n, theme, 1.0f, 2, 200, 100, material_of, (void *)theme, take, &t, &skipped) &&
              t.draws == 1 && skipped == 1,
          "a focused button whose focus skin has no image is left out and counted, not drawn from the plain skin");
    g_missing_skin = MWUI_SKIN_NONE;
}

static void refusals(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[8];
    float scale;
    const int n = notice_boxes(1, 320, 240, boxes, 8, &scale);
    Taken t = fresh();
    check(!native_ui_mesh_emit(NULL, n, theme, scale, 0, 320, 240, material_of, (void *)theme, take, &t, NULL), "no boxes is a refusal");
    check(!native_ui_mesh_emit(boxes, n, NULL, scale, 0, 320, 240, material_of, (void *)theme, take, &t, NULL), "no theme is a refusal");
    check(!native_ui_mesh_emit(boxes, n, theme, scale, 0, 320, 240, NULL, (void *)theme, take, &t, NULL), "no skin source is a refusal");
    check(!native_ui_mesh_emit(boxes, n, theme, scale, 0, 320, 240, material_of, (void *)theme, NULL, &t, NULL), "no sink is a refusal");
    check(!native_ui_mesh_emit(boxes, n, theme, scale, 0, 0, 240, material_of, (void *)theme, take, &t, NULL), "a target with no width is a refusal");
    check(!native_ui_mesh_emit(boxes, -1, theme, scale, 0, 320, 240, material_of, (void *)theme, take, &t, NULL), "a negative count is a refusal");
    t = fresh();
    t.refuse_after = 0;
    check(!native_ui_mesh_emit(boxes, n, theme, scale, 0, 320, 240, material_of, (void *)theme, take, &t, NULL), "a sink that refuses a draw ends the emit");
}

/* One box of a skin over a rect of w by h pixels at scale 1: the vertices its draw takes. */
static int vertices_of(MwuiSkin skin, float w, float h, float scale) {
    static MwuiNode node;
    node = (MwuiNode){.kind = MWUI_PANEL, .skin = skin};
    const MwuiBox box = {&node, {0.0f, 0.0f, w, h}, 0, 0};
    const MwuiTheme *theme = mwui_theme_shared();
    Taken t = fresh();
    int skipped = 0;
    if (!native_ui_mesh_emit(&box, 1, theme, scale, 0, w, h, material_of, (void *)theme, take, &t, &skipped) || skipped)
        return -1;
    return t.vertices;
}

/* The hybrid skins tile: an edge strip repeats at one texel to one texel and is never stretched along its length. */
static void tiling(void) {
    /* A frame 640 by 480 at the 1080 line scale of 4.5: a texel is one pixel, a 32 texel strip is one 32 pixel tile. */
    const int small = vertices_of(MWUI_SKIN_PANEL, 40.0f, 40.0f, 4.5f);
    const int wide = vertices_of(MWUI_SKIN_PANEL, 640.0f, 480.0f, 4.5f);
    check(small == 36, "a frame no longer than its strip is its nine cells");
    check(wide == 4 * (5 + 2 * 19 + 2 * 14), "a wide frame tiles 19 strips of 32 pixels along each long edge and 14 along each short edge");
    check(vertices_of(MWUI_SKIN_BACKDROP, 1920.0f, 1080.0f, 4.5f) == 4 * 240,
          "the backdrop is 240 tiles of 8 pixels across a 1920 pixel target");
    check(vertices_of(MWUI_SKIN_SCANLINES, 1920.0f, 1080.0f, 4.5f) == 4 * 270,
          "the scanlines are 270 lines of a 4 pixel pitch down a 1080 line target");
    check(vertices_of(MWUI_SKIN_SCANLINES, 2560.0f, 1440.0f, 6.0f) == 4 * 270,
          "the scanlines keep their 270 lines at 1440 lines and run full bleed on 16:9");
    check(vertices_of(MWUI_SKIN_SOCKET, 120.0f, 36.0f, 4.5f) == 4 * (5 + 2 * 7 + 2), "a keycap socket tiles its 16 pixel strips");
}

/* The game runs with the invalid and divide by zero traps on, so a division the compiler runs ahead of its test is a
 * SIGFPE. A Video Options shaped page (a panel of tabs, choices, sliders and buttons with a socket row) is laid out and
 * emitted with the traps on at 1562 x 947, 4:3, 21:9, 32:9 and a portrait window, at the scale each of them gives and at
 * a squeezed one, and every skin is cut over boxes from a sliver to the whole window. */
static void trapped_video_page(void) {
    static const MwuiNode socket_cells[] = {{.kind = MWUI_BUTTON, .id = 40, .skin = MWUI_SKIN_SOCKET},
                                            {.kind = MWUI_BUTTON, .id = 41, .skin = MWUI_SKIN_SOCKET}};
    static const MwuiNode rows[] = {
        {.kind = MWUI_TABS, .id = 1},   {.kind = MWUI_CHOICE, .id = 2},  {.kind = MWUI_CHOICE, .id = 3},
        {.kind = MWUI_SLIDER, .id = 4}, {.kind = MWUI_SLIDER, .id = 5},  {.kind = MWUI_CHOICE, .id = 6, .disabled = 1},
        {.kind = MWUI_LABEL, .id = 0},  {.kind = MWUI_HBOX, .id = 0, MWUI_CHILDREN(socket_cells)},
        {.kind = MWUI_SPACER, .weight = 1}, {.kind = MWUI_BUTTON, .id = 7}, {.kind = MWUI_BUTTON, .id = 8},
    };
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 20002, .min_w = 200, MWUI_CHILDREN(rows)};
    static const float windows[][2] = {{1562, 947}, {1024, 768}, {2560, 1080}, {3440, 1440}, {5120, 1440}, {1080, 1920},
                                       {720, 1280}, {320, 240}, {64, 48}, {1, 1}};
    const MwuiTheme *theme = mwui_theme_shared();
    /* The test's own scales are worked out first: only the engine's arithmetic runs with the traps on. */
    float scales_of[sizeof windows / sizeof *windows][3];
    for (size_t i = 0; i < sizeof windows / sizeof *windows; ++i) {
        scales_of[i][0] = windows[i][1] / 240.0f;
        scales_of[i][1] = fminf(windows[i][0] / 320.0f, windows[i][1] / 240.0f);
        scales_of[i][2] = 0.05f;
    }
    const int saved = fegetexcept();
    feclearexcept(FE_ALL_EXCEPT);
    feenableexcept(FE_INVALID | FE_DIVBYZERO);
    int drawn = 0;
    for (size_t i = 0; i < sizeof windows / sizeof *windows; ++i) {
        const float tw = windows[i][0], th = windows[i][1];
        const float *scales = scales_of[i];
        for (int s = 0; s < 3; ++s) {
            MwuiBox boxes[32];
            const MwuiRect view = {tw * 0.1f, th * 0.1f, tw * 0.9f, th * 0.9f};
            const int n = mwui_layout(&root, theme, view, scales[s], boxes, 32);
            if (n <= 0)
                continue;
            Taken t = fresh();
            int skipped = 0;
            check(native_ui_mesh_emit(boxes, n, theme, scales[s], 1, tw, th, material_of, (void *)theme, take, &t, &skipped),
                  "a Video Options page emits under the traps at every window shape");
            drawn += t.draws;
        }
        for (int skin = MWUI_SKIN_PANEL; skin < MWUI_SKIN_COUNT; ++skin)
            for (int k = 0; k < 6; ++k) {
                static const float sliver[6] = {0.0f, 0.25f, 1.0f, 9.0f, 100.0f, 5000.0f};
                (void)vertices_of((MwuiSkin)skin, sliver[k], th * 0.5f, scales[0]);
                (void)vertices_of((MwuiSkin)skin, tw * 0.5f, sliver[k], scales[0]);
            }
    }
    check(drawn > 0, "the Video Options sweep drew");
    feclearexcept(FE_ALL_EXCEPT);
    fedisableexcept(FE_ALL_EXCEPT);
    if (saved)
        feenableexcept(saved);
}

int main(void) {
    register_skins(mwui_theme_shared());
    trapped_video_page();
    tiling();
    notice_tree();
    notice_panel_is_one_draw(320, 240, "4:3");
    notice_panel_is_one_draw(1920, 1080, "16:9");
    notice_panel_is_one_draw(2560, 1080, "21:9");
    notice_panel_is_one_draw(450, 1600, "9:32");
    focus_and_missing_skins();
    refusals();
    return failures ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Draw emission determinism: a HUD page with window clips, a menu that changes screens and a pause
 * notice are drawn through the recording renderer, frame by frame at odd render rates and surface
 * sizes. Run with a size index for the rate sweep at that size, or with no argument for the size
 * sweep and the HUD scaling helpers. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../test_menu_steps.h"
#include "../test_text.h"
#include "fixture.h"
#include "ui/hud.h"
#include "ui/steel_caps.h"
#include "ui/ui_scene.h"

/* PULSE_TICKS menu ticks are five whole focus pulses of 25.6 ticks each. */
enum { MENU_HZ = 30, TICKS = 20, PULSE_TICKS = 128, ROWS = 64 };

typedef struct Size {
    float w, h;
} Size;

static const Size k_sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
static const unsigned k_rates[] = {37, 60, 144, 984};
enum { SIZES = 4, RATES = 4 };

static char g_cap_line[64];

static const MwuiNode k_hud_nodes[] = {
    {.kind = MWUI_FILL, .alpha = 120, .cells = {0, 0, 284, 14}},
    {.kind = MWUI_FILL, .alpha = 200, .fade_down = 1, .cells = {0, 180, 284, 42}},
    {.kind = MWUI_FILL, .gold = 1, .cells = {0, 14, 284, 1}},
    {.kind = MWUI_VIEWPORT, .id = 40, .window = 1, .cells = {20, 40, 66, 80}},
    {.kind = MWUI_VIEWPORT, .id = 41, .window = 1, .cells = {180, 100, 84, 70}},
    {.kind = MWUI_IMAGE,
     .text_key = "portrait",
     .fit = MWUI_FIT_STRETCH,
     .cells = {240, 20, 30, 30}},
    {.kind = MWUI_BAR, .id = 3, .text_key = "hp", .value_key = "full", .cells = {4, 190, 130, 14}},
    {.kind = MWUI_BAR, .id = 5, .text_key = "hp", .cells = {150, 190, 130, 14}},
    {.kind = MWUI_LABEL, .text_key = "=100", .bare = 1, .cells = {4, 20, 80, 16}},
    {.kind = MWUI_CAP, .value_key = "mouse1", .cells = {130, 196, 24, 20}},
};
static const MwuiNode k_hud = {.kind = MWUI_PAGE, MWUI_CHILDREN(k_hud_nodes)};

static const MwuiNode k_column[] = {
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "back"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = "back", .disabled = 1},
};
static const MwuiNode k_cells[] = {
    {.kind = MWUI_BUTTON, .id = 11, .text_key = "=A"},
    {.kind = MWUI_BUTTON, .id = 12, .text_key = "=B"},
    {.kind = MWUI_BUTTON, .id = 13, .text_key = "=C"},
    {.kind = MWUI_BUTTON, .id = 14, .text_key = "=D"},
};
static const MwuiNode k_sides[] = {
    {.kind = MWUI_VBOX, .weight = 1, MWUI_CHILDREN(k_column)},
    {.kind = MWUI_GRID, .columns = 2, .weight = 1, MWUI_CHILDREN(k_cells)},
};
static const MwuiNode k_menu_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "title"},
    {.kind = MWUI_HBOX, MWUI_CHILDREN(k_sides)},
    {.kind = MWUI_SLIDER, .id = 3, .text_key = "title", .value_key = "full"},
    {.kind = MWUI_CHOICE, .id = 21, .text_key = "title", .value_key = "full"},
    {.kind = MWUI_TABS, .id = 22, .text_key = "title"},
    {.kind = MWUI_TEXT_ENTRY, .id = 23, .text_key = "title", .value_key = "=NAME"},
    {.kind = MWUI_CAP, .value_key = "g", .min_h = 14},
    {.kind = MWUI_LABEL, .text_key = "capline"},
};
static const MwuiNode k_menu = {
    .kind = MWUI_PANEL, .id = 100, .min_w = 280, MWUI_CHILDREN(k_menu_rows)};
static const MwuiNode k_next_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "capline"},
    {.kind = MWUI_BUTTON, .id = 51, .text_key = "back"},
    {.kind = MWUI_BUTTON, .id = 52, .text_key = "back", .plain = 1},
    {.kind = MWUI_IMAGE, .text_key = "portrait", .min_w = 40, .min_h = 40, .fit = MWUI_FIT_COVER},
    {.kind = MWUI_BUTTON, .id = 53, .text_key = "back", .caption = 1},
};
static const MwuiNode k_next = {.kind = MWUI_PANEL, .id = 110, MWUI_CHILDREN(k_next_rows)};
static const MwuiNode k_notice_rows[] = {
    {.kind = MWUI_BUTTON, .id = 61, .text_key = "back"},
    {.kind = MWUI_BUTTON, .id = 62, .text_key = "back"},
};
/* The pause pages stand on rock and never on a pane of glass, whose ink font has no white bank. */
static const MwuiNode k_notice = {.kind = MWUI_VBOX, .id = 60, MWUI_CHILDREN(k_notice_rows)};

static const char *words(void *user, const char *key) {
    (void)user;
    if (strcmp(key, "title") == 0)
        return "OPTIONS";
    if (strcmp(key, "back") == 0)
        return "GO BACK";
    if (strcmp(key, "hp") == 0)
        return "HP";
    if (strcmp(key, "full") == 0)
        return "ON";
    if (strcmp(key, "capline") == 0)
        return g_cap_line;
    return nullptr;
}

static float level(void *user, int id) {
    const int tick = *(const int *)user;
    return id == 52 ? 0.5f : (float)((tick * 7 + id) % 23) / 22.0f;
}

static int s_tick;

static UI_Scene scene_of(const MwuiNode *root, int backdrop, int focus) {
    const MwuiTheme *theme = mwui_theme_shared();
    return (UI_Scene){.root = root,
                      .theme = theme, .type = &UI_SCREEN_MENU,
                      .design_w = theme->design_w,
                      .design_h = theme->design_h,
                      .focus_id = focus,
                      .backdrop = backdrop,
                      .text = words,
                      .level = level,
                      .user = &s_tick};
}

static UI_Assets *setup(void) {
    UI_Assets *assets = fixture_assets();
    SteelCap cap;
    Test_Check(steel_cap_for_binding("return", &cap) >= 0, "enter has a cap");
    char key[STEEL_CAP_KEY_MAX];
    Test_Check(steel_cap_key(&cap, key) == 0, "the cap has a key");
    Test_Text(g_cap_line, sizeof g_cap_line, "PRESS " MWUI_CAP_MARK "%s" MWUI_CAP_MARK " TO GO",
              key);
    fixture_add_images(assets, &k_hud);
    fixture_add_images(assets, &k_menu);
    fixture_add_images(assets, &k_next);
    return assets;
}

static void emit(const UI_Assets *assets, Size size) {
    const MoTechRendererApi api = capture_api();
    capture_reset();
    det_dirty_stack();
    const int status = UI_SceneEmit(assets, &api, size.w, size.h);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "emit at %gx%g answered %s\n", (double)size.w, (double)size.h,
                      motech_status_name(status));
    Test_Check(status == MOTECH_OK, "a frame draws");
    Test_Check(g_capture.broken == 0, "every rectangle is finite");
}

/** The script of the menu ticks, the same ticks at every render rate. */
static void script(int tick) {
    const UI_Scene next = scene_of(&k_next, UI_BACKDROP_CLEAR, 51);
    const UI_Scene notice = scene_of(&k_notice, UI_BACKDROP_PAUSE, 62);
    MwuiAction action;
    DET_POISON(action);
    if (tick == 1)
        Test_Check(UI_SceneQueue(UI_LAYER_MENU, &next), "the screen change queues");
    if (tick == 9)
        Test_Check(UI_SceneSet(UI_LAYER_NOTICE, &notice), "a notice opens");
    if (tick == 14)
        Test_Check(UI_SceneDismiss(UI_LAYER_NOTICE), "the notice closes");
    if (tick == 19)
        Test_Check(UI_SceneInput(MWUI_IN_DOWN, 0, 0, &action), "the menu takes input");
}

/** Draws the whole script at one render rate. Writes the digest of every frame and of the last one.
 */
static void play(const UI_Assets *assets, Size size, unsigned hz, Hash *frames, uint64_t *last) {
    const UI_Scene hud = scene_of(&k_hud, UI_BACKDROP_ROCK, 0);
    const UI_Scene menu = scene_of(&k_menu, UI_BACKDROP_CLEAR, 11);
    UI_SceneClearAll();
    s_tick = 0;
    Test_Check(UI_SceneShow(UI_LAYER_HUD, &hud) && UI_SceneShow(UI_LAYER_MENU, &menu),
               "the scenes show");
    *frames = hash_start();
    for (unsigned frame = 0; s_tick < TICKS; ++frame) {
        const int due = (int)(frame * MENU_HZ / hz);
        while (s_tick < due && s_tick < TICKS) {
            ++s_tick;
            script(s_tick);
            int events = 0;
            UI_SceneStep(MENU_STEP, &events);
            hash_int(frames, events);
        }
        menu_lag_set((1.0 - ((double)(frame * MENU_HZ % hz) / (double)hz)) * MENU_STEP);
        emit(assets, size);
        Test_Check(g_capture.draws > 20 && g_capture.clips > 0,
                   "the frame draws through the HUD windows");
        hash_u64(frames, g_capture.hash.state);
        hash_int(frames, g_capture.draws);
    }
    menu_lag_set(0.0);
    emit(assets, size);
    *last = g_capture.hash.state;
    UI_SceneClearAll();
    /* The focus pulse counts menu ticks for the life of the process: round it off so each rate
     * starts on the same beat. */
    for (int i = TICKS; i % PULSE_TICKS != 0; ++i)
        UI_SceneStep(MENU_STEP, nullptr);
}

static void rates_run(Det *det, const void *arg) {
    const Size size = *(const Size *)arg;
    UI_Assets *assets = setup();
    for (int r = 0; r < RATES; ++r) {
        Hash frames;
        uint64_t last = 0;
        play(assets, size, k_rates[r], &frames, &last);
        det_add(det, frames);
        det_add(det, (Hash){last});
    }
    UI_AssetsFree(assets);
}

/** The draws of the HUD stay the first draws of the frame, unchanged, when the layers above are
 * added. */
static void check_z_order(const UI_Assets *assets, Size size) {
    const UI_Scene hud = scene_of(&k_hud, UI_BACKDROP_ROCK, 0);
    const UI_Scene menu = scene_of(&k_menu, UI_BACKDROP_CLEAR, 11);
    UI_SceneClearAll();
    Test_Check(UI_SceneShow(UI_LAYER_HUD, &hud), "the HUD shows");
    emit(assets, size);
    const Capture alone = g_capture;
    Test_Check(UI_SceneShow(UI_LAYER_MENU, &menu), "the menu shows over it");
    const MoTechRendererApi api = capture_api();
    capture_reset();
    g_capture.mark_at = alone.draws;
    Test_Check(UI_SceneEmit(assets, &api, size.w, size.h) == MOTECH_OK, "both layers draw");
    Test_Check(g_capture.draws > alone.draws && g_capture.mark == alone.hash.state,
               "the HUD draws first and the menu draws over it");
    UI_SceneClearAll();
}

static void hud_helpers(Hash *h, Size size) {
    for (int corners = 0; corners < 2; ++corners) {
        for (int side = 0; side < 4; ++side) {
            const float dx = (unsigned)side & 1U ? -12.0f : 12.0f,
                        dy = (unsigned)side & 2U ? -9.0f : 9.0f;
            HudCorner c;
            DET_POISON(c);
            c = hud_flash_corner(0, 0, size.w, size.h, 320, 240, dx, dy, corners);
            const float fields[] = {c.x, c.y, c.sx, c.sy, c.left, c.top, c.right, c.bottom};
            for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
                Test_Check(isfinite(fields[i]), "a HUD corner is finite");
                hash_f32(h, fields[i]);
            }
            Test_Check(c.sx > 0.0f && c.left >= 0.0f && c.right <= size.w * 1.00001f,
                       "the HUD stays on its view");
        }
    }
    float x = 0, y = 0, width = size.w, height = size.h;
    hud_centre_inset(&x, &y, &width, &height, 4.0f / 3.0f);
    hash_f32(h, x);
    hash_f32(h, y);
    hash_f32(h, width);
    hash_f32(h, height);
}

static void sizes_run(Det *det, const void *arg) {
    (void)arg;
    UI_Assets *assets = setup();
    for (int s = 0; s < SIZES; ++s) {
        const Size size = k_sizes[s];
        const UI_Scene hud = scene_of(&k_hud, UI_BACKDROP_ROCK, 0);
        const UI_Scene menu = scene_of(&k_menu, UI_BACKDROP_LIVE, 3);
        const UI_Scene notice = scene_of(&k_notice, UI_BACKDROP_PAUSE, 61);
        UI_SceneClearAll();
        Test_Check(UI_SceneShow(UI_LAYER_HUD, &hud) && UI_SceneShow(UI_LAYER_MENU, &menu) &&
                       UI_SceneShow(UI_LAYER_NOTICE, &notice),
                   "three layers show");
        emit(assets, size);
        Hash h = g_capture.hash;
        for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
            UI_SceneRow rows[ROWS];
            DET_POISON(rows);
            const int n = UI_SceneRows(layer, rows, ROWS);
            Test_Check(n >= 0, "the rows list");
            for (int i = 0; i < n; ++i) {
                hash_int(&h, rows[i].id);
                hash_f32(&h, rows[i].x0);
                hash_f32(&h, rows[i].y0);
                hash_f32(&h, rows[i].x1);
                hash_f32(&h, rows[i].y1);
            }
        }
        det_add(det, h);
        /* The order of the layers reads no size, so one surface answers for all of them. */
        if (s == 1)
            check_z_order(assets, size);
        Hash helpers = hash_start();
        hud_helpers(&helpers, size);
        det_add(det, helpers);
    }
    /* The degenerate surfaces are laid out only: tiled skins there would ask for millions of quads.
     */
    static const Size tiny[] = {{1, 1}, {20000, 1}};
    for (int s = 0; s < 2; ++s) {
        const MwuiTheme *theme = mwui_theme_shared();
        const float scale = fminf(tiny[s].w / theme->design_w, tiny[s].h / theme->design_h);
        MwuiBox boxes[ROWS];
        DET_POISON(boxes);
        const int n =
            mwui_layout(&k_menu, theme, (MwuiRect){0, 0, tiny[s].w, tiny[s].h}, scale, boxes, ROWS);
        Test_Check(n > 10, "a degenerate surface lays out");
        Hash h = hash_start();
        hash_boxes(&h, boxes, n);
        det_add(det, h);
    }
    Hash tints = hash_start();
    for (int fade = 0; fade <= 243; ++fade) {
        hash_u64(&tints, hud_damage_tint((float)fade));
        hash_u64(&tints, hud_hurt_tint(0, (float)fade));
        hash_u64(&tints, hud_hurt_tint(1, (float)fade));
    }
    for (int i = 0; i < RATES; ++i)
        hash_int(&tints, hud_frame_rate_for((int)k_rates[i], (int)((unsigned)i & 1U)));
    det_add(det, tints);
    UI_AssetsFree(assets);
}

static void check_sizes(const Det *runs) {
    det_check_distinct(runs[0].value, runs[0].count, "each surface draws and scales its own way");
}

static void check_rates(const Det *runs) {
    const Det *run = &runs[0];
    Test_Check(run->count == 2 * RATES, "a trace and a last frame for each rate");
    uint64_t traces[RATES];
    for (size_t r = 0; r < RATES; ++r) {
        traces[r] = run->value[2 * r];
        Test_Check(run->value[2 * r + 1] == run->value[1],
                   "every render rate ends on the same frame");
    }
    det_check_distinct(traces, RATES, "each render rate draws its own frames");
}

int main(int argc, char **argv) {
    static const DetCase sizes[] = {{sizes_run, nullptr}};
    static const DetCase rates[] = {{rates_run, &k_sizes[0]},
                                    {rates_run, &k_sizes[1]},
                                    {rates_run, &k_sizes[2]},
                                    {rates_run, &k_sizes[3]}};
    static const DetPart parts[] = {
        {"sizes", sizes, 1, check_sizes},        {"20000x10984", &rates[0], 1, check_rates},
        {"1337x777", &rates[1], 1, check_rates}, {"419x1999", &rates[2], 1, check_rates},
        {"640x480", &rates[3], 1, check_rates},
    };
    return det_main(argc, argv, parts, sizeof parts / sizeof parts[0]);
}

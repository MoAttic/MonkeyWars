/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_determinism.c
 * @brief The menu UI answers the same bits every time. Each scenario folds every draw command,
 * solved rectangle, text measure and focus move it sees into one digest, and runs twice.
 * Every run is a process of its own with the same set up, so it starts from the same static state,
 * and fills its stack and heap with its own byte first. A digest that differs means an answer read
 * memory nothing wrote, or depends on where the heap put something. Only fields are folded, never a
 * pointer, struct padding or the unused tail of a buffer.
 */
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL_scancode.h>

#include "../test_menu_steps.h"
#include "../../code/ui/screens/player_select.h"
#include "../test_fresh.h"
#include "../test_text.h"
#include "PORT/MENU_SEAM.H"
#include "in_test_support.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/pointer.h"
#include "sys/sys_cvars.h"
#include "test_audio_table.h"
#include "test_check.h"
#include "ui/archive_art.h"
#include "ui/binding_menu.h"
#include "ui/button_icons.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/prompt_line.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "../fake_trials.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "ui/ui_assets.h"
#include "ui/ui_console.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"
#include "ui_test_pack.h"
#include "../source_tree.h"

enum { RUNS = 2, CELL_W = 4, CELL_H = 8, IMAGES_SEEN = 512, BOXES = MWUI_HIT_MAX_BOXES };

/** The byte each run fills its free memory with. */
static const uint8_t k_poison[RUNS] = {0x00, 0xFF};

/** The surfaces every scenario draws at: one pixel, two odd shapes and a very large one. */
static const float k_sizes[][2] = {
    {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
enum { SIZES = sizeof k_sizes / sizeof k_sizes[0] };

/** What one run answers: the digest and how much went into it. */
typedef struct Result {
    uint64_t digest;
    uint32_t draws;
    uint32_t screens;
} Result;

static Result g_result;
static uint8_t g_byte;

/* ---- digest ---- */

/**
 * Folds bytes into the digest, FNV-1a.
 * @param data the bytes
 * @param size the count
 */
static void fold(const void *data, size_t size) {
    const uint8_t *p = data;
    for (; size >= sizeof(uint64_t); size -= sizeof(uint64_t), p += sizeof(uint64_t)) {
        /* Eight bytes a step: the pictures are most of what is folded. */
        uint64_t word;
        memcpy(&word, p, sizeof word);
        g_result.digest = (g_result.digest ^ word) * 0x100000001b3ULL;
        g_result.digest ^= g_result.digest >> 32u;
    }
    for (size_t i = 0; i < size; ++i)
        g_result.digest = (g_result.digest ^ p[i]) * 0x100000001b3ULL;
}

static void fold_int(long long v) {
    fold(&v, sizeof v);
}
static void fold_float(float v) {
    fold(&v, sizeof v);
}

/**
 * Folds a string up to its end mark, and a mark for a missing one.
 * @param s the string, may be nullptr
 */
static void fold_str(const char *s) {
    fold_int(s ? (long long)strlen(s) : -1);
    if (s)
        fold(s, strlen(s));
}

/* ---- poison ---- */

/** Fills the stack below the caller with the byte of the run, where the next call keeps its locals.
 */
__attribute__((noinline)) static void poison_stack(void) {
    uint8_t area[48 * 1024];
    /* No code of this program reads the fill, so it goes through a pointer the compiler cannot see
     * past. */
    static void *(*volatile fill)(void *, int, size_t) = memset;
    (void)fill(area, g_byte, sizeof area);
}

/** Makes the heap hand out blocks filled with the byte of the run. */
static void poison_heap(int run) {
    (void)mallopt(M_PERTURB, g_byte);
    /* Kept for the life of the child, so later blocks land elsewhere in each run. */
    static void *shift;
    shift = malloc(64u + (size_t)run * 4096u);
    Test_Check(shift != nullptr, "heap shift");
    for (size_t size = 16; size <= (size_t)1024 * 1024; size *= 2) {
        void *block = malloc(size);
        Test_Check(block != nullptr, "heap churn");
        memset(block, g_byte, size);
        free(block);
    }
}

/* ---- the recording renderer ---- */

static struct {
    const uint8_t *pixels;
    uint64_t hash;
} g_seen[IMAGES_SEEN];
static int g_seen_count;

/**
 * Folds an image by what it holds, never by where it is.
 * @param image the image, may be nullptr for a flat color
 */
static void fold_image(const MoTechImage *image) {
    if (!image || !image->rgba) {
        fold_int(-1);
        return;
    }
    int at = 0;
    while (at < g_seen_count && g_seen[at].pixels != image->rgba)
        ++at;
    if (at == g_seen_count) {
        Test_Check(g_seen_count < IMAGES_SEEN, "the image table holds every image");
        const uint64_t keep = g_result.digest;
        g_result.digest = 0xcbf29ce484222325ULL;
        fold(image->rgba, (size_t)image->width * image->height * 4u);
        g_seen[g_seen_count].pixels = image->rgba;
        g_seen[g_seen_count++].hash = g_result.digest;
        g_result.digest = keep;
    }
    fold_int(image->width);
    fold_int(image->height);
    fold(&g_seen[at].hash, sizeof g_seen[at].hash);
}

static void fold_rect(MoTechRect r) {
    fold_float(r.x);
    fold_float(r.y);
    fold_float(r.w);
    fold_float(r.h);
}

static void fold_color(MoTechColor c) {
    const uint8_t bytes[4] = {c.r, c.g, c.b, c.a};
    fold(bytes, sizeof bytes);
}

static int r_begin(void *s, uint32_t w, uint32_t h) {
    (void)s;
    fold_int(w);
    fold_int(h);
    return MOTECH_OK;
}
static int r_clear(void *s, MoTechColor c) {
    (void)s;
    fold_color(c);
    return MOTECH_OK;
}
static int r_viewport(void *s, MoTechViewport v) {
    (void)s;
    fold_int(v.x);
    fold_int(v.y);
    fold_int(v.width);
    fold_int(v.height);
    return MOTECH_OK;
}
static int r_camera(void *s, const MoTechCamera *c) {
    (void)s;
    fold_float(c->x);
    fold_float(c->y);
    fold_float(c->zoom);
    return MOTECH_OK;
}
static int r_quad(void *s, const MoTechQuad *q) {
    (void)s;
    ++g_result.draws;
    fold_int('q');
    fold_rect(q->dst);
    fold_rect(q->src);
    fold_color(q->color);
    fold_image(q->image);
    return MOTECH_OK;
}
static int r_slice(void *s, const MoTech9Slice *q) {
    (void)s;
    ++g_result.draws;
    fold_int('9');
    fold_rect(q->dst);
    fold_float(q->dst_border.left);
    fold_float(q->dst_border.top);
    fold_float(q->dst_border.right);
    fold_float(q->dst_border.bottom);
    fold_float(q->src_border.left);
    fold_float(q->src_border.top);
    fold_float(q->src_border.right);
    fold_float(q->src_border.bottom);
    fold_color(q->color);
    fold_image(q->image);
    return MOTECH_OK;
}
static int r_mesh(void *s, const MoTechMesh *m) {
    (void)s;
    (void)m;
    return MOTECH_ERR_INVALID;
}
static int r_end(void *s) {
    (void)s;
    return MOTECH_OK;
}
static int r_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h) {
    (void)s;
    (void)o;
    (void)c;
    (void)w;
    (void)h;
    return MOTECH_ERR_INVALID;
}
static int r_reload(void *s) {
    (void)s;
    return MOTECH_OK;
}

static const MoTechRendererApi g_api = {&g_result, r_begin, r_clear, r_viewport, r_camera, r_quad,
                                        r_slice,   r_mesh,  r_end,   r_read,     r_reload};

/* ---- assets ---- */

static uint8_t g_font_px[UI_FONT_COLUMNS * CELL_W * UI_FONT_ROWS * CELL_H * 4];
static const MoTechImage g_atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, g_font_px};
static uint8_t g_portrait_px[7 * 5 * 4];
static const MoTechImage g_portrait = {7, 5, g_portrait_px};

/**
 * Fills an uneven font record: widths 1 to 4, small baseline offsets and a letter spacing of one,
 * so no line is narrower than nothing.
 * @param metrics the record
 */
static void uneven_metrics(UI_FontMetrics *metrics) {
    memset(metrics, 0, sizeof *metrics);
    for (unsigned i = 0; i < UI_FONT_COUNT; ++i) {
        metrics->widths[i] = (int8_t)(1 + i % CELL_W);
        metrics->baselines[i] = (int8_t)(i % 3 - 1);
    }
    metrics->letter_spacing = 1;
    metrics->line_height = CELL_H;
    metrics->vertical_offset = 1;
    metrics->bank_count = UI_FONT_BANKS_MAX;
}

/**
 * Builds borrowed assets with a distinct picture for every skin, art and bank.
 * @return the assets
 */
static UI_Assets *make_assets(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static MoTechImage skins[MWUI_SKIN_COUNT];
    for (size_t i = 0; i < sizeof g_font_px; ++i)
        g_font_px[i] = (uint8_t)(i * 13u);
    for (size_t i = 0; i < sizeof g_portrait_px; ++i)
        g_portrait_px[i] = (uint8_t)(i * 29u);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
        uint8_t *px = malloc(bytes);
        Test_Check(px != nullptr, "skin pixels");
        for (size_t b = 0; b < bytes; ++b)
            px[b] = (uint8_t)(b * 7u + (size_t)i);
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px};
    }
    static uint8_t rock_px[9 * 7 * 4], inset_px[3 * 3 * 4];
    for (size_t i = 0; i < sizeof rock_px; ++i)
        rock_px[i] = (uint8_t)(i * 5u);
    for (size_t i = 0; i < sizeof inset_px; ++i)
        inset_px[i] = (uint8_t)(i * 11u);
    const MoTechImage art[UI_ART_COUNT] = {{9, 7, rock_px}, {3, 3, inset_px}};
    const MoTechImage *banks[UI_FONT_BANKS_MAX];
    for (unsigned i = 0; i < UI_FONT_BANKS_MAX; ++i)
        banks[i] = &g_atlas;
    UI_FontMetrics metrics;
    uneven_metrics(&metrics);
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");
    Test_Check(UI_AssetsAddImage(assets, "portrait", &g_portrait) == MOTECH_OK, "portrait");
    Test_Check(UI_AssetsAddImage(assets, UI_ART_ARROW_LEFT, &g_portrait) == MOTECH_OK &&
                   UI_AssetsAddImage(assets, UI_ART_ARROW_RIGHT, &g_portrait) == MOTECH_OK,
               "the arrows of a tab name");
    return assets;
}

/* A file system that answers every picture path with one small PNG of the repository, for the
 * images a screen names. */

static void *g_png;
static size_t g_png_size;

static MoTechFsKind png_kind(void *self, const char *path) {
    (void)self;
    const size_t n = strlen(path);
    return n > 4 && strcmp(path + n - 4, ".png") == 0 ? MOTECH_FS_FILE : MOTECH_FS_DIR;
}

static int png_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    if (png_kind(self, path) != MOTECH_FS_FILE || g_png_size > max)
        return MOTECH_ERR_NOT_FOUND;
    uint8_t *copy = malloc(g_png_size + 1);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    memcpy(copy, g_png, g_png_size);
    copy[g_png_size] = 0;
    *data = copy;
    *size = g_png_size;
    return MOTECH_OK;
}

static int png_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    (void)path;
    (void)data;
    (void)size;
    return MOTECH_ERR_INVALID;
}
static int png_path(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}
static int png_list(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    (void)fn;
    (void)user;
    return MOTECH_OK;
}

static MoTechFs g_png_fs = {.kind = png_kind,
                            .read = png_read,
                            .write = png_write,
                            .mkdir = png_path,
                            .list = png_list,
                            .remove_all = png_path};

/**
 * Mounts the stand in pictures.
 * @return the VFS
 */
static MoTechVfs *picture_vfs(void) {
    FILE *file = fopen(Test_SourcePath("code/assets/ui/textures/ui/buttons/cap-left.png"), "rb");
    Test_Check(file != nullptr, "the stand in picture opens");
    static uint8_t bytes[4096];
    g_png_size = fread(bytes, 1, sizeof bytes, file);
    g_png = bytes;
    Test_Check(g_png_size > 0 && g_png_size < sizeof bytes && fclose(file) == 0,
               "the stand in picture reads");
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "picture vfs");
    motech_vfs_set_fs(vfs, &g_png_fs);
    Test_Check(motech_vfs_add_layer(vfs, "pictures", "mem") == MOTECH_OK, "picture layer");
    return vfs;
}

/* ---- the synthetic trees ---- */

static const MwuiNode k_tabs_row[] = {
    {.kind = MWUI_TABS, .id = 5, .text_key = "tabs", .weight = 1.0f},
    {.kind = MWUI_SPACER, .weight = 2.0f},
    {.kind = MWUI_BUTTON,
     .id = 6,
     .text_key = "=END",
     .align = MWUI_ALIGN_RIGHT,
     .bank = 6,
     .alpha = 99},
};
static const MwuiNode k_grid_cells[] = {
    {.kind = MWUI_BUTTON, .id = 11, .text_key = "a"},
    {.kind = MWUI_BUTTON, .id = 12, .text_key = "b", .disabled = 1},
    {.kind = MWUI_BUTTON, .id = 13, .text_key = "c", .plain = 1},
    {.kind = MWUI_BUTTON, .id = 14, .text_key = "d", .caption = 1},
    {.kind = MWUI_BUTTON, .id = 15, .text_key = "e", .thin = 1, .bank = 5},
};
static const MwuiNode k_panel_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "title"},
    {.kind = MWUI_HBOX, .id = 2, MWUI_CHILDREN(k_tabs_row)},
    {.kind = MWUI_SLIDER, .id = 3, .text_key = "vol", .value_key = "val"},
    {.kind = MWUI_CHOICE,
     .id = 4,
     .text_key = "choice",
     .value_key = "=A VALUE FAR TOO LONG FOR ITS SIDE OF THE ROW"},
    {.kind = MWUI_TEXT_ENTRY, .id = 7, .text_key = "name", .value_key = "val"},
    {.kind = MWUI_BAR, .id = 8, .text_key = "vol", .value_key = "val"},
    {.kind = MWUI_GRID, .id = 9, .columns = 2, MWUI_CHILDREN(k_grid_cells)},
    {.kind = MWUI_IMAGE, .id = 16, .text_key = "portrait", .min_h = 20.0f, .pixel_aspect = 1.5f},
    {.kind = MWUI_CAP, .value_key = "enter", .min_h = 13.0f},
    {.kind = MWUI_LABEL, .text_key = "cap"},
};
static const MwuiNode k_stack[] = {
    {.kind = MWUI_PANEL, .id = 1, MWUI_CHILDREN(k_panel_rows)},
    {.kind = MWUI_FILL, .min_h = 9.0f, .alpha = 128, .fade_down = 1, .cells = {0, 0, 4, 6}},
    {.kind = MWUI_VIEWPORT, .id = 17, .window = 1, .weight = 1.0f},
};
static const MwuiNode k_tree = {.kind = MWUI_VBOX, .id = 90, MWUI_CHILDREN(k_stack)};

static const MwuiStep k_step = {.down = 22};
static const MwuiNode k_page_rows[] = {
    {.kind = MWUI_IMAGE, .text_key = "portrait", .fit = MWUI_FIT_COVER, .cells = {0, 0, 284, 40}},
    {.kind = MWUI_IMAGE,
     .text_key = "portrait",
     .fit = MWUI_FIT_STRETCH,
     .cells = {3, 41, 50, 20},
     .part = {1, 1, 4, 3}},
    {.kind = MWUI_IMAGE,
     .text_key = "portrait",
     .fit = MWUI_FIT_TILE_DOWN,
     .cells = {60, 41, 20, 77}},
    {.kind = MWUI_BUTTON,
     .id = 21,
     .text_key = "a",
     .cells = {90, 50, 80, 12},
     .bare = 1,
     .step = &k_step},
    {.kind = MWUI_BUTTON, .id = 22, .text_key = "b", .cells = {90, 70, 80, 12}, .seat = 2},
    {.kind = MWUI_LABEL,
     .id = 21,
     .text_key = "c",
     .cells = {180, 50, 40, 12},
     .bare = 1,
     .lead = 1},
    {.kind = MWUI_FILL, .gold = 1, .cells = {0, 200, 284, 1}},
};
static const MwuiNode k_page = {.kind = MWUI_PAGE, .id = 20, MWUI_CHILDREN(k_page_rows)};

static const char *words(void *user, const char *key) {
    (void)user;
    if (strcmp(key, "cap") == 0)
        return "PRESS " MWUI_CAP_MARK "cap/=ENTER" MWUI_CAP_MARK " TO go";
    if (strcmp(key, "title") == 0)
        return "Options 0123 ~!?";
    return key;
}

static float level_of(void *user, int id) {
    (void)user;
    return (float)id / 9.0f;
}

/* ---- scenarios ---- */

/** The theme table and its audit, clean and broken, into report buffers of every size. */
static void run_theme(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    fold_str(theme->name);
    fold_float(theme->design_w);
    fold_float(theme->design_h);
    for (int i = MWUI_SKIN_NONE; i < MWUI_SKIN_COUNT; ++i) {
        const MwuiSkinSpec *s = mwui_theme_skin(theme, (MwuiSkin)i);
        fold_int(s != nullptr);
        if (!s)
            continue;
        fold_str(s->pack_path);
        const int fields[] = {s->width,     s->height,       s->inset_left, s->inset_right,
                              s->inset_top, s->inset_bottom, s->tile};
        fold(fields, sizeof fields);
        fold_float(mwui_skin_texel(s));
        fold_float(theme->skin_pad[i].x);
        fold_float(theme->skin_pad[i].y);
    }
    fold(theme->color, sizeof theme->color);
    fold(&theme->spacing, sizeof theme->spacing); /* floats only, no padding */
    static MwuiTheme broken;
    broken = *theme;
    broken.design_w = 0.0f;
    broken.skin[MWUI_SKIN_FOCUS_BAR].pack_path = broken.skin[MWUI_SKIN_BUTTON].pack_path;
    broken.skin[MWUI_SKIN_CONSOLE].inset_left = 400;
    broken.color[MWUI_COLOR_TEXT] = 0;
    broken.spacing.pad = -1.0f;
    static const int capacities[] = {1, 2, 7, 64, 4096};
    for (size_t i = 0; i < sizeof capacities / sizeof capacities[0]; ++i) {
        char report[4096];
        poison_stack();
        memset(report, g_byte, sizeof report);
        fold_int(mwui_theme_audit(&broken, report, capacities[i]));
        fold_str(report);
        fold_int(mwui_theme_audit(theme, report, capacities[i]));
        fold_str(report);
    }
    fold_int(mwui_theme_audit(nullptr, nullptr, 0));
}

/**
 * Solves one tree at one view and folds its boxes, its pointer boxes, its hits and every focus
 * step.
 * @param root the tree
 * @param w the view width
 * @param h the view height
 * @param scale window pixels per design unit
 */
static void fold_layout(const MwuiNode *root, float w, float h, float scale) {
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[BOXES];
    memset(boxes, g_byte, sizeof boxes);
    float mw = 0.0f, mh = 0.0f;
    poison_stack();
    fold_int(mwui_measure(root, theme, scale, &mw, &mh));
    fold_float(mw);
    fold_float(mh);
    poison_stack();
    const int n = mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, w, h}, scale, boxes, BOXES);
    fold_int(n);
    Test_Check(n > 0, "the tree solves");
    for (int i = 0; i < n; ++i) {
        fold_int(boxes[i].node->kind);
        fold_int(boxes[i].node->id);
        fold_int(boxes[i].depth);
        fold_int(boxes[i].focusable);
        fold_int(mwui_node_skin(boxes[i].node));
        fold_float(boxes[i].rect.x0);
        fold_float(boxes[i].rect.y0);
        fold_float(boxes[i].rect.x1);
        fold_float(boxes[i].rect.y1);
        fold_float(mwui_slider_track(theme, scale, boxes[i].rect.x1 - boxes[i].rect.x0));
        fold_float(mwui_panel_cross(boxes[i].node, theme, scale, boxes[i].rect.x1, w));
    }
    MoTechPointerBox pointer[BOXES];
    memset(pointer, g_byte, sizeof pointer);
    poison_stack();
    const int pn = mwui_pointer_boxes(boxes, n, theme, scale, pointer, BOXES);
    fold_int(pn);
    for (int i = 0; i < pn; ++i) {
        fold_int(pointer[i].id);
        fold_int(pointer[i].kind);
        fold_float(pointer[i].rect.x);
        fold_float(pointer[i].rect.y);
        fold_float(pointer[i].rect.w);
        fold_float(pointer[i].rect.h);
        fold_float(pointer[i].track.x);
        fold_float(pointer[i].track.w);
    }
    for (int gy = 0; gy <= 8; ++gy)
        for (int gx = 0; gx <= 8; ++gx) {
            poison_stack();
            fold_int(mwui_hit(boxes, n, w * (float)gx / 8.0f, h * (float)gy / 8.0f));
        }
    fold_int(mwui_focus_first(boxes, n));
    for (int current = 0; current <= 23; ++current)
        for (int dir = MWUI_DIR_UP; dir <= MWUI_DIR_RIGHT; ++dir)
            fold_int(mwui_focus_step(boxes, n, current, (MwuiDir)dir));
    MwuiNav nav;
    memset(&nav, 0, sizeof nav);
    mwui_nav_init(&nav, boxes, n);
    static const MwuiInput inputs[] = {MWUI_IN_DOWN,   MWUI_IN_DOWN, MWUI_IN_RIGHT,
                                       MWUI_IN_LEFT,   MWUI_IN_DOWN, MWUI_IN_UP,
                                       MWUI_IN_ACCEPT, MWUI_IN_BACK, MWUI_IN_OPTIONS};
    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
        poison_stack();
        const MwuiAction a = mwui_nav_input(&nav, boxes, n, inputs[i], w * 0.5f, h * 0.5f);
        fold_int(a.kind);
        fold_int(a.id);
        fold_int(a.delta);
        fold_float(a.level);
        fold_int(a.seat);
        fold_int(nav.focus);
        fold_int(mwui_nav_take_events(&nav));
    }
}

/** Both synthetic trees at every surface and three scales, the odd scales included. */
static void run_layout(void) {
    uint64_t seen[SIZES];
    for (size_t s = 0; s < SIZES; ++s) {
        const float w = k_sizes[s][0], h = k_sizes[s][1];
        const float fit = w / 426.0f < h / 240.0f ? w / 426.0f : h / 240.0f;
        const float scales[] = {fit, fit * 0.37f, fit * 1.73f};
        for (size_t i = 0; i < 3; ++i) {
            fold_layout(&k_tree, w, h, scales[i]);
            fold_layout(&k_page, w, h, scales[i]);
        }
        const MwuiRect cell =
            mwui_page_box((MwuiRect){0.3f, 0.7f, w, h}, (MwuiCells){13.0f, 17.0f, 101.0f, 7.0f});
        fold_float(cell.x0);
        fold_float(cell.y0);
        fold_float(cell.x1);
        fold_float(cell.y1);
        seen[s] = g_result.digest;
        Test_Check(s == 0 || seen[s] != seen[s - 1], "another surface gives another digest");
    }
}

/** Metrics decoding, font binding, measures, layouts and the emitted glyphs, clipped lines
 * included. */
static void run_text(void) {
    uint8_t bytes[UI_FONT_METRICS_BYTES];
    UI_FontMetrics want;
    uneven_metrics(&want);
    memcpy(bytes, want.widths, UI_FONT_COUNT);
    memcpy(bytes + UI_FONT_COUNT, want.baselines, UI_FONT_COUNT);
    const int16_t tail[4] = {want.letter_spacing, want.line_height, want.vertical_offset,
                             want.bank_count};
    for (int i = 0; i < 4; ++i) {
        bytes[UI_FONT_COUNT * 2 + i * 2] = (uint8_t)tail[i];
        bytes[UI_FONT_COUNT * 2 + i * 2 + 1] = (uint8_t)((uint16_t)tail[i] >> 8u);
    }
    UI_FontMetrics m;
    memset(&m, g_byte, sizeof m);
    poison_stack();
    fold_int(UI_FontMetricsDecode(bytes, sizeof bytes, &m));
    fold(m.widths, sizeof m.widths);
    fold(m.baselines, sizeof m.baselines);
    fold_int(m.letter_spacing);
    fold_int(m.line_height);
    fold_int(m.vertical_offset);
    fold_int(m.bank_count);
    fold_int(UI_FontMetricsDecode(bytes, sizeof bytes - 1, &m));
    enum { PITCH_W = CELL_W + 2 * UI_FONT_GUTTER, PITCH_H = CELL_H + 2 * UI_FONT_GUTTER };
    static uint8_t pixels[UI_FONT_COLUMNS * PITCH_W * UI_FONT_ROWS * PITCH_H * 4];
    static const MoTechImage atlas = {UI_FONT_COLUMNS * PITCH_W, UI_FONT_ROWS * PITCH_H, pixels};
    const MoTechImage *banks[UI_FONT_BANKS_MAX];
    for (unsigned i = 0; i < UI_FONT_BANKS_MAX; ++i)
        banks[i] = &atlas;
    UI_Font font;
    memset(&font, g_byte, sizeof font);
    Test_Check(UI_FontInit(&font, banks, &m) == MOTECH_OK, "font binds");
    fold_int(font.cell_w);
    fold_int(font.cell_h);
    static char longline[600];
    for (size_t i = 0; i + 1 < sizeof longline; ++i)
        longline[i] = (char)(32 + i % 96);
    const char *const lines[] = {"A",         "Attack 123",          "",      "lower and UPPER",
                                 "tab\there", "\xC3\xA9 high bytes", longline};
    static const float heights[] = {0.25f, 1.0f, 7.3f, 777.0f, 10984.0f};
    for (size_t l = 0; l < sizeof lines / sizeof lines[0]; ++l) {
        for (size_t h = 0; h < sizeof heights / sizeof heights[0]; ++h) {
            poison_stack();
            fold_float(UI_TextMeasure(&font, lines[l], heights[h]));
        }
        for (size_t s = 0; s < SIZES; ++s) {
            const float w = k_sizes[s][0];
            const float bh = k_sizes[s][1] / 13.0f;
            for (int align = UI_TEXT_LEFT; align <= UI_TEXT_RIGHT; ++align) {
                const UI_TextBox box = {0.4f, 0.6f, 0.4f + w, 0.6f + bh};
                float left = 0, scale = 0, glyph_h = 0, top = 0;
                poison_stack();
                const int status = UI_TextLayout(&font, lines[l], box, (UI_TextAlign)align, &left,
                                                 &scale, &glyph_h, &top);
                fold_int(status);
                fold_float(left);
                fold_float(scale);
                fold_float(glyph_h);
                fold_float(top);
                const MoTechColor color = {1, 2, 3, 4};
                poison_stack();
                fold_int(UI_TextEmit(&font, &g_api, lines[l], box, (UI_TextAlign)align, color));
                poison_stack();
                fold_int(UI_TextEmitStyle(&font, &g_api, lines[l], box, (UI_TextAlign)align,
                                          UI_FONT_STYLE_THIN_GOLD, color));
                for (int keep_tail = 0; keep_tail < 2; ++keep_tail) {
                    poison_stack();
                    fold_int(UI_TextEmitClipped(&font, &g_api, lines[l], box, (UI_TextAlign)align,
                                                color, keep_tail != 0));
                }
            }
        }
    }
}

/** The console drawer closed, open and with a long log and input line, at every surface. */
static void run_console(void) {
    UI_Assets *assets = make_assets();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    for (int step = 0; step < 4; ++step) {
        if (step == 1)
            motech_console_set_open(console, true);
        if (step == 2) {
            for (int i = 0; i < 40; ++i) {
                char line[64];
                Test_Text(line, sizeof line, "log line %d of the Console", i * 37);
                motech_console_print(console, line);
            }
            motech_console_input_text(console, "bind k \"+attack\"");
        }
        if (step == 3)
            for (int i = 0; i < 12; ++i)
                motech_console_input_text(console, "a very long typed line ");
        fold_str(motech_console_input_line(console));
        for (size_t s = 0; s < SIZES; ++s) {
            poison_stack();
            const int status =
                UI_ConsoleEmit(assets, &g_api, console, k_sizes[s][0], k_sizes[s][1], 240.0f);
            Test_Check(status == MOTECH_OK, "the console draws");
            fold_int(status);
        }
    }
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_AssetsFree(assets);
}

/** Folds the focus, the rows and the lifecycle of every layer. */
static void fold_scene_state(void) {
    fold_int(UI_SceneTopLayer());
    fold_int(UI_SceneActive());
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
        fold_int(UI_SceneHeld(layer));
        fold_int(UI_SceneSettled(layer));
        fold_int(UI_SceneFocus(layer));
        UI_SceneRow rows[BOXES];
        memset(rows, g_byte, sizeof rows);
        poison_stack();
        const int n = UI_SceneRows(layer, rows, BOXES);
        fold_int(n);
        for (int i = 0; i < n; ++i) {
            fold_int(rows[i].id);
            fold_int(rows[i].kind);
            fold_int(rows[i].focusable);
            fold_float(rows[i].x0);
            fold_float(rows[i].y0);
            fold_float(rows[i].x1);
            fold_float(rows[i].y1);
        }
    }
}

/**
 * Builds a scene over a synthetic tree.
 * @param root the tree
 * @param backdrop the backdrop
 * @return the scene
 */
static UI_Scene scene_of(const MwuiNode *root, int backdrop) {
    const MwuiTheme *theme = mwui_theme_shared();
    return (UI_Scene){.root = root,
                      .theme = theme, .type = &UI_SCREEN_MENU,
                      .design_w = theme->design_w,
                      .design_h = theme->design_h,
                      .focus_id = root == &k_page ? 21 : 3,
                      .backdrop = backdrop,
                      .text = words,
                      .level = level_of};
}

/**
 * Draws the scenes at one surface.
 * @param assets the assets
 * @param size the surface index
 */
static void fold_emit(const UI_Assets *assets, size_t size) {
    poison_stack();
    fold_int(UI_SceneEmit(assets, &g_api, k_sizes[size][0], k_sizes[size][1]));
}

/** Every backdrop, both trees, input, pointer, tracks and a queued screen change. The backdrops share
 * the surfaces out between them, two each, so both trees meet every surface.
 */
static void run_scene(void) {
    ui_test_pack_load();
    UI_Assets *assets = make_assets();
    Test_Check(UI_AssetsPrepare(assets, nullptr, &k_tree) == MOTECH_OK,
               "the tree's pictures are held");
    uint64_t serial = 0;
    for (int backdrop = 0; backdrop < UI_BACKDROP_COUNT; ++backdrop) {
        const UI_Scene scene = scene_of(backdrop % 2 ? &k_page : &k_tree, backdrop);
        UI_SceneClearAll();
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the scene sets");
        for (int tick = 0; tick <= STEPS_IN; ++tick) {
            int events = -1;
            UI_SceneStep(MENU_STEP, &events);
            fold_int(events);
            if (tick % 3 == 0)
                fold_emit(assets, 1);
        }
        for (size_t n = 0; n < 2; ++n) {
            const size_t s = ((size_t)backdrop + n) % SIZES;
            UI_SceneSetWorld((s & 1u) != 0);
            fold_emit(assets, s);
            fold_scene_state();
            float x0 = 0.0f, x1 = 0.0f;
            fold_int(UI_SceneTrack(3, &x0, &x1));
            fold_float(x0);
            fold_float(x1);
            static const MwuiInput inputs[] = {MWUI_IN_DOWN, MWUI_IN_RIGHT, MWUI_IN_DOWN,
                                               MWUI_IN_UP, MWUI_IN_ACCEPT};
            for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
                MwuiAction a;
                poison_stack();
                fold_int(UI_SceneInputAt(inputs[i], 0.4f, 0.45f, &a));
                fold_int(a.kind);
                fold_int(a.id);
                fold_int(a.delta);
                poison_stack();
                int raised = 0;
                fold_int(UI_SceneSeatInput(inputs[i], (int)(i % 2), a.id, &a, &raised));
                fold_int(a.kind);
                fold_int(a.id);
                fold_int(a.seat);
            }
            static const MoTechPointerEventKind kinds[] = {
                MOTECH_POINTER_MOVE, MOTECH_POINTER_PRESS, MOTECH_POINTER_RELEASE,
                MOTECH_POINTER_BACK};
            for (int k = 0; k < 12; ++k) {
                const float ww = 419.0f, wh = 1999.0f;
                const MoTechPointerEvent event = {
                    .serial = ++serial,
                    .kind = kinds[k % 4],
                    .button = kinds[k % 4] == MOTECH_POINTER_BACK ? MOTECH_POINTER_SECONDARY
                                                                  : MOTECH_POINTER_PRIMARY,
                    .point = {ww * (float)(k % 5) / 5.0f,
                              wh * (3.0f + (float)(k - k % 4) * 0.25f) / 8.0f}};
                MwuiAction a;
                poison_stack();
                fold_int(UI_ScenePointer(&event, ww, wh, &a));
                fold_int(a.kind);
                fold_int(a.id);
                fold_int(a.delta);
                fold_float(a.level);
                fold_int(UI_SceneHitAt((float)(k % 5) / 5.0f, (float)k / 12.0f));
            }
        }
        const UI_Scene next =
            scene_of(backdrop % 2 ? &k_tree : &k_page, (backdrop + 1) % UI_BACKDROP_COUNT);
        Test_Check(UI_SceneQueue(UI_LAYER_MENU, &next), "a change queues");
        Test_Check(UI_SceneShow(UI_LAYER_NOTICE, &scene), "a notice stands");
        for (int tick = 0; tick < 2 * STEPS_IN + 6; ++tick) {
            int events = -1;
            UI_SceneStep(MENU_STEP, &events);
            fold_int(events);
            if (tick % 3 == 0)
                fold_emit(assets, 2);
        }
        fold_scene_state();
        fold_int(UI_SceneDismiss(UI_LAYER_MENU));
    }
    UI_SceneClearAll();
    UI_AssetsFree(assets);
}

/** A host that renders at odd rates over the 30 a second menu tick, each frame drawn at its own
 * phase. */
static void run_rates(void) {
    static const unsigned rates[] = {1, 37, 60, 984};
    ui_test_pack_load();
    UI_Assets *assets = make_assets();
    Test_Check(UI_AssetsPrepare(assets, nullptr, &k_tree) == MOTECH_OK,
               "the tree's pictures are held");
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const unsigned hz = rates[r];
        const UI_Scene scene = scene_of(&k_tree, UI_BACKDROP_ROCK);
        UI_SceneClearAll();
        Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "the scene sets");
        const unsigned frames = hz < 60u ? 40u : 300u;
        unsigned owed = 0;
        for (unsigned frame = 0; frame < frames; ++frame) {
            for (owed += 30u; owed >= hz; owed -= hz) {
                int events = -1;
                UI_SceneStep(MENU_STEP, &events);
                fold_int(events);
            }
            menu_lag_set((1.0 - ((double)owed / (double)hz)) * MENU_STEP);
            if (frame == frames / 2u)
                (void)UI_SceneDismiss(UI_LAYER_MENU);
            poison_stack();
            fold_int(UI_SceneEmit(assets, &g_api, 1337.0f, 777.0f));
        }
    }
    menu_lag_set(0.0);
    UI_SceneClearAll();
    UI_AssetsFree(assets);
}

/**
 * Folds one cap: its name, size, key, the round trip through the key, its node and its picture at
 * three scales.
 * @param status what the lookup answered
 * @param cap the cap
 */
static void fold_cap(int status, const SteelCap *cap) {
    fold_int(status);
    if (status < 0)
        return;
    fold_str(cap->icon);
    fold_str(cap->code);
    int w = -1, h = -1;
    poison_stack();
    steel_cap_size(cap, &w, &h);
    fold_int(w);
    fold_int(h);
    fold_int(steel_cap_inline_trail_gap(cap, -1));
    fold_int(steel_cap_inline_trail_gap(cap, 2));
    char key[STEEL_CAP_KEY_MAX];
    memset(key, g_byte, sizeof key);
    fold_int(steel_cap_key(cap, key));
    fold_str(key);
    SteelCap back;
    memset(&back, g_byte, sizeof back);
    const int read = steel_cap_from_key(key, &back);
    fold_int(read);
    if (read == 0) {
        fold_str(back.icon);
        fold_str(back.code);
    }
    MwuiNode node;
    char node_key[STEEL_CAP_KEY_MAX];
    memset(&node, g_byte, sizeof node);
    Test_Check(steel_cap_node(cap, &node, node_key) == 0, "a cap node");
    fold_int(node.kind);
    fold_str(node.text_key);
    fold_float(node.min_w);
    fold_float(node.min_h);
    static uint8_t picture[STEEL_CAP_MAX_W * 3 * STEEL_CAP_H * 3 * 4];
    for (int scale = 1; scale <= 3; ++scale) {
        /* Clear pixels stay untouched by contract, so the ground under them is the same every run.
         */
        memset(picture, 0x11, sizeof picture);
        poison_stack();
        steel_cap_render(cap, picture, STEEL_CAP_MAX_W * 3, scale);
        fold(picture, sizeof picture);
    }
}

/** The pack loaded afresh, then every key name, pad input, mouse button, prompt and binding key,
 * and the emitter. */
static void run_steel(void) {
    ui_test_pack_load();
    const SteelPack *pack = SteelPack_Current();
    Test_Check(pack != nullptr, "the pack loads");
    fold_int(pack->icon_count);
    for (int i = 0; i < pack->icon_count; ++i) {
        fold_str(pack->icons[i].name);
        const int rect[] = {pack->icons[i].x, pack->icons[i].y, pack->icons[i].w, pack->icons[i].h};
        fold(rect, sizeof rect);
    }
    fold_int(pack->glyph_count);
    for (int i = 0; i < pack->glyph_count; ++i) {
        fold_int((long long)pack->glyphs[i].ch);
        fold_int(pack->glyphs[i].x);
        fold_int(pack->glyphs[i].w);
    }
    for (int i = 0; i < STEEL_STYLE_COUNT; ++i) {
        const SteelSlices *s = &pack->slices[i];
        const int measures[] = {s->left_w, s->mid_w, s->right_w, s->pad, s->least_w};
        fold(measures, sizeof measures);
        fold(s->mid, (size_t)s->mid_w * STEEL_CAP_H * 4u);
    }
    fold(pack->atlas, (size_t)pack->atlas_w * (size_t)pack->atlas_h * 4u);
    fold(pack->font, (size_t)pack->font_w * STEEL_CAP_H * 4u);

    SteelCap cap;
    static const char *const names[] = {"a",         "enter",
                                        "space",     "escape",
                                        "f5",        "mouse1",
                                        "mouse2",    "mouse3",
                                        "mouse5",    "mouse9",
                                        "semicolon", "kp_enter",
                                        "",          "a_name_far_too_long_for_any_icon_of_the_pack",
                                        "\xC3\xA9"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        memset(&cap, g_byte, sizeof cap);
        poison_stack();
        fold_cap(steel_cap_for_key_name(names[i], &cap), &cap);
    }
    for (int button = -1; button <= 9; ++button) {
        memset(&cap, g_byte, sizeof cap);
        fold_cap(steel_cap_for_mouse_button(button, &cap), &cap);
    }
    for (int family = 0; family <= INPUT_FAMILY_COUNT; ++family) {
        for (int button = 0; button <= 22; ++button) {
            memset(&cap, g_byte, sizeof cap);
            poison_stack();
            fold_cap(steel_cap_for_pad_button((InputFamily)family, button, &cap), &cap);
        }
        for (int axis = 0; axis <= 7; ++axis)
            for (int dir = -1; dir <= 1; dir += 2) {
                memset(&cap, g_byte, sizeof cap);
                poison_stack();
                fold_cap(steel_cap_for_pad_axis((InputFamily)family, axis, dir, &cap), &cap);
            }
    }
    for (int family = 0; family < INPUT_FAMILY_COUNT; ++family)
        for (int glyph = 0; glyph < PROMPT_COUNT; ++glyph) {
            memset(&cap, g_byte, sizeof cap);
            steel_cap_for_prompt((InputFamily)family, (PromptGlyph)glyph, &cap);
            fold_cap(0, &cap);
            PromptNoun noun = PROMPT_NOUN_BUTTON;
            memset(&cap, g_byte, sizeof cap);
            const int shown = steel_cap_for_player(1, (InputFamily)family, (PromptGlyph)glyph,
                                                   IN_Config(), &cap, &noun);
            fold_int(shown);
            fold_str(cap.icon);
            fold_str(cap.code);
            fold_int(noun);
        }
    static const char *const binds[] = {"pad0",          "pad9",  "pad14",  "pad15", "pad16",
                                        "pad19",         "pad23", "pad24",  "pad25", "pad26",
                                        "pad4294967299", "padx",  "mouse2", "tab",   ""};
    for (size_t i = 0; i < sizeof binds / sizeof binds[0]; ++i) {
        memset(&cap, g_byte, sizeof cap);
        poison_stack();
        fold_cap(steel_cap_for_binding(binds[i], &cap), &cap);
    }
    static const char *const texts[] = {"", "ab", "toolongcode", "a\x01z"};
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; ++i) {
        memset(&cap, g_byte, sizeof cap);
        steel_cap_blank(texts[i], &cap);
        fold_cap(0, &cap);
    }
    static const char *const emitted[] = {"enter", "a", "mouse1", "pad3", "f12", "wxyz"};
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < sizeof emitted / sizeof emitted[0]; ++i) {
            Test_Check(steel_cap_for_binding(emitted[i], &cap) >= 0, "the cap resolves");
            for (size_t s = 0; s < SIZES; ++s) {
                poison_stack();
                const int status = steel_cap_emit(
                    &cap, &g_api,
                    (MoTechRect){0.3f, 0.7f, k_sizes[s][0] / 7.0f, k_sizes[s][1] / 11.0f},
                    (MoTechColor){255, 254, 253, 252});
                Test_Check(status == MOTECH_OK, "the cap draws");
                fold_int(status);
            }
        }
}

/** Folds the prompt lines, at full room and too little. */
static void fold_prompts(void) {
    static const size_t capacities[] = {1, 9, 24, PROMPT_LINE_BYTES};
    for (size_t i = 0; i < sizeof capacities / sizeof capacities[0]; ++i) {
        char line[PROMPT_LINE_BYTES];
        memset(line, g_byte, sizeof line);
        poison_stack();
        fold_int(prompt_confirm_cap(line, capacities[i]));
        fold_str(line);
        memset(line, g_byte, sizeof line);
        poison_stack();
        fold_int(prompt_strap("OPTIONS", line, capacities[i]));
        fold_str(line);
    }
}

/** Folds every bound key of every target, with its label at several lengths and its cap node, and
 * every tuning row. */
static void fold_bindings(void) {
    for (int player = -1; player <= IN_PLAYERS; ++player)
        for (int target = 0; target <= IN_ACT_GAME_COUNT + IN_MENU_COUNT; ++target) {
            const bool menu = target >= IN_ACT_GAME_COUNT;
            if (menu && player != 0)
                continue;
            const char *keys[8];
            memset((void *)keys, g_byte, sizeof keys);
            poison_stack();
            const size_t n = menu ? UI_BindingMenuKeys(target - IN_ACT_GAME_COUNT, keys, 8)
                                  : UI_BindingKeys(player, target, keys, 8);
            fold_int((long long)n);
            for (size_t i = 0; i < n; ++i) {
                fold_str(keys[i]);
                static const size_t capacities[] = {1, 2, 8, UI_BINDING_LABEL};
                for (size_t c = 0; c < sizeof capacities / sizeof capacities[0]; ++c) {
                    char label[UI_BINDING_LABEL];
                    memset(label, g_byte, sizeof label);
                    UI_BindingLabel(keys[i], label, capacities[c]);
                    fold_str(label);
                }
                MwuiNode node;
                memset(&node, g_byte, sizeof node);
                fold_int(UI_BindingCapNode(keys[i], &node));
                fold_int(node.kind);
                fold_str(node.value_key);
                fold_float(node.min_h);
            }
        }
    for (int player = 0; player < IN_PLAYERS; ++player)
        for (int row = 0; row < IN_TUNE_COUNT; ++row) {
            poison_stack();
            fold_int(UI_BindingTuneGet(player, row));
        }
}

/** Factory binds, unbinding, capture, refusals, tuning and the prompt lines of every family. */
static void run_binding(void) {
    ui_test_pack_load();
    fold_int(UI_BindingReset());
    fold_bindings();
    fold_prompts();
    static const char *const labels[] = {
        "pad0",  "pad12",     "pad25",
        "pad26", "pad",       "mouse1",
        "mouse", "leftshift", "a_key_name_longer_than_the_label_of_a_binding_row"};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        char label[UI_BINDING_LABEL];
        memset(label, g_byte, sizeof label);
        poison_stack();
        UI_BindingLabel(labels[i], label, sizeof label);
        fold_str(label);
    }
    fold_int(UI_BindingCapture(-1, IN_ACT_A, nullptr));
    fold_int(UI_BindingCapture(0, IN_ACT_GAME_COUNT, nullptr));
    fold_int(UI_BindingCaptureMenu(IN_MENU_COUNT, nullptr));
    Test_Check(UI_BindingCapture(0, IN_ACT_A, nullptr), "the capture starts");
    fold_int(UI_BindingCapture(0, IN_ACT_B, nullptr));
    fold_int(UI_BindingPoll());
    InTest_Key(SDL_SCANCODE_K, true);
    (void)InTest_Frame();
    poison_stack();
    const int caught = UI_BindingPoll();
    Test_Check(caught == 1, "the pressed key is bound");
    InTest_Key(SDL_SCANCODE_K, false);
    (void)InTest_Frame();
    Test_Check(UI_BindingCaptureMenu(IN_MENU_CONFIRM, "enter"), "the menu capture starts");
    InTest_Key(SDL_SCANCODE_J, true);
    (void)InTest_Frame();
    fold_int(UI_BindingPoll());
    InTest_Key(SDL_SCANCODE_J, false);
    (void)InTest_Frame();
    Test_Check(UI_BindingCapture(1, IN_ACT_B, nullptr), "a capture to cancel starts");
    UI_BindingCancel();
    fold_int(UI_BindingPoll());
    fold_bindings();
    fold_prompts();
    fold_int(UI_BindingUnbind("k"));
    fold_int(UI_BindingUnbind("not a key"));
    fold_str(UI_BindingError());
    fold_int(UI_BindingTuneSet(0, -1, 0));
    fold_str(UI_BindingError());
    fold_int(UI_BindingTuneSet(0, IN_TUNE_LOOK_SENSITIVITY, 1000000000));
    fold_str(UI_BindingError());
    for (int row = 0; row < IN_TUNE_COUNT; ++row) {
        int low = 0, high = 0;
        if (IN_TuneRange(row, &low, &high)) {
            poison_stack();
            fold_int(UI_BindingTuneSet(row % IN_PLAYERS, row, high));
            fold_str(UI_BindingError());
        }
    }
    fold_bindings();
    for (int family = INPUT_FAMILY_XBOX; family < INPUT_FAMILY_COUNT; ++family) {
        fold_int(IN_SeatFamilySet(0, (MoTechPromptFamily)family));
        fold_prompts();
    }
    IN_SeatUnbind(0);
    fold_int(UI_BindingReset());
    fold_bindings();
    size_t size = 0;
    const uint8_t *saved = InTest_File("config.cfg", &size);
    fold_int((long long)size);
    if (saved)
        fold(saved, size);
}

static int play_nothing(uint32_t cue) {
    fold_int(cue);
    return MOTECH_OK;
}

/** Ticks the registry well past the longest lifecycle. */
static void settle(void) {
    for (int tick = 0; tick < 24; ++tick) {
        poison_stack();
        fold_int(UI_ScreenStep(MENU_STEP, play_nothing));
    }
}

/** Every registered screen: opened, settled, drawn at two surfaces in turn, steered by every
 * direction and closed. */
static void run_screens(void) {
    ui_test_pack_load();
    UI_Assets *assets = make_assets();
    MoTechVfs *vfs = picture_vfs();
    Test_Check(UI_ScreenBind(assets, vfs) == MOTECH_OK, "the screens bind their pictures");
    Test_Check(PlayerSelect_Begin(4) == MOTECH_OK, "four players pick");
    size_t turn = 0;
    for (int owner = -1; owner <= 20046; owner = owner == 40 ? 20000 : owner + 1) {
        UI_ScreenReset();
        poison_stack();
        const int status = UI_ScreenOpen(owner);
        if (status == MOTECH_ERR_NOT_FOUND)
            continue;
        fold_int(owner);
        fold_int(status);
        if (status != MOTECH_OK)
            continue;
        ++g_result.screens;
        settle();
        for (size_t k = 0; k < 2; ++k, ++turn) {
            const size_t size = turn % SIZES;
            poison_stack();
            const int drawn = UI_SceneEmit(assets, &g_api, k_sizes[size][0], k_sizes[size][1]);
            /* One pixel holds no line of text, which the layout refuses by name. Every other
             * surface draws. */
            if (size != 0 && drawn != MOTECH_OK)
                (void)fprintf(stderr, "screen %d surface %zu: emit %d\n", owner, size, drawn);
            Test_Check(size == 0 || drawn == MOTECH_OK, "a screen draws");
            fold_int(drawn);
            fold_scene_state();
            static const MwuiInput inputs[] = {MWUI_IN_DOWN, MWUI_IN_RIGHT, MWUI_IN_DOWN,
                                               MWUI_IN_LEFT, MWUI_IN_UP};
            for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; ++i) {
                poison_stack();
                fold_int(UI_ScreenInput(inputs[i], (int)k, 0.5f, 0.5f));
                for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
                    fold_int(UI_ScreenTop(layer));
                    fold_int(UI_SceneFocus(layer));
                }
            }
        }
    }
    UI_ScreenReset();
    Test_Check(UI_ScreenBind(nullptr, nullptr) == MOTECH_OK, "the screens unbind");
    motech_vfs_destroy(vfs);
    UI_AssetsFree(assets);
}

/* ---- the game side of the menu seam ---- */

int G_MenuAction(int owner, const MwuiAction *action) {
    fold_int(owner);
    fold_int(action->kind);
    fold_int(action->id);
    fold_int(action->delta);
    return MOTECH_OK;
}

/** No level is loaded, so the page has the arenas of the cartridge with no names. */
int Setup_Prepare(void) {
    MatchState *match = Match_StateGet();
    if (match->mode_count == 0) {
        match->mode = (MatchMode){.type = 2, .title = "mode_blood_lust", .goal = "mode_blood_lust"};
        match->mode_count = 7;
        match->arenas = 36;
    }
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    fold_int(owner);
}

void G_MenuClosed(int owner) {
    fold_int(owner);
}

void G_ResultsSnapshot(ResultsView *view) {
    memset(view, 0, sizeof *view);
    view->seats = 1;
    view->goal = RESULTS_GOAL_DEATHMATCH;
    view->seat[0].portrait = RESULTS_PORTRAIT_FIRST;
    view->seat[0].team = RESULTS_TEAM_NONE;
    view->rows = 2;
    view->row[0] = RESULTS_ROW_CONTINUE;
    view->row[1] = RESULTS_ROW_QUIT;
    Test_Text(view->seat[0].name, sizeof view->seat[0].name, "PLAYER 1");
    Test_Text(view->level, sizeof view->level, "LEVEL");
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    (void)owner;
    memset(state, 0, sizeof *state);
    state->open[0] = true;
    state->seat[0] = (UI_SelectSeat){.seated = true, .choosing = true, .costumes = 1};
    state->loadout[0] = (UI_SelectLoadout){.seated = true, .choosing = true};
}

int G_TrialsCatalog(TrialsCatalog *catalog) {
    memset(catalog, 0, sizeof *catalog);
    for (int i = 0; i < TRIALS_LEVEL_COUNT; ++i)
        catalog->stage[i] = TRIAL_STAGE_PENDING;
    catalog->fighters = 1;
    return MOTECH_OK;
}

const char *G_TrialsGoal(void) {
    return "ACQUIRE 5 FRAGS";
}

const char *G_TrialsMode(void) {
    return "BLOODLUST";
}

const char *G_TrialsHeading(void) {
    return "TRIAL OF";
}

const char *G_TrialsName(void) {
    return "LEVEL";
}

static int no_cheat(int index) {
    (void)index;
    return 0;
}
static void no_cheat_set(int index, int on) {
    (void)index;
    (void)on;
}
static void no_outputs(OptOutputs *out) {
    (void)out;
}
static const char *no_credits(int index) {
    (void)index;
    return nullptr;
}

/* ---- the runner ---- */

/** A scenario and the least it must have drawn, so an empty digest never passes. */
typedef struct Scenario {
    const char *name;
    void (*run)(void);
    uint32_t min_draws;
    uint32_t min_screens;
} Scenario;

static const Scenario k_scenarios[] = {
    {"theme", run_theme, 0, 0},         {"layout", run_layout, 0, 0},
    {"text", run_text, 1000, 0},        {"console", run_console, 200, 0},
    {"scene", run_scene, 2000, 0},      {"rates", run_rates, 2000, 0},
    {"steel", run_steel, 40, 0},        {"binding", run_binding, 0, 0},
    {"screens", run_screens, 1000, 39},
};

/* The file of what one run of a scenario answered. */
static void run_path(char *path, size_t size, const char *folder, const char *scenario, int run) {
    Test_Text(path, size, "%s/%s.%d", folder, scenario, run);
}

/** Checks that the runs of a scenario, each a process of its own, answered the same bits. */
static void check_runs(const Scenario *scenario, const char *folder) {
    Result first = {0};
    for (int run = 0; run < RUNS; ++run) {
        char path[1024];
        run_path(path, sizeof path, folder, scenario->name, run);
        Result result = {0};
        Test_FreshRead(path, &result, sizeof result);
        if (run == 0) {
            first = result;
            (void)printf("%s: digest %016llx draws %u screens %u\n", scenario->name,
                         (unsigned long long)result.digest, result.draws, result.screens);
            Test_Check(result.draws >= scenario->min_draws &&
                           result.screens >= scenario->min_screens,
                       "the scenario reaches what it names");
        } else if (result.digest != first.digest || result.draws != first.draws ||
                   result.screens != first.screens) {
            (void)fprintf(stderr,
                          "%s run %d: digest %016llx draws %u, run 0 had %016llx draws %u\n",
                          scenario->name, run, (unsigned long long)result.digest, result.draws,
                          (unsigned long long)first.digest, first.draws);
            Test_Check(false, "every run answers the same bits");
        }
    }
}

/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

/* Builds the engine, the input plugin, the options and the screens every run starts from. */
static void set_up(void) {
    MoTechEngine *engine = InTest_Engine();
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(engine, &info) == MOTECH_OK,
               "the input plugin registers");
    (void)InTest_Frame();
    static OptBinding binding = {.cheat_is_on = no_cheat,
                                 .cheat_set = no_cheat_set,
                                 .cheat_is_locked = no_cheat,
                                 .mods = TEST_NO_MODS,
                                 .outputs = no_outputs,
                                 .credits_line = no_credits,
                                 .audio = test_audio_table,
                                 .controls_reset = controls_reset};
    Test_Check(test_audio_table_open(motech_engine_cvars(engine)) == MOTECH_OK,
               "the audio options table opens");
    binding.cvars = motech_engine_cvars(engine);
    binding.config = motech_engine_config(engine);
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the options bind");
    UI_ScreensRegisterAll();
}

/* "run <scenario> <run> <folder>" runs a scenario once, the run index picking its poison byte, and
 * writes what it answered. "check <scenario> <folder>" compares the runs. */
int main(int argc, char **argv) {
    Test_Check(argc == 4 || argc == 5, "usage: run <scenario> <run> <folder> or check");
    const Scenario *scenario = nullptr;
    for (size_t s = 0; s < sizeof k_scenarios / sizeof k_scenarios[0]; ++s) {
        if (strcmp(argv[2], k_scenarios[s].name) == 0)
            scenario = &k_scenarios[s];
    }
    Test_Check(scenario != nullptr, "the named scenario exists");
    if (argc == 4) {
        Test_Check(strcmp(argv[1], "check") == 0, "the mode is check");
        check_runs(scenario, argv[3]);
        return EXIT_SUCCESS;
    }
    const int run = (int)strtol(argv[3], nullptr, 10);
    Test_Check(strcmp(argv[1], "run") == 0 && run >= 0 && run < RUNS, "the run is one of them");
    set_up();
    g_byte = k_poison[run];
    poison_heap(run);
    g_result = (Result){.digest = 0xcbf29ce484222325ULL};
    scenario->run();
    char path[1024];
    run_path(path, sizeof path, argv[4], scenario->name, run);
    Test_FreshWrite(path, &g_result, sizeof g_result);
    /* The run leaves what it opened to the process end. */
    Test_Check(fflush(nullptr) == 0, "the streams flush");
    _Exit(EXIT_SUCCESS);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The stubs of fixture.h. */
#include "fixture.h"

#include <math.h>
#include <stdlib.h>

#include "ui/archive_art.h"
#include "ui/steel_caps.h"

enum {
    CELL_W = 4,
    CELL_H = 8,
    /* As high as the cartridge's rock and only wide enough to hold the inset, with stone left beside it: the
     * patch and its seams are the same, and every run builds a third of the texels. */
    ROCK_W = 96,
    ROCK_H = 183,
    INSET_W = 67,
    INSET_H = 73,
    IMAGES_MAX = 96
};

Capture g_capture;

/* Pictures are named by their size and pixels, never by address. Each is hashed once, when it is
 * first drawn. */
static const void *g_seen[IMAGES_MAX];
static uint64_t g_seen_id[IMAGES_MAX];
static int g_seen_count;

static uint64_t image_id(const MoTechImage *image) {
    if (!image)
        return 0;
    for (int i = 0; i < g_seen_count; ++i)
        if (g_seen[i] == image->rgba)
            return g_seen_id[i];
    Hash h = hash_start();
    hash_u64(&h, image->width);
    hash_u64(&h, image->height);
    hash_bytes(&h, image->rgba, (size_t)image->width * image->height * 4u);
    Test_Check(g_seen_count < IMAGES_MAX, "the capture names every picture");
    g_seen[g_seen_count] = image->rgba;
    g_seen_id[g_seen_count++] = h.state;
    return h.state;
}

static void hash_rect(MoTechRect r) {
    hash_f32(&g_capture.hash, r.x);
    hash_f32(&g_capture.hash, r.y);
    hash_f32(&g_capture.hash, r.w);
    hash_f32(&g_capture.hash, r.h);
    g_capture.broken += !(isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h));
}

static void hash_color(MoTechColor c) {
    hash_u64(&g_capture.hash,
             (uint64_t)c.r << 24u | (uint64_t)c.g << 16u | (uint64_t)c.b << 8u | c.a);
}

static void hash_insets(MoTechInsets i) {
    hash_f32(&g_capture.hash, i.left);
    hash_f32(&g_capture.hash, i.top);
    hash_f32(&g_capture.hash, i.right);
    hash_f32(&g_capture.hash, i.bottom);
}

static void count_draw(void) {
    if (++g_capture.draws == g_capture.mark_at)
        g_capture.mark = g_capture.hash.state;
}

static int r_begin(void *self, uint32_t w, uint32_t h) {
    (void)self;
    (void)w;
    (void)h;
    return MOTECH_OK;
}

static int r_clear(void *self, MoTechColor color) {
    (void)self;
    hash_int(&g_capture.hash, 'c');
    hash_color(color);
    return MOTECH_OK;
}

static int r_viewport(void *self, MoTechViewport v) {
    (void)self;
    hash_int(&g_capture.hash, 'v');
    hash_int(&g_capture.hash, v.x);
    hash_int(&g_capture.hash, v.y);
    hash_int(&g_capture.hash, v.width);
    hash_int(&g_capture.hash, v.height);
    g_capture.clips += v.width > 0 && v.height > 0;
    return MOTECH_OK;
}

static int r_camera(void *self, const MoTechCamera *camera) {
    (void)self;
    hash_int(&g_capture.hash, 'm');
    hash_f32(&g_capture.hash, camera->x);
    hash_f32(&g_capture.hash, camera->y);
    hash_f32(&g_capture.hash, camera->zoom);
    return MOTECH_OK;
}

static int r_quad(void *self, const MoTechQuad *q) {
    (void)self;
    hash_int(&g_capture.hash, 'q');
    hash_rect(q->dst);
    hash_rect(q->src);
    hash_u64(&g_capture.hash, image_id(q->image));
    hash_color(q->color);
    count_draw();
    return MOTECH_OK;
}

static int r_slice(void *self, const MoTech9Slice *s) {
    (void)self;
    hash_int(&g_capture.hash, 's');
    hash_rect(s->dst);
    hash_insets(s->dst_border);
    hash_insets(s->src_border);
    hash_u64(&g_capture.hash, image_id(s->image));
    hash_color(s->color);
    count_draw();
    return MOTECH_OK;
}

static int r_mesh(void *self, const MoTechMesh *mesh) {
    (void)self;
    (void)mesh;
    return MOTECH_ERR_UNSUPPORTED;
}

static int r_end(void *self) {
    (void)self;
    return MOTECH_OK;
}

static int r_read(void *self, uint8_t *out, size_t capacity, uint32_t *w, uint32_t *h) {
    (void)self;
    (void)out;
    (void)capacity;
    (void)w;
    (void)h;
    return MOTECH_ERR_UNSUPPORTED;
}

static int r_reload(void *self) {
    (void)self;
    return MOTECH_OK;
}

void capture_reset(void) {
    g_capture = (Capture){.hash = hash_start()};
}

MoTechRendererApi capture_api(void) {
    return (MoTechRendererApi){&g_capture, r_begin, r_clear, r_viewport, r_camera, r_quad,
                               r_slice,    r_mesh,  r_end,   r_read,     r_reload};
}

/** Pixels of one picture, filled with its own tone. */
static uint8_t *pixels(size_t width, size_t height, int tone) {
    uint8_t *p = malloc(width * height * 4u);
    Test_Check(p != nullptr, "picture pixels");
    memset(p, tone, width * height * 4u);
    return p;
}

static uint8_t *g_portrait;

UI_Assets *fixture_assets(void) {
    ui_test_pack_load();
    static MoTechImage atlas[2], art[UI_ART_COUNT], skins[MWUI_SKIN_COUNT];
    const size_t atlas_w = (size_t)UI_FONT_COLUMNS * CELL_W,
                 atlas_h = (size_t)UI_FONT_ROWS * CELL_H;
    for (int i = 0; i < 2; ++i)
        atlas[i] =
            (MoTechImage){(uint32_t)atlas_w, (uint32_t)atlas_h, pixels(atlas_w, atlas_h, 255 - i)};
    static UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    metrics.widths[0] = 0;
    metrics.bank_count = UI_FONT_STYLE_THIN_WHITE + 1;
    const MoTechImage *banks[UI_FONT_STYLE_THIN_WHITE + 1];
    for (int i = 0; i <= UI_FONT_STYLE_THIN_WHITE; ++i)
        banks[i] = &atlas[(unsigned)i & 1U];
    art[UI_ART_ROCK] = (MoTechImage){ROCK_W, ROCK_H, pixels(ROCK_W, ROCK_H, 200)};
    art[UI_ART_ROCK_INSET] = (MoTechImage){INSET_W, INSET_H, pixels(INSET_W, INSET_H, 90)};
    const MwuiTheme *theme = mwui_theme_shared();
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height,
                                 pixels((size_t)spec->width, (size_t)spec->height, i * 7 + 3)};
    }
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK && assets,
               "the assets wrap");
    g_portrait = pixels(8, 4, 33);
    static MoTechImage portrait;
    portrait = (MoTechImage){8, 4, g_portrait};
    Test_Check(UI_AssetsAddImage(assets, "portrait", &portrait) == MOTECH_OK,
               "the portrait is added");
    return assets;
}

void fixture_add_images(UI_Assets *assets, const MwuiNode *root) {
    if (root->kind == MWUI_IMAGE && !UI_AssetsImage(assets, root->text_key)) {
        static MoTechImage shared;
        shared = (MoTechImage){8, 4, g_portrait};
        Test_Check(UI_AssetsAddImage(assets, root->text_key, &shared) == MOTECH_OK,
                   "a picture is added");
    }
    if (root->kind == MWUI_TABS) { /* the scene draws an arrow on both sides of a tab name */
        static const MwuiNode arrows[] = {{.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_LEFT},
                                          {.kind = MWUI_IMAGE, .text_key = UI_ART_ARROW_RIGHT}};
        fixture_add_images(assets, &arrows[0]);
        fixture_add_images(assets, &arrows[1]);
    }
    for (int i = 0; i < root->child_count; ++i)
        fixture_add_images(assets, &root->children[i]);
}

void hash_boxes(Hash *h, const MwuiBox *boxes, int count) {
    hash_int(h, count);
    for (int i = 0; i < count; ++i) {
        hash_int(h, boxes[i].node->id);
        hash_int(h, (int)boxes[i].node->kind);
        hash_f32(h, boxes[i].rect.x0);
        hash_f32(h, boxes[i].rect.y0);
        hash_f32(h, boxes[i].rect.x1);
        hash_f32(h, boxes[i].rect.y1);
        hash_int(h, boxes[i].depth);
        hash_int(h, boxes[i].focusable);
    }
}

void hash_tree(Hash *h, const MwuiNode *node) {
    hash_int(h, (int)node->kind);
    hash_int(h, node->id);
    hash_str(h, node->text_key);
    hash_str(h, node->value_key);
    hash_int(h, (int)node->skin);
    hash_int(h, node->disabled);
    hash_int(h, node->columns);
    hash_int(h, node->bare);
    hash_int(h, node->caption);
    hash_int(h, node->alpha);
    hash_f32(h, node->min_w);
    hash_f32(h, node->min_h);
    hash_f32(h, node->weight);
    hash_f32(h, node->cells.x);
    hash_f32(h, node->cells.y);
    hash_f32(h, node->cells.w);
    hash_f32(h, node->cells.h);
    hash_int(h, node->child_count);
    for (int i = 0; i < node->child_count; ++i)
        hash_tree(h, &node->children[i]);
}

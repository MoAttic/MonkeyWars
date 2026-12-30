/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A renderer table that digests every draw and keeps the font glyphs so a test reads the drawn
 * words back, and the borrowed asset fixture the UI units draw from. */
#ifndef UCO_RECORDER_H
#define UCO_RECORDER_H

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/render.h"
#include "uco_support.h"
#include "ui/mwui_theme.h"
#include "ui/ui_assets.h"
#include "ui/ui_text.h"

enum { UCO_CELL_W = 4, UCO_CELL_H = 8, UCO_BANKS = 3, UCO_GLYPHS_MAX = 4096, UCO_IMAGES_MAX = 64 };

typedef struct UcoGlyph {
    char c;
    MoTechRect dst;
} UcoGlyph;

typedef struct UcoRecorder {
    uint64_t digest;
    size_t quads, slices, glyph_count, bar_tracks;
    MoTechRect last_fill; /* the last quad without an image: the caret of a console */
    const MoTechImage *font_atlas;
    UcoGlyph glyphs[UCO_GLYPHS_MAX];
    /* An image is digested by its pixels, never by its address. */
    const MoTechImage *images[UCO_IMAGES_MAX];
    uint64_t image_digests[UCO_IMAGES_MAX];
    size_t image_count;
} UcoRecorder;

static inline void uco_recorder_clear(UcoRecorder *rec) {
    rec->quads = rec->slices = rec->glyph_count = rec->bar_tracks = 0;
}

static inline void uco_hash_image(UcoRecorder *rec, const MoTechImage *image) {
    if (!image) {
        uco_hash_u32(&rec->digest, 0);
        return;
    }
    size_t i = 0;
    while (i < rec->image_count && rec->images[i] != image)
        ++i;
    if (i == rec->image_count) {
        Test_Check(i < UCO_IMAGES_MAX, "the recorder holds every image");
        uint64_t digest = uco_digest_seed;
        uco_hash_u32(&digest, image->width);
        uco_hash_u32(&digest, image->height);
        uco_hash(&digest, image->rgba, (size_t)image->width * image->height * 4u);
        rec->images[i] = image;
        rec->image_digests[i] = digest;
        ++rec->image_count;
    }
    uco_hash(&rec->digest, &rec->image_digests[i], sizeof rec->image_digests[i]);
}

static inline void uco_hash_color(uint64_t *digest, MoTechColor c) {
    const uint8_t rgba[4] = {c.r, c.g, c.b, c.a};
    uco_hash(digest, rgba, sizeof rgba);
}

static inline void uco_hash_rect(uint64_t *digest, MoTechRect r) {
    const float v[4] = {r.x, r.y, r.w, r.h};
    Test_Check(isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h),
               "a drawn rectangle is finite");
    uco_hash_floats(digest, v, 4);
}

static int uco_quad(void *self, const MoTechQuad *q) {
    UcoRecorder *rec = self;
    ++rec->quads;
    /* The lit steel of the startup bar's frame. */
    rec->bar_tracks += !q->image && q->color.r == 98 && q->color.g == 98 && q->color.b == 98;
    if (!q->image)
        rec->last_fill = q->dst;
    uco_hash_rect(&rec->digest, q->dst);
    uco_hash_rect(&rec->digest, q->src);
    uco_hash_color(&rec->digest, q->color);
    uco_hash_image(rec, q->image);
    if (q->image && q->image == rec->font_atlas && rec->glyph_count < UCO_GLYPHS_MAX) {
        const unsigned column = (unsigned)q->src.x / (UCO_CELL_W + 2 * UI_FONT_GUTTER),
                       row = (unsigned)q->src.y / (UCO_CELL_H + 2 * UI_FONT_GUTTER);
        rec->glyphs[rec->glyph_count++] =
            (UcoGlyph){(char)(row * UI_FONT_COLUMNS + column + UI_FONT_FIRST), q->dst};
    }
    return MOTECH_OK;
}

static int uco_slice(void *self, const MoTech9Slice *s) {
    UcoRecorder *rec = self;
    ++rec->slices;
    uco_hash_rect(&rec->digest, s->dst);
    const float borders[8] = {s->dst_border.left,   s->dst_border.top,   s->dst_border.right,
                              s->dst_border.bottom, s->src_border.left,  s->src_border.top,
                              s->src_border.right,  s->src_border.bottom};
    uco_hash_floats(&rec->digest, borders, 8);
    uco_hash_color(&rec->digest, s->color);
    uco_hash_image(rec, s->image);
    return MOTECH_OK;
}

static int uco_viewport(void *self, MoTechViewport v) {
    UcoRecorder *rec = self;
    uco_hash_u32(&rec->digest, (uint32_t)v.x);
    uco_hash_u32(&rec->digest, (uint32_t)v.y);
    uco_hash_u32(&rec->digest, (uint32_t)v.width);
    uco_hash_u32(&rec->digest, (uint32_t)v.height);
    return MOTECH_OK;
}

static int uco_camera(void *self, const MoTechCamera *c) {
    UcoRecorder *rec = self;
    const float v[3] = {c->x, c->y, c->zoom};
    uco_hash_floats(&rec->digest, v, 3);
    return MOTECH_OK;
}

static int uco_begin(void *self, uint32_t w, uint32_t h) {
    (void)self;
    (void)w;
    (void)h;
    return MOTECH_OK;
}

static int uco_clear(void *self, MoTechColor c) {
    (void)self;
    (void)c;
    return MOTECH_OK;
}

static int uco_mesh(void *self, const MoTechMesh *m) {
    (void)self;
    (void)m;
    return MOTECH_ERR_CONTRACT; /* no console, overlay or text draw is a mesh */
}

static int uco_end(void *self) {
    (void)self;
    return MOTECH_OK;
}

static int uco_read(void *self, uint8_t *out, size_t cap, uint32_t *w, uint32_t *h) {
    (void)self;
    (void)out;
    (void)cap;
    (void)w;
    (void)h;
    return MOTECH_ERR_CONTRACT;
}

static inline MoTechRendererApi uco_api(UcoRecorder *rec) {
    return (MoTechRendererApi){rec,       uco_begin, uco_clear, uco_viewport, uco_camera, uco_quad,
                               uco_slice, uco_mesh,  uco_end,   uco_read,     uco_end};
}

typedef struct UcoAssets {
    UI_Assets *assets;
    UI_FontMetrics metrics;
    MoTechImage atlas, skins[MWUI_SKIN_COUNT], art[UI_ART_COUNT];
    uint8_t *atlas_pixels, *skin_pixels[MWUI_SKIN_COUNT];
    uint8_t art_pixels[4];
} UcoAssets;

/* Fills the whole fixture from scratch: every glyph is one cell wide, the line height is the cell
 * height. */
static inline void uco_assets_open(UcoAssets *fx) {
    memset(fx, 0, sizeof *fx);
    const size_t width = (size_t)UI_FONT_COLUMNS * UCO_CELL_W,
                 height = (size_t)UI_FONT_ROWS * UCO_CELL_H;
    fx->atlas_pixels = malloc(width * height * 4u);
    Test_Check(fx->atlas_pixels != nullptr, "the atlas allocates");
    memset(fx->atlas_pixels, 255,
           width * height * 4u); /* every cell is inked, so the startup bar finds its letters */
    fx->atlas = (MoTechImage){(uint32_t)width, (uint32_t)height, fx->atlas_pixels};
    for (unsigned i = 0; i < UI_FONT_COUNT; ++i)
        fx->metrics.widths[i] = UCO_CELL_W;
    fx->metrics.line_height = UCO_CELL_H;
    fx->metrics.bank_count = UCO_BANKS;
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        fx->skin_pixels[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(fx->skin_pixels[i] != nullptr, "a skin allocates");
        fx->skins[i] =
            (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, fx->skin_pixels[i]};
    }
    for (int i = 0; i < UI_ART_COUNT; ++i)
        fx->art[i] = (MoTechImage){1, 1, fx->art_pixels};
    const MoTechImage *const banks[UCO_BANKS] = {&fx->atlas, &fx->atlas, &fx->atlas};
    Test_Check(UI_AssetsBorrow(fx->skins, banks, &fx->metrics, fx->art, &fx->assets) == MOTECH_OK,
               "the assets");
}

static inline void uco_assets_close(UcoAssets *fx) {
    UI_AssetsFree(fx->assets);
    free(fx->atlas_pixels);
    for (int i = 0; i < MWUI_SKIN_COUNT; ++i)
        free(fx->skin_pixels[i]);
}

/* The words of the glyphs drawn at one top edge, in draw order. Blanks are never drawn. */
static inline void uco_row_words(const UcoRecorder *rec, float top, char *out, size_t cap) {
    size_t n = 0;
    for (size_t i = 0; i < rec->glyph_count && n + 1 < cap; ++i)
        if (rec->glyphs[i].dst.y == top)
            out[n++] = rec->glyphs[i].c;
    out[n] = '\0';
}

#endif

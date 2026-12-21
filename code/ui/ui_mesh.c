/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine's submission of a declarative menu. See ui_mesh.h. */
#include "ui_mesh.h"
#include <stdlib.h>
#include <string.h>

enum { TILE_QUADS_MAX = 1024 };

static MwuiSkin drawn_skin(const MwuiBox *box, int focus_id) {
    const MwuiSkin skin = mwui_node_skin(box->node);
    if (skin == MWUI_SKIN_BUTTON && focus_id != 0 && box->node->id == focus_id)
        return MWUI_SKIN_BUTTON_FOCUS;
    return skin;
}

/* How many quads of a cell: one, or one a tile along the axis the skin tiles. */
static size_t tiles_of(double span, double step) {
    if (!(step > 0.0) || !(span > 0.0))
        return 1;
    /* A span that is a whole number of tiles within float noise is that many, not one more. */
    const double n = span / step - 1e-3;
    size_t count = n > 0.0 ? (size_t)n : 0;
    if ((double)count < n)
        ++count;
    return count > 0 ? count : 1;
}

typedef struct {
    bool x, y;
    double step_x, step_y; /* the target pixels one tile covers */
} Tiling;

static Tiling tiling_of(const MwuiSkinSpec *spec, int cell, const NineSlice *c, int w, int h, double texel_px) {
    Tiling t = {false, false, 0.0, 0.0};
    t.x = (((unsigned)spec->tile & (unsigned)MWUI_TILE_EDGES) && (cell == 1 || cell == 7)) ||
          (((unsigned)spec->tile & (unsigned)MWUI_TILE_CENTRE_X) && cell == 4);
    t.y = (((unsigned)spec->tile & (unsigned)MWUI_TILE_EDGES) && (cell == 3 || cell == 5)) ||
          (((unsigned)spec->tile & (unsigned)MWUI_TILE_CENTRE_Y) && cell == 4);
    t.step_x = (c->src.x1 - c->src.x0) * (double)w * texel_px;
    t.step_y = (c->src.y1 - c->src.y0) * (double)h * texel_px;
    return t;
}

static size_t cell_quads(const Tiling *t, const NineSlice *c) {
    const size_t nx = t->x ? tiles_of(c->dst.x1 - c->dst.x0, t->step_x) : 1;
    const size_t ny = t->y ? tiles_of(c->dst.y1 - c->dst.y0, t->step_y) : 1;
    return nx * ny;
}

/* Appends the quads of one cell. A tiled axis repeats the source cell at one texel to one texel pitch, and the last tile
 * takes the part of the source that is left, so no texel of an edge strip is ever stretched along it. */
static size_t append_cell(R_Quad *out, const Tiling *t, const NineSlice *c, int w, int h, double texel_px) {
    const double sx = c->src.x0 * (double)w, sy = c->src.y0 * (double)h;
    const double sw = (c->src.x1 - c->src.x0) * (double)w, sh = (c->src.y1 - c->src.y0) * (double)h;
    const size_t nx = t->x ? tiles_of(c->dst.x1 - c->dst.x0, t->step_x) : 1;
    const size_t ny = t->y ? tiles_of(c->dst.y1 - c->dst.y0, t->step_y) : 1;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    size_t n = 0;
    for (size_t j = 0; j < ny; ++j) {
        const double y0 = t->y ? c->dst.y0 + (double)j * t->step_y : c->dst.y0;
        const double y1 = t->y ? (y0 + t->step_y < c->dst.y1 ? y0 + t->step_y : c->dst.y1) : c->dst.y1;
        for (size_t i = 0; i < nx; ++i) {
            const double x0 = t->x ? c->dst.x0 + (double)i * t->step_x : c->dst.x0;
            const double x1 = t->x ? (x0 + t->step_x < c->dst.x1 ? x0 + t->step_x : c->dst.x1) : c->dst.x1;
            R_Quad *q = &out[n++];
            memset(q, 0, sizeof *q);
            q->x = (float)x0;
            q->y = (float)y0;
            q->width = (float)(x1 - x0);
            q->height = (float)(y1 - y0);
            q->src_x = (float)sx;
            q->src_y = (float)sy;
            q->src_width = t->x ? (float)((x1 - x0) / texel_px) : (float)sw;
            q->src_height = t->y ? (float)((y1 - y0) / texel_px) : (float)sh;
            if ((double)q->src_width > sw)
                q->src_width = (float)sw;
            if ((double)q->src_height > sh)
                q->src_height = (float)sh;
            memcpy(q->color, white, sizeof q->color);
        }
    }
    return n;
}

bool UI_MeshEmit(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int focus_id,
                              float target_w, float target_h, UI_SkinMaterial skin_material, void *skin_user,
                              UI_Sink sink, void *sink_user, int *skipped) {
    if (skipped)
        *skipped = 0;
    if (!boxes || count < 0 || !theme || !skin_material || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    for (int i = 0; i < count; ++i) {
        const MwuiSkin skin = drawn_skin(&boxes[i], focus_id);
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
        if (!spec)
            continue;
        int w = 0, h = 0;
        const R_MaterialHandle material = skin_material(skin_user, skin, &w, &h);
        if (material == R_MATERIAL_NONE || w <= 0 || h <= 0) {
            if (skipped)
                ++*skipped;
            continue;
        }
        /* The cells come from the skin the box is drawn in, so a focused button cuts like its focus skin. */
        const MwuiNode worn = {.kind = boxes[i].node->kind, .skin = skin};
        MwuiBox as_drawn = boxes[i];
        as_drawn.node = &worn;
        NineSlice cells[NINE_CELLS];
        if (mwui_box_slices(&as_drawn, theme, scale, cells) == 0)
            continue;
        /* The sidebar frames live portraits and controls. Its centre must leave them visible. */
        if (skin == MWUI_SKIN_SIDEBAR)
            cells[4].dst = (NineRect){0};
        const double texel_px = (double)mwui_skin_texel(spec) * (double)scale;
        Tiling tiling[NINE_CELLS];
        size_t total = 0;
        for (int c = 0; c < NINE_CELLS; ++c) {
            tiling[c] = tiling_of(spec, c, &cells[c], w, h, texel_px);
            if (!rect_empty(cells[c].dst))
                total += cell_quads(&tiling[c], &cells[c]);
        }
        if (total > TILE_QUADS_MAX) { /* a tile count past the cap stretches the strips rather than flood the frame */
            memset(tiling, 0, sizeof tiling);
            total = NINE_CELLS;
        }
        R_Quad *quads = malloc(total * sizeof *quads);
        if (!quads) {
            if (skipped)
                ++*skipped;
            continue;
        }
        size_t n = 0;
        for (int c = 0; c < NINE_CELLS; ++c)
            if (!rect_empty(cells[c].dst))
                n += append_cell(quads + n, &tiling[c], &cells[c], w, h, texel_px);
        R_Draw *draw = R_DrawFromQuads(quads, n, material, target_w, target_h, NULL);
        free(quads);
        if (!draw) {
            if (skipped)
                ++*skipped; /* a draw the renderer refuses is left out, not the frame */
            continue;
        }
        if (!sink(sink_user, draw))
            return false;
    }
    return true;
}

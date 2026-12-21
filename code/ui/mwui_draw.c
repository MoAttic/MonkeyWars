/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The draw adapter of the declarative menu. See mwui_draw.h. */
#include "mwui_draw.h"
#include <math.h>

static void argb_to_rgba(uint32_t argb, float rgba[4])
{
    rgba[0] = (float)((argb >> 16) & 0xFFu) / 255.0f;
    rgba[1] = (float)((argb >> 8) & 0xFFu) / 255.0f;
    rgba[2] = (float)(argb & 0xFFu) / 255.0f;
    rgba[3] = (float)(argb >> 24) / 255.0f;
}

static MwuiSkin drawn_skin(const MwuiBox *box, const MwuiDraw *draw)
{
    const MwuiSkin skin = mwui_node_skin(box->node);
    if (skin == MWUI_SKIN_BUTTON && draw && draw->focus_id != 0 && box->node->id == draw->focus_id)
        return MWUI_SKIN_BUTTON_FOCUS;
    return skin;
}

int mwui_draw_cell_count(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale)
{
    int cells = 0;
    N64cNineSlice slices[N64C_NINE_CELLS];
    for (int i = 0; boxes && i < count; i++)
        cells += mwui_box_slices(&boxes[i], theme, scale, slices);
    return cells;
}

static bool draw_skin(R_UIBuilder *ui, const MwuiBox *box, MwuiSkin skin, const MwuiTheme *theme, float scale)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    if (!spec)
        return true;
    const size_t index = (size_t)skin - 1u;
    if (index >= ui->mesh.texture_count)
        return false;
    const R_Texture *image = &ui->mesh.textures[index];
    if ((int)image->width != spec->width || (int)image->height != spec->height)
        return false;
    MwuiBox as_drawn = *box;
    N64cNineSlice cells[N64C_NINE_CELLS];
    /* The slices come from the skin the box is drawn in, so a focused button cuts like its focus skin. */
    const MwuiNode node = {.kind = box->node->kind, .skin = skin};
    as_drawn.node = &node;
    mwui_box_slices(&as_drawn, theme, scale, cells);
    const R_UIPaint paint = {.rgba = {1, 1, 1, 1}, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP,
                             .filter = R_FILTER_NEAREST, .alpha_mode = R_ALPHA_BLEND};
    for (int c = 0; c < N64C_NINE_CELLS; c++) {
        if (n64c_rect_empty(cells[c].dst))
            continue;
        const R_UIRect dst = {(float)cells[c].dst.x0, (float)cells[c].dst.y0,
                              (float)(cells[c].dst.x1 - cells[c].dst.x0), (float)(cells[c].dst.y1 - cells[c].dst.y0)};
        R_UIRect src = {(float)(cells[c].src.x0 * image->width), (float)(cells[c].src.y0 * image->height), 0, 0};
        src.width = (float)(cells[c].src.x1 * image->width) - src.x;
        src.height = (float)(cells[c].src.y1 * image->height) - src.y;
        /* Float rounding must not carry a cell one ulp past the image edge: the builder refuses that. */
        while (src.x + src.width > (float)image->width)
            src.width = nextafterf(src.width, 0.0f);
        while (src.y + src.height > (float)image->height)
            src.height = nextafterf(src.height, 0.0f);
        if (!R_UIAddQuad(ui, (uint32_t)index, dst, src, &paint))
            return false;
    }
    return true;
}

static bool draw_text(R_UIBuilder *ui, const MwuiBox *box, const MwuiTheme *theme, float scale, const MwuiDraw *draw)
{
    if (!draw || !draw->font || !box->node->text_key)
        return true;
    const char *text = draw->text ? draw->text(draw->text_context, box->node->text_key) : NULL;
    if (!text)
        return false;
    const int focused = draw->focus_id != 0 && box->node->id == draw->focus_id;
    R_UIPaint paint = {.wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_NEAREST,
                       .alpha_mode = R_ALPHA_BLEND};
    argb_to_rgba(theme->color[focused ? MWUI_COLOR_TEXT_FOCUS : MWUI_COLOR_TEXT], paint.rgba);
    const float x = box->rect.x0 + theme->spacing.pad * scale;
    const float top = (box->rect.y0 + box->rect.y1) * 0.5f - draw->font->line_height * scale * 0.5f;
    return R_UIAddTextScaled(ui, draw->font, draw->style, text, x, top, scale, scale, &paint);
}

bool mwui_draw(R_UIBuilder *ui, const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale,
               const MwuiDraw *draw)
{
    if (!ui || !boxes || !theme || count < 0)
        return false;
    for (int i = 0; i < count; i++) {
        if (!draw_skin(ui, &boxes[i], drawn_skin(&boxes[i], draw), theme, scale) ||
            !draw_text(ui, &boxes[i], theme, scale, draw))
            return false;
    }
    return true;
}

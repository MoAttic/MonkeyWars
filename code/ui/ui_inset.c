/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_inset.c
 * @brief The inset panel of MoTech over the picture of the game (ui_inset.h).
 */
#include "ui_inset.h"

static UI_InsetFrameFn g_frame;
static void *g_user;
static const SysBootFont *g_font;

void UI_InsetSet(UI_InsetFrameFn frame, void *user, const SysBootFont *font)
{
    g_frame = frame;
    g_user = frame ? user : nullptr;
    g_font = frame ? font : nullptr;
}

/** A color of MoTech as the renderer takes it. */
static MoTechColor paint_color(MoTechExtractColor color)
{
    return (MoTechColor){(uint8_t)(color.r * 255.0f + 0.5f), (uint8_t)(color.g * 255.0f + 0.5f),
                         (uint8_t)(color.b * 255.0f + 0.5f), (uint8_t)(color.a * 255.0f + 0.5f)};
}

int UI_PaintEmit(const MoTechRendererApi *renderer, const SysExtractPaint *paint, const MoTechImage *const images[SYS_EXTRACT_SKINS])
{
    int status = MOTECH_OK;
    for (uint32_t i = 0; status == MOTECH_OK && i < paint->count; ++i) {
        const SysExtractQuad *q = &paint->quad[i];
        const MoTechImage *image = images[q->skin];
        MoTechQuad quad = {.dst = {q->x, q->y, q->w, q->h}, .image = image, .color = paint_color(q->color)};
        if (image) {
            /* Sizes are the distance of the edges in pixels: a rounded part of 1 would pass the edge of the image. */
            const float left = q->u0 * (float)image->width, top = q->v0 * (float)image->height;
            quad.src = (MoTechRect){left, top, q->u1 * (float)image->width - left, q->v1 * (float)image->height - top};
        }
        status = renderer->draw_quad(renderer->self, &quad);
    }
    return status;
}

int UI_InsetEmit(const MoTechRendererApi *renderer, float target_w, float target_h)
{
    static MoTechInsetFrame frame;
    static SysExtractPaint paint;
    static uint8_t wordmark[4u * SYS_EXTRACT_WORDMARK_MAX_W * SYS_EXTRACT_WORDMARK_MAX_H];
    static MoTechImage atlas, mark;
    if (!g_frame)
        return MOTECH_OK;
    const int status = g_frame(g_user, target_w, target_h, &frame);
    if (status != MOTECH_OK)
        return status;
    uint32_t wide = 0, high = 0;
    sys_extract_wordmark_size(frame.wordmark, &wide, &high);
    if (mark.width != wide) {
        sys_extract_wordmark_draw(wordmark, wide, high);
        mark = (MoTechImage){.width = wide, .height = high, .rgba = wordmark};
    }
    if (g_font)
        atlas = (MoTechImage){.width = g_font->width, .height = g_font->height, .rgba = g_font->rgba};
    const MoTechImage *const images[SYS_EXTRACT_SKINS] = {[SYS_EXTRACT_TEXT] = &atlas, [SYS_EXTRACT_WORDMARK] = &mark};
    sys_inset_paint(&frame, g_font, &paint);
    return UI_PaintEmit(renderer, &paint, images);
}

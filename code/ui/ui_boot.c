/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot.c
 * @brief The UI plugin lifecycle, live VFS hot-reload, and per-frame draw with backdrop progress overlay.
 */
#include "ui_boot.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "renderer/r_text_shadow.h"
#include "steel_pack.h"
#include "sys/sys_boot_bar.h"
#include "ui_assets.h"
#include "ui_boot_notice.h"
#include "ui_console.h"
#include "ui_cursor.h"
#include "ui_fade.h"
#include "ui_scene.h"
#include "ui_screen.h"
#include "ui_text.h"

static UI_Assets *g_assets;

static struct {
    bool active;
    float fraction;
    /* At most what the boot bar lays out, so a caption never takes the bar down with it. */
    char stage[SYS_BOOT_TEXT_MAX + 1];
} g_overlay;

static char g_notice[SYS_BOOT_TEXT_MAX + 1];

/* The held bar of a start that unpacked a ROM (ui_unpack_hold.h). */
static bool g_hold;

/* The options notice before the first boot screen (ui_boot_notice.h). */
static bool g_options_notice;

/**
 * Copies a caption into what the boot font sets: capitals, a character outside the atlas as a question mark, cut to the
 * most the bar lays out. A caption with no ink is left empty.
 * @param out receives the caption
 * @param stage the caption asked for
 */
static void caption_copy(char out[SYS_BOOT_TEXT_MAX + 1], const char *stage)
{
    size_t length = 0;
    bool inked = false;
    for (; length < SYS_BOOT_TEXT_MAX && stage[length]; ++length) {
        unsigned char c = (unsigned char)stage[length];
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        const bool held = c >= SYS_BOOT_FONT_FIRST && c < SYS_BOOT_FONT_FIRST + SYS_BOOT_FONT_COUNT;
        out[length] = held ? (char)c : '?';
        inked = inked || out[length] != ' ';
    }
    out[inked ? length : 0] = '\0';
}

int UI_Boot(MoTechVfs *vfs)
{
    UI_Shutdown();
    int status = UI_AssetsLoad(vfs, mwui_theme_shared(), &g_assets);
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    if (status == MOTECH_OK)
        status = UI_ScreenBind(g_assets, vfs);
    if (status == MOTECH_OK)
        status = UI_CursorLoad(vfs);
    if (status != MOTECH_OK)
        UI_Shutdown();
    return status;
}

int UI_Reload(MoTechVfs *vfs)
{
    if (!vfs)
        return MOTECH_ERR_INVALID;
    UI_Assets *fresh = nullptr;
    int status = UI_AssetsLoad(vfs, mwui_theme_shared(), &fresh);
    if (status != MOTECH_OK)
        return status;
    status = SteelPack_Load(vfs);
    if (status != MOTECH_OK) {
        UI_AssetsFree(fresh);
        return status;
    }
    UI_Assets *old = g_assets;
    g_assets = fresh;
    status = UI_ScreenBind(g_assets, vfs);
    if (status != MOTECH_OK) {
        g_assets = old;
        UI_AssetsFree(fresh);
        return status;
    }
    UI_AssetsFree(old);
    /* The fresh set holds no screen images: every layer's top screen loads its own again. */
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
        const int top = UI_ScreenTop(layer);
        if (top >= 0)
            (void)UI_ScreenRefresh(top);
    }
    return MOTECH_OK;
}

void UI_ProgressOverlaySet(bool active, float fraction, const char *stage)
{
    g_overlay.active = active;
    g_overlay.fraction = sys_progress_clamp(fraction);
    if (stage && stage[0])
        caption_copy(g_overlay.stage, stage);
    else if (!active)
        g_overlay.stage[0] = '\0';
}

void UI_NoticeSet(const char *line)
{
    if (line)
        caption_copy(g_notice, line);
    else
        g_notice[0] = '\0';
}

void UI_BootHoldSet(bool active)
{
    g_hold = active;
}

void UI_BootNoticeSet(bool active)
{
    g_options_notice = active;
}

void UI_Shutdown(void)
{
    g_hold = false;
    g_options_notice = false;
    g_overlay.active = false;
    g_overlay.stage[0] = '\0';
    g_notice[0] = '\0';
    UI_FadeReset();
    UI_ScreenReset();
    UI_SceneClearAll();
    (void)UI_ScreenBind(nullptr, nullptr);
    SteelPack_Unload();
    UI_CursorUnload();
    UI_AssetsFree(g_assets);
    g_assets = nullptr;
}

/**
 * Binds the prompt font of the assets as the boot bar's font. It is bound on every frame the bar shows and never kept, so
 * it cannot outlive the atlas it borrows.
 * @param assets the assets
 * @param out receives the font
 * @return false when the atlas is not a 16 by 6 grid of cells the boot bar takes
 */
static bool overlay_font(const UI_Assets *assets, SysBootFont *out)
{
    const UI_Font *font = UI_AssetsPromptFont(assets);
    const MoTechImage *bank = font ? font->banks[0] : nullptr;
    if (!bank || !bank->rgba)
        return false;
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; i++)
        widths[i] = font->metrics.widths[i] > 0 ? (uint8_t)font->metrics.widths[i] : 0;
    return sys_boot_font_init(out, bank->rgba, bank->width, bank->height, widths, font->metrics.letter_spacing);
}

/**
 * Draws a laid out line of the boot font through the renderer table: a dark shadow, then the glyphs in the given color.
 * @param renderer the renderer
 * @param atlas the image of the font's atlas
 * @param font the font whose atlas the glyphs show
 * @param text the line
 * @param color the glyph color
 * @param target_h the target height, which sets the shadow offset
 * @return MOTECH_OK or the first status the renderer refused with
 */
static int emit_boot_text(const MoTechRendererApi *renderer, const MoTechImage *atlas, const SysBootFont *font,
                          const SysBootText *text, MoTechColor color, float target_h)
{
    const float shadow = R_TextShadowOffset(target_h);
    for (int pass = 0; pass < 2; pass++) {
        const float offset = pass == 0 ? shadow : 0.0f;
        for (uint32_t i = 0; i < text->count; i++) {
            const SysBootGlyph *g = &text->glyphs[i];
            const MoTechQuad quad = {
                .dst = {g->x + offset, g->y + offset, g->w, g->h},
                .src = {g->u0 * (float)font->width, g->v0 * (float)font->height, (g->u1 - g->u0) * (float)font->width,
                        (g->v1 - g->v0) * (float)font->height},
                .image = atlas,
                .color = pass == 0 ? (MoTechColor){0, 0, 0, 200} : color,
            };
            const int status = renderer->draw_quad(renderer->self, &quad);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Draws one rectangle of the boot bar, nothing for an empty one.
 * @param renderer the renderer
 * @param rect the rectangle
 * @param color its color
 * @return MOTECH_OK or the status the renderer refused with
 */
static int emit_bar_rect(const MoTechRendererApi *renderer, SysBarRect rect, MoTechColor color)
{
    if (rect.width == 0 || rect.height == 0)
        return MOTECH_OK;
    const MoTechQuad quad = {
        .dst = {(float)rect.x, (float)rect.y, (float)rect.width, (float)rect.height},
        .color = color,
    };
    return renderer->draw_quad(renderer->self, &quad);
}

/**
 * Draws the one boot bar: the same bar, percentage and stage text the start draws (sys_boot_bar.h).
 * @param veil the alpha of the black under the bar: the rock shows through part of it, the held bar is opaque
 * @param fraction the fill
 * @param caption the stage text, or nullptr
 * @param assets the assets whose prompt font the texts are set in
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @return MOTECH_OK or the status the renderer refused with
 */
static int draw_progress_overlay(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w,
                                 float target_h, uint8_t veil, float fraction, const char *caption)
{
    const MoTechQuad under = {
        .dst = {0.0f, 0.0f, target_w, target_h},
        .color = {0, 0, 0, veil},
    };
    int status = renderer->draw_quad(renderer->self, &under);
    if (status != MOTECH_OK)
        return status;

    SysBootFont font;
    SysBootScene scene;
    if (!overlay_font(assets, &font) || !sys_boot_scene(&font, (uint32_t)target_w, (uint32_t)target_h, fraction, caption,
                                                        &scene)) {
        static bool reported;
        if (!reported)
            (void)fprintf(stderr, "ui: the boot bar overlay cannot lay out its text\n");
        reported = true;
        return MOTECH_OK;
    }
    const MoTechImage *atlas = UI_AssetsPromptFont(assets)->banks[0];
    status = emit_bar_rect(renderer, scene.bar.track, (MoTechColor){18, 24, 30, 255});
    if (status == MOTECH_OK)
        status = emit_bar_rect(renderer, scene.bar.fill, (MoTechColor){232, 166, 44, 255});
    if (status == MOTECH_OK && scene.has_percent)
        status = emit_boot_text(renderer, atlas, &font, &scene.percent_glyphs,
                                (MoTechColor){255, 255, 255, 255}, target_h);
    if (status == MOTECH_OK && scene.has_stage)
        status = emit_boot_text(renderer, atlas, &font, &scene.stage_glyphs,
                                (MoTechColor){255, 208, 64, 255}, target_h);
    return status;
}

/**
 * Draws the notice line centred near the bottom of the target.
 * @param assets the assets whose prompt font the line is set in
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @return MOTECH_OK or the status the renderer refused with
 */
static int draw_notice(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    SysBootFont font;
    SysBootText text;
    if (!overlay_font(assets, &font) ||
        !sys_boot_text_layout(&font, g_notice, target_w * 0.5f, target_h * 0.95f, target_w * 0.9f, target_h * 0.025f,
                              &text)) {
        static bool reported;
        if (!reported)
            (void)fprintf(stderr, "ui: the notice line cannot be laid out\n");
        reported = true;
        return MOTECH_OK;
    }
    return emit_boot_text(renderer, UI_AssetsPromptFont(assets)->banks[0], &font, &text,
                          (MoTechColor){255, 208, 64, 255}, target_h);
}

/**
 * Lays out a line of the options notice by its capitals, so a character taller than them does not shrink it.
 * @param font the boot font
 * @param text the line
 * @param cx the middle of the line across the target
 * @param top the top of its capitals
 * @param capital_h the height of its capitals
 * @param out receives the line
 * @return false when the font cannot set the line
 */
static bool notice_line_layout(const SysBootFont *font, const char *text, float cx, float top, float capital_h,
                               SysBootText *out)
{
    uint32_t capital_top = 0, capital_bottom = 0, ink_top = 0, ink_bottom = 0;
    if (!sys_boot_ink_rows(font, "H", &capital_top, &capital_bottom) ||
        !sys_boot_ink_rows(font, text, &ink_top, &ink_bottom))
        return false;
    const float scale = capital_h / (float)(capital_bottom - capital_top);
    const float middle = ((float)ink_top + (float)ink_bottom) * 0.5f - (float)capital_top;
    return sys_boot_text_layout(font, text, cx, top + middle * scale, INFINITY, (float)(ink_bottom - ink_top) * scale, out);
}

/**
 * Lays out the options notice at the middle of the target. Every line shrinks together when the widest one, or all of them
 * stacked, would not fit.
 * @param font the boot font
 * @param target_w the target width
 * @param target_h the target height
 * @param out receives the lines
 * @return false when the font cannot set a line
 */
static bool options_notice_layout(const SysBootFont *font, float target_w, float target_h,
                                  SysBootText out[UI_BOOT_NOTICE_LINES])
{
    float widest = 0.0f, tall = 0.0f; /* in heights of a line */
    for (int i = 0; i < UI_BOOT_NOTICE_LINES; ++i) {
        if (!notice_line_layout(font, UI_BOOT_NOTICE[i].text, 0.0f, 0.0f, 1.0f, &out[i]))
            return false;
        widest = fmaxf(widest, out[i].right - out[i].left);
        tall += UI_BOOT_NOTICE[i].gap + 1.0f;
    }
    const float line_h = fminf(sys_boot_text_height((uint32_t)target_h),
                               fminf(target_w * 0.9f / widest, target_h * 0.9f / tall));
    float top = (target_h - tall * line_h) * 0.5f;
    for (int i = 0; i < UI_BOOT_NOTICE_LINES; ++i) {
        top += UI_BOOT_NOTICE[i].gap * line_h;
        if (!notice_line_layout(font, UI_BOOT_NOTICE[i].text, target_w * 0.5f, top, line_h, &out[i]))
            return false;
        top += line_h;
    }
    return true;
}

/**
 * Draws the options notice on black.
 * @param assets the assets whose prompt font the lines are set in
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @return MOTECH_OK or the status the renderer refused with
 */
static int draw_options_notice(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    const MoTechQuad under = {.dst = {0.0f, 0.0f, target_w, target_h}, .color = {0, 0, 0, 255}};
    int status = renderer->draw_quad(renderer->self, &under);
    if (status != MOTECH_OK)
        return status;
    SysBootFont font;
    SysBootText lines[UI_BOOT_NOTICE_LINES];
    if (!overlay_font(assets, &font) || !options_notice_layout(&font, target_w, target_h, lines)) {
        static bool reported;
        if (!reported)
            (void)fprintf(stderr, "ui: the options notice cannot be laid out\n");
        reported = true;
        return MOTECH_OK;
    }
    const MoTechImage *atlas = UI_AssetsPromptFont(assets)->banks[0];
    for (int i = 0; status == MOTECH_OK && i < UI_BOOT_NOTICE_LINES; ++i) {
        const MoTechColor color = UI_BOOT_NOTICE[i].gold ? (MoTechColor){255, 208, 64, 255}
                                                         : (MoTechColor){255, 255, 255, 255};
        status = emit_boot_text(renderer, atlas, &font, &lines[i], color, target_h);
    }
    return status;
}

/** True for a target side a frame can be drawn at: above zero and no larger than the renderer takes. */
static bool frame_side(float side)
{
    return side > 0.0f && side <= (float)MOTECH_RENDER_MAX_DIMENSION;
}

int UI_FrameEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w,
                 float target_h, float design_h)
{
    if (!frame_side(target_w) || !frame_side(target_h))
        return MOTECH_ERR_INVALID;
    /* The held bar lies under the scenes, so the whoosh sweep passes over it. The options notice follows it. */
    int status = MOTECH_OK;
    if (g_hold)
        status = draw_progress_overlay(assets, renderer, target_w, target_h, 255, 1.0f, SYS_BOOT_HOLD_PROMPT);
    else if (g_options_notice)
        status = draw_options_notice(assets, renderer, target_w, target_h);
    if (status == MOTECH_OK)
        status = UI_SceneEmit(assets, renderer, target_w, target_h);
    /* The session veil covers the whole frame the scenes drew, the title and every menu screen, and lies under the
     * startup bar and the console, as the cartridge fades the whole frame it built. */
    if (status == MOTECH_OK)
        status = UI_FadeEmit(renderer, target_w, target_h);
    if (status == MOTECH_OK && g_overlay.active)
        status = draw_progress_overlay(assets, renderer, target_w, target_h, 153, g_overlay.fraction,
                                       g_overlay.stage[0] ? g_overlay.stage : nullptr);
    if (status == MOTECH_OK && g_notice[0])
        status = draw_notice(assets, renderer, target_w, target_h);
    if (status == MOTECH_OK && console)
        status = UI_ConsoleEmit(assets, renderer, console, target_w, target_h, design_h);
    return status;
}

int UI_Draw(const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w, float target_h,
            float design_h)
{
    if (!g_assets)
        return MOTECH_ERR_CONTRACT;
    int status = UI_FrameEmit(g_assets, renderer, console, target_w, target_h, design_h);
    if (status == MOTECH_OK)
        status = UI_CursorSync(nullptr);
    if (status == MOTECH_OK) {
        float px, py;
        bool hovering = false;
        if (UI_CursorPointerGet(&px, &py) && target_w > 0.0f && target_h > 0.0f)
            hovering = UI_SceneHitAt(px / target_w, py / target_h) != 0;
        status = UI_CursorEmit(renderer, target_h, design_h, hovering);
    }
    return status;
}

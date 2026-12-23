/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot.c
 * @brief The UI plugin lifecycle, live VFS hot-reload, and per-frame draw with backdrop progress overlay.
 */
#include "ui_boot.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "steel_pack.h"
#include "sys/sys_boot_bar.h"
#include "ui_assets.h"
#include "ui_console.h"
#include "ui_cursor.h"
#include "ui_fade.h"
#include "ui_scene.h"
#include "ui_screen.h"
#include "ui_text.h"

static UI_Assets *g_assets;
static SysBootFont g_overlay_font;
static const UI_Assets *g_overlay_font_for;

static struct {
    bool active;
    float fraction;
    char stage[128];
} g_overlay;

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
    g_overlay_font_for = nullptr;
    status = UI_ScreenBind(g_assets, vfs);
    if (status != MOTECH_OK) {
        g_assets = old;
        g_overlay_font_for = nullptr;
        UI_AssetsFree(fresh);
        return status;
    }
    UI_AssetsFree(old);
    const int top_menu = UI_ScreenTop(UI_LAYER_MENU);
    if (top_menu >= 0)
        (void)UI_ScreenRefresh(top_menu);
    const int top_notice = UI_ScreenTop(UI_LAYER_NOTICE);
    if (top_notice >= 0)
        (void)UI_ScreenRefresh(top_notice);
    return MOTECH_OK;
}

void UI_ProgressOverlaySet(bool active, float fraction, const char *stage)
{
    g_overlay.active = active;
    g_overlay.fraction = sys_progress_clamp(fraction);
    if (stage && stage[0])
        snprintf(g_overlay.stage, sizeof g_overlay.stage, "%s", stage);
    else if (!active)
        g_overlay.stage[0] = '\0';
}

void UI_Shutdown(void)
{
    g_overlay.active = false;
    g_overlay.stage[0] = '\0';
    UI_FadeReset();
    UI_ScreenReset();
    UI_SceneClearAll();
    (void)UI_ScreenBind(nullptr, nullptr);
    SteelPack_Unload();
    UI_CursorUnload();
    UI_AssetsFree(g_assets);
    g_assets = nullptr;
    g_overlay_font_for = nullptr;
}

/**
 * The prompt font of the loaded assets as the boot bar's font, made once for each set of assets.
 * @return The font, or nullptr when there are no assets or the atlas is not a 16 by 6 grid of cells
 */
static const SysBootFont *overlay_font(void)
{
    if (!g_assets)
        return nullptr;
    if (g_overlay_font_for != g_assets) {
        const UI_Font *font = UI_AssetsPromptFont(g_assets);
        const MoTechImage *bank = font ? font->banks[0] : nullptr;
        uint8_t widths[SYS_BOOT_FONT_COUNT];
        for (unsigned i = 0; font && i < SYS_BOOT_FONT_COUNT; i++)
            widths[i] = font->metrics.widths[i] > 0 ? (uint8_t)font->metrics.widths[i] : 0;
        if (!bank || !bank->rgba ||
            !sys_boot_font_init(&g_overlay_font, bank->rgba, bank->width, bank->height, widths,
                                font->metrics.letter_spacing))
            return nullptr;
        g_overlay_font_for = g_assets;
    }
    return &g_overlay_font;
}

/**
 * Draws a laid out line of the boot font through the renderer table: a dark shadow, then the glyphs in the given color.
 * @param renderer the renderer
 * @param font the font whose atlas the glyphs show
 * @param text the line
 * @param color the glyph color
 */
static void emit_boot_text(const MoTechRendererApi *renderer, const SysBootFont *font, const SysBootText *text,
                           MoTechColor color)
{
    const MoTechImage *atlas = UI_AssetsPromptFont(g_assets)->banks[0];
    const float shadow = fmaxf(1.0f, roundf((text->bottom - text->top) / 8.0f));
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
            (void)renderer->draw_quad(renderer->self, &quad);
        }
    }
}

/**
 * Draws the one boot bar over the menu: the same bar, percentage and stage text the start draws (sys_boot_bar.h).
 * @param renderer the renderer
 * @param target_w the target width
 * @param target_h the target height
 */
static void draw_progress_overlay(const MoTechRendererApi *renderer, float target_w, float target_h)
{
    if (!g_overlay.active || !renderer || !renderer->draw_quad || target_w <= 0.0f || target_h <= 0.0f)
        return;
    /* Subtle dark veil over the rock backdrop + gold-to-orange boot progress bar + status caption. */
    const MoTechQuad veil = {
        .dst = {0.0f, 0.0f, target_w, target_h},
        .color = {0, 0, 0, 153},
    };
    (void)renderer->draw_quad(renderer->self, &veil);

    const SysBootFont *font = overlay_font();
    SysBootScene scene;
    if (!font || !sys_boot_scene(font, (uint32_t)target_w, (uint32_t)target_h, g_overlay.fraction,
                                 g_overlay.stage[0] ? g_overlay.stage : nullptr, &scene)) {
        static bool reported;
        if (!reported)
            fprintf(stderr, "ui: the boot bar overlay cannot lay out its text\n");
        reported = true;
        return;
    }
    if (scene.bar.track.width > 0 && scene.bar.track.height > 0) {
        const MoTechQuad tq = {
            .dst = {(float)scene.bar.track.x, (float)scene.bar.track.y, (float)scene.bar.track.width,
                    (float)scene.bar.track.height},
            .color = {18, 24, 30, 255},
        };
        (void)renderer->draw_quad(renderer->self, &tq);
    }
    if (scene.bar.fill.width > 0 && scene.bar.fill.height > 0) {
        const MoTechQuad fq = {
            .dst = {(float)scene.bar.fill.x, (float)scene.bar.fill.y, (float)scene.bar.fill.width,
                    (float)scene.bar.fill.height},
            .color = {232, 166, 44, 255},
        };
        (void)renderer->draw_quad(renderer->self, &fq);
    }
    if (scene.has_percent)
        emit_boot_text(renderer, font, &scene.percent_glyphs, (MoTechColor){255, 255, 255, 255});
    if (scene.has_stage)
        emit_boot_text(renderer, font, &scene.stage_glyphs, (MoTechColor){255, 208, 64, 255});
}

int UI_FrameEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w,
                 float target_h, float design_h)
{
    int status = UI_SceneEmit(assets, renderer, target_w, target_h);
    /* The session veil covers the whole frame the scenes drew, the title and every menu screen, and lies under the
     * startup bar and the console, as SetN64_DrawSessionFade covers the frame the cartridge built. */
    if (status == MOTECH_OK)
        status = UI_FadeEmit(renderer, target_w, target_h);
    if (status == MOTECH_OK && g_overlay.active)
        draw_progress_overlay(renderer, target_w, target_h);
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

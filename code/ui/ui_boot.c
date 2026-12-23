/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot.c
 * @brief The UI plugin lifecycle, live VFS hot-reload, and per-frame draw with backdrop progress overlay.
 */
#include "ui_boot.h"

#include <stdio.h>
#include <string.h>

#include "steel_pack.h"
#include "sys/sys_progress_bar.h"
#include "ui_assets.h"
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
    status = UI_ScreenBind(g_assets, vfs);
    if (status != MOTECH_OK) {
        g_assets = old;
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
}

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

    const SysBarRect track = sys_progress_boot_track((uint32_t)target_w, (uint32_t)target_h);
    const SysProgressBar bar = sys_progress_bar(track, g_overlay.fraction);
    if (bar.track.width > 0 && bar.track.height > 0) {
        const MoTechQuad tq = {
            .dst = {(float)bar.track.x, (float)bar.track.y, (float)bar.track.width, (float)bar.track.height},
            .color = {18, 24, 30, 255},
        };
        (void)renderer->draw_quad(renderer->self, &tq);
    }
    if (bar.fill.width > 0 && bar.fill.height > 0) {
        const MoTechQuad fq = {
            .dst = {(float)bar.fill.x, (float)bar.fill.y, (float)bar.fill.width, (float)bar.fill.height},
            .color = {232, 166, 44, 255},
        };
        (void)renderer->draw_quad(renderer->self, &fq);
    }
    const UI_Font *font = UI_AssetsFont(g_assets);
    if (font && g_overlay.stage[0]) {
        const float px_h = target_h / 20.0f;
        const float y0 = (float)bar.track.y - px_h * 1.6f;
        const UI_TextBox shadow_box = {16.0f + 2.0f, y0 + 2.0f, target_w - 16.0f + 2.0f, y0 + px_h + 2.0f};
        const UI_TextBox text_box = {16.0f, y0, target_w - 16.0f, y0 + px_h};
        /* The caption is a status line the game does not size: it is cut to the window, never refused with a full line. */
        (void)UI_TextEmitClipped(font, renderer, g_overlay.stage, shadow_box, UI_TEXT_CENTRE, (MoTechColor){0, 0, 0, 210},
                                 false);
        (void)UI_TextEmitClipped(font, renderer, g_overlay.stage, text_box, UI_TEXT_CENTRE, (MoTechColor){255, 208, 64, 255},
                                 false);
    }
}

int UI_Draw(const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w, float target_h,
            float design_h)
{
    if (!g_assets)
        return MOTECH_ERR_CONTRACT;
    int status = UI_FadeEmit(renderer, target_w, target_h);
    if (status == MOTECH_OK)
        status = UI_SceneEmit(g_assets, renderer, target_w, target_h);
    if (status == MOTECH_OK && g_overlay.active)
        draw_progress_overlay(renderer, target_w, target_h);
    if (status == MOTECH_OK && console)
        status = UI_ConsoleEmit(g_assets, renderer, console, target_w, target_h, design_h);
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

/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot.c
 * @brief The UI plugin lifecycle and the per frame draw.
 */
#include "ui_boot.h"

#include "steel_pack.h"
#include "ui_assets.h"
#include "ui_console.h"
#include "ui_scene.h"
#include "ui_screen.h"

static UI_Assets *g_assets;

/**
 * Loads the menu pictures: reads the skin PNGs, the font atlas with its glyph widths, the rock wallpaper and its inset
 * and the steel cap pack from the VFS and keeps them
 * for UI_Draw. A missing or wrong picture is the error of the call and leaves the UI unloaded. The screens opened after
 * this load their images through the same VFS.
 * @param vfs the vfs
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_Boot(MoTechVfs *vfs)
{
    UI_Shutdown();
    int status = UI_AssetsLoad(vfs, mwui_theme_shared(), &g_assets);
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    if (status == MOTECH_OK)
        status = UI_ScreenBind(g_assets, vfs);
    if (status != MOTECH_OK)
        UI_Shutdown();
    return status;
}

/**
 * Closes every screen, frees every picture and takes the scenes down.
 */
void UI_Shutdown(void)
{
    UI_ScreenReset();
    UI_SceneClearAll();
    (void)UI_ScreenBind(nullptr, nullptr);
    SteelPack_Unload();
    UI_AssetsFree(g_assets);
    g_assets = nullptr;
}

/**
 * Draws the scenes and then the console inside the frame the caller began on the renderer table. console may be
 * nullptr for a frame with no console.
 * @param renderer the renderer
 * @param console the console
 * @param target_w the target w
 * @param target_h the target h
 * @param design_h the design h
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_Draw(const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w, float target_h,
            float design_h)
{
    if (!g_assets)
        return MOTECH_ERR_CONTRACT;
    int status = UI_SceneEmit(g_assets, renderer, target_w, target_h);
    if (status == MOTECH_OK && console)
        status = UI_ConsoleEmit(g_assets, renderer, console, target_w, target_h, design_h);
    return status;
}

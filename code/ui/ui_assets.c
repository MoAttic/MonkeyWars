/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_assets.c
 * @brief Loads the menu skins and the font atlas from the VFS.
 */
#include "ui_assets.h"

#include <stdlib.h>

#include "ui_png.h"

struct UI_Assets {
    UI_Pixmap skin_pixels[MWUI_SKIN_COUNT];
    MoTechImage skin[MWUI_SKIN_COUNT];
    UI_Pixmap font_pixels;
    MoTechImage font_image;
    UI_Font font;
};
/**
 * Reads and decodes one PNG from the VFS.
 * @return a MoTechStatus
 * @param vfs the vfs
 * @param path the path
 * @param out the out
 */
static int load_png(const MoTechVfs *vfs, const char *path, UI_Pixmap *out)
{
    void *data = nullptr;
    size_t size = 0;
    const int read = motech_vfs_read(vfs, path, &data, &size);
    if (read != MOTECH_OK)
        return read;
    const int decoded = UI_PngDecode(data, size, out);
    motech_vfs_free(data);
    return decoded;
}
/**
 * Frees every pixel buffer.
 * @param assets the assets
 */
void UI_AssetsFree(UI_Assets *assets)
{
    if (!assets)
        return;
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        UI_PixmapFree(&assets->skin_pixels[i]);
    UI_PixmapFree(&assets->font_pixels);
    free(assets);
}
/**
 * Reads and decodes the PNG of each skin of the theme and the font atlas through motech_vfs_read.
 * @param vfs the vfs
 * @param theme the theme
 * @param out the out
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsLoad(const MoTechVfs *vfs, const MwuiTheme *theme, UI_Assets **out)
{
    if (!vfs || !theme || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    UI_Assets *assets = calloc(1, sizeof *assets);
    if (!assets)
        return MOTECH_ERR_NOMEM;
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        int status = load_png(vfs, spec->pack_path, &assets->skin_pixels[i]);
        if (status == MOTECH_OK && (assets->skin_pixels[i].width != (uint32_t)spec->width ||
                                    assets->skin_pixels[i].height != (uint32_t)spec->height))
            status = MOTECH_ERR_FORMAT;
        if (status != MOTECH_OK) {
            UI_AssetsFree(assets);
            return status;
        }
        assets->skin[i] = (MoTechImage){assets->skin_pixels[i].width, assets->skin_pixels[i].height,
                                        assets->skin_pixels[i].rgba};
    }
    int status = load_png(vfs, UI_FONT_PATH, &assets->font_pixels);
    if (status == MOTECH_OK) {
        assets->font_image = (MoTechImage){assets->font_pixels.width, assets->font_pixels.height, assets->font_pixels.rgba};
        status = UI_FontInit(&assets->font, &assets->font_image);
    }
    if (status != MOTECH_OK) {
        UI_AssetsFree(assets);
        return status;
    }
    *out = assets;
    return MOTECH_OK;
}
/**
 * Builds assets over borrowed images, one per skin and the font atlas. Used by tests and by a host that decodes the
 * pictures itself. The images must outlive the assets.
 * @param skins the skins
 * @param font_atlas the font atlas
 * @param out the out
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsBorrow(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *font_atlas, UI_Assets **out)
{
    if (!skins || !font_atlas || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    UI_Assets *assets = calloc(1, sizeof *assets);
    if (!assets)
        return MOTECH_ERR_NOMEM;
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        if (!skins[i].rgba) {
            free(assets);
            return MOTECH_ERR_NOT_FOUND;
        }
        assets->skin[i] = skins[i];
    }
    assets->font_image = *font_atlas;
    const int status = UI_FontInit(&assets->font, &assets->font_image);
    if (status != MOTECH_OK) {
        free(assets);
        return status;
    }
    *out = assets;
    return MOTECH_OK;
}
/**
 * Returns the decoded image of the skin, or nullptr for MWUI_SKIN_NONE and an id out of range.
 * @param assets the assets
 * @param skin the skin
 * @return the pointer, or nullptr when there is none
 */
const MoTechImage *UI_AssetsSkin(const UI_Assets *assets, MwuiSkin skin)
{
    if (!assets || skin <= MWUI_SKIN_NONE || skin >= MWUI_SKIN_COUNT)
        return nullptr;
    return &assets->skin[skin];
}
/**
 * Returns the font bound to the atlas.
 * @param assets the assets
 * @return the pointer, or nullptr when there is none
 */
const UI_Font *UI_AssetsFont(const UI_Assets *assets)
{
    return assets ? &assets->font : nullptr;
}

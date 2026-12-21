/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_ASSETS_H
#define UI_ASSETS_H

#include "motech/pack.h"
#include "motech/render.h"
#include "mwui_theme.h"
#include "ui_text.h"

/**
 * @module The pictures a menu draws: one PNG per skin of the theme and the font atlas, read through the VFS.
 */

/** The pack path of the font atlas. */
#define UI_FONT_PATH "images/ui/font.png"

/**
 * The loaded pictures.
 * @behavior Owns the decoded skins and the font atlas and the font bound to it.
 * @invariant Every skin of the theme is loaded and has the size the theme names, or the load failed.
 */
typedef struct UI_Assets UI_Assets;

/**
 * Loads every picture.
 * @behavior Reads and decodes the PNG of each skin of the theme and the font atlas through motech_vfs_read.
 * @invariant A missing file is MOTECH_ERR_NOT_FOUND, a file whose size differs from the theme is MOTECH_ERR_FORMAT.
 *            Nothing is substituted and nothing is returned on failure.
 */
int UI_AssetsLoad(const MoTechVfs *vfs, const MwuiTheme *theme, UI_Assets **out);

/**
 * Wraps pictures the caller owns.
 * @behavior Builds assets over borrowed images, one per skin and the font atlas. Used by tests and by a host that decodes
 *           the pictures itself.
 * @invariant The images outlive the assets. UI_AssetsFree frees nothing but the assets. A skin with no pixels is
 *            MOTECH_ERR_NOT_FOUND.
 */
int UI_AssetsBorrow(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *font_atlas, UI_Assets **out);

/**
 * Releases the pictures.
 * @behavior Frees every pixel buffer.
 * @invariant Safe on nullptr.
 */
void UI_AssetsFree(UI_Assets *assets);

/**
 * The image of a skin.
 * @behavior Returns the decoded image of the skin, or nullptr for MWUI_SKIN_NONE and an id out of range.
 * @invariant The image lives as long as the assets.
 */
const MoTechImage *UI_AssetsSkin(const UI_Assets *assets, MwuiSkin skin);

/**
 * The font of the atlas.
 * @behavior Returns the font bound to the atlas.
 * @invariant The font lives as long as the assets.
 */
const UI_Font *UI_AssetsFont(const UI_Assets *assets);

#endif

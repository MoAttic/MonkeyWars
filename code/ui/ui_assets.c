/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_assets.c
 * @brief Loads the menu skins, the font atlas and the named images through Pack_ImageLoad.
 */
#include "ui_assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_texture.h"
#include "steel_caps.h"

/** The integer scale a steel cap is composed at before the renderer fits it to its box. */
enum { CAP_IMAGE_SCALE = 4 };

typedef struct ImageSlot {
    char key[UI_ASSETS_KEY_MAX];
    Pack_Image pixels;
    uint8_t *composed;
    MoTechImage image;
} ImageSlot;

struct UI_Assets {
    Pack_Image skin_pixels[MWUI_SKIN_COUNT];
    MoTechImage skin[MWUI_SKIN_COUNT];
    Pack_Image font_pixels;
    MoTechImage font_image;
    UI_Font font;
    Pack_Image art_pixels[UI_ART_COUNT];
    MoTechImage art[UI_ART_COUNT];
    ImageSlot images[UI_ASSETS_MAX_IMAGES];
    int image_count;
};

/**
 * Finds the slot of a key.
 * @param assets the assets
 * @param key the key
 * @return the slot, or nullptr when the key is not held
 */
static ImageSlot *slot_of(const UI_Assets *assets, const char *key)
{
    for (int i = 0; assets && key && i < assets->image_count; i++)
        if (strcmp(assets->images[i].key, key) == 0)
            return (ImageSlot *)&assets->images[i];
    return nullptr;
}

/**
 * Takes the next free slot for a key.
 * @param assets the assets
 * @param key the key
 * @param status receives MOTECH_OK or the refusal
 * @return the fresh slot, or nullptr with the refusal in *status
 */
static ImageSlot *slot_take(UI_Assets *assets, const char *key, int *status)
{
    if (!key || !key[0] || strlen(key) >= (size_t)UI_ASSETS_KEY_MAX) {
        *status = MOTECH_ERR_INVALID;
        return nullptr;
    }
    if (slot_of(assets, key)) {
        *status = MOTECH_ERR_EXISTS;
        return nullptr;
    }
    if (assets->image_count >= UI_ASSETS_MAX_IMAGES) {
        *status = MOTECH_ERR_NOMEM;
        return nullptr;
    }
    ImageSlot *slot = &assets->images[assets->image_count];
    memset(slot, 0, sizeof *slot);
    snprintf(slot->key, sizeof slot->key, "%s", key);
    *status = MOTECH_OK;
    return slot;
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
        Pack_ImageFree(&assets->skin_pixels[i]);
    Pack_ImageFree(&assets->font_pixels);
    for (int i = 0; i < UI_ART_COUNT; i++)
        Pack_ImageFree(&assets->art_pixels[i]);
    for (int i = 0; i < assets->image_count; i++) {
        Pack_ImageFree(&assets->images[i].pixels);
        free(assets->images[i].composed);
    }
    free(assets);
}

/**
 * Reads and decodes the PNG of each skin of the theme and the font atlas through Pack_ImageLoad.
 * @param vfs the vfs
 * @param theme the theme
 * @param out the out
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsLoad(MoTechVfs *vfs, const MwuiTheme *theme, UI_Assets **out)
{
    if (!vfs || !theme || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    UI_Assets *assets = calloc(1, sizeof *assets);
    if (!assets)
        return MOTECH_ERR_NOMEM;
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        int status = Pack_ImageLoad(vfs, spec->pack_path, &assets->skin_pixels[i]);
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
    uint8_t widths[UI_FONT_COUNT];
    int status = Pack_ImageLoad(vfs, UI_FONT_PATH, &assets->font_pixels);
    if (status == MOTECH_OK)
        status = UI_AssetsFontWidths(vfs, widths);
    if (status == MOTECH_OK) {
        assets->font_image = (MoTechImage){assets->font_pixels.width, assets->font_pixels.height, assets->font_pixels.rgba};
        status = UI_FontInit(&assets->font, &assets->font_image, widths);
    }
    static const char *const art_path[UI_ART_COUNT] = {UI_ART_ROCK_PATH, UI_ART_ROCK_INSET_PATH};
    for (int i = 0; status == MOTECH_OK && i < UI_ART_COUNT; i++) {
        status = Pack_ImageLoad(vfs, art_path[i], &assets->art_pixels[i]);
        if (status == MOTECH_OK)
            assets->art[i] = (MoTechImage){assets->art_pixels[i].width, assets->art_pixels[i].height,
                                           assets->art_pixels[i].rgba};
    }
    if (status != MOTECH_OK) {
        UI_AssetsFree(assets);
        return status;
    }
    *out = assets;
    return MOTECH_OK;
}

/**
 * Reads UI_FONT_WIDTHS_PATH through the VFS into widths.
 * @param vfs the vfs
 * @param widths receives UI_FONT_COUNT bytes on success
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsFontWidths(MoTechVfs *vfs, uint8_t widths[UI_FONT_COUNT])
{
    if (!vfs || !widths)
        return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, UI_FONT_WIDTHS_PATH, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    const bool whole = size == UI_FONT_COUNT;
    if (whole)
        memcpy(widths, bytes, UI_FONT_COUNT);
    motech_vfs_free(bytes);
    return whole ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Builds assets over borrowed images, one per skin, the font atlas with its glyph widths and one per wallpaper art. Used
 * by tests and by a host that decodes the pictures itself. The images must outlive the assets.
 * @param skins the skins
 * @param font_atlas the font atlas
 * @param font_widths the inked columns of each character
 * @param art the wallpaper images
 * @param out the out
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsBorrow(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *font_atlas,
                    const uint8_t font_widths[UI_FONT_COUNT], const MoTechImage art[UI_ART_COUNT], UI_Assets **out)
{
    if (!skins || !font_atlas || !font_widths || !art || !out)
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
    for (int i = 0; i < UI_ART_COUNT; i++) {
        if (!art[i].rgba) {
            free(assets);
            return MOTECH_ERR_NOT_FOUND;
        }
        assets->art[i] = art[i];
    }
    assets->font_image = *font_atlas;
    const int status = UI_FontInit(&assets->font, &assets->font_image, font_widths);
    if (status != MOTECH_OK) {
        free(assets);
        return status;
    }
    *out = assets;
    return MOTECH_OK;
}

/**
 * Makes a borrowed image the one MWUI_IMAGE nodes of a key draw.
 * @param assets the assets
 * @param key the key
 * @param image the image, which outlives the assets
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsAddImage(UI_Assets *assets, const char *key, const MoTechImage *image)
{
    if (!assets || !image || !image->rgba || image->width == 0 || image->height == 0)
        return MOTECH_ERR_INVALID;
    int status;
    ImageSlot *slot = slot_take(assets, key, &status);
    if (!slot)
        return status;
    slot->image = *image;
    assets->image_count++;
    return MOTECH_OK;
}

/**
 * Composes the picture of a steel cap key into a slot.
 * @param slot the slot
 * @param key the "cap/" key
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for a cap the pack lacks
 */
static int compose_cap(ImageSlot *slot, const char *key)
{
    SteelCap cap;
    int w, h;
    if (steel_cap_from_key(key, &cap) != 0)
        return MOTECH_ERR_NOT_FOUND;
    steel_cap_size(&cap, &w, &h);
    const int px_w = w * CAP_IMAGE_SCALE, px_h = h * CAP_IMAGE_SCALE;
    slot->composed = calloc((size_t)px_w * (size_t)px_h, 4);
    if (!slot->composed)
        return MOTECH_ERR_NOMEM;
    steel_cap_render(&cap, slot->composed, px_w, CAP_IMAGE_SCALE);
    slot->image = (MoTechImage){(uint32_t)px_w, (uint32_t)px_h, slot->composed};
    return MOTECH_OK;
}

/**
 * Loads one image key that is not held yet.
 * @param assets the assets
 * @param vfs the vfs
 * @param key the key
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int load_key(UI_Assets *assets, MoTechVfs *vfs, const char *key)
{
    int status;
    ImageSlot *slot = slot_take(assets, key, &status);
    if (!slot)
        return status;
    if (strncmp(key, "cap/", 4) == 0) {
        status = compose_cap(slot, key);
    } else if (!vfs) {
        status = MOTECH_ERR_NOT_FOUND;
    } else {
        char path[96];
        if (snprintf(path, sizeof path, "images/ui/%s.png", key) >= (int)sizeof path)
            return MOTECH_ERR_INVALID;
        status = Pack_ImageLoad(vfs, path, &slot->pixels);
        if (status == MOTECH_OK)
            slot->image = (MoTechImage){slot->pixels.width, slot->pixels.height, slot->pixels.rgba};
    }
    if (status != MOTECH_OK) {
        fprintf(stderr, "ui assets: image key %s refused, status %d, vfs %s\n", key, status, vfs ? "mounted" : "missing");
        Pack_ImageFree(&slot->pixels);
        free(slot->composed);
        return status;
    }
    assets->image_count++;
    return MOTECH_OK;
}

/**
 * Walks a tree and loads each image key it names.
 * @param assets the assets
 * @param vfs the vfs
 * @param node the node
 * @param depth the depth below the root
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int prepare_node(UI_Assets *assets, MoTechVfs *vfs, const MwuiNode *node, int depth)
{
    if (depth > 32)
        return MOTECH_ERR_CONTRACT;
    if (node->kind == MWUI_IMAGE) {
        if (!node->text_key)
            return MOTECH_ERR_INVALID;
        if (!slot_of(assets, node->text_key)) {
            const int status = load_key(assets, vfs, node->text_key);
            if (status != MOTECH_OK)
                return status;
        }
    }
    for (int i = 0; i < node->child_count; i++) {
        const int status = prepare_node(assets, vfs, &node->children[i], depth + 1);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Loads every image a tree names.
 * @param assets the assets
 * @param vfs the vfs, which may be nullptr when every key is held already
 * @param root the tree
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsPrepare(UI_Assets *assets, MoTechVfs *vfs, const MwuiNode *root)
{
    if (!assets || !root)
        return MOTECH_ERR_INVALID;
    return prepare_node(assets, vfs, root, 0);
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
 * Returns the image an MWUI_IMAGE node of a key draws.
 * @param assets the assets
 * @param key the key
 * @return the pointer, or nullptr when the key is not held
 */
const MoTechImage *UI_AssetsImage(const UI_Assets *assets, const char *key)
{
    const ImageSlot *slot = slot_of(assets, key);
    return slot ? &slot->image : nullptr;
}

/**
 * Returns a wallpaper image.
 * @param assets the assets
 * @param which the art
 * @return the pointer, or nullptr for no assets or an art out of range
 */
const MoTechImage *UI_AssetsBackdrop(const UI_Assets *assets, UI_AssetsArt which)
{
    if (!assets || which < 0 || which >= UI_ART_COUNT)
        return nullptr;
    return &assets->art[which];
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

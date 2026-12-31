/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_ASSETS_H
#define UI_ASSETS_H

#include "motech/pack.h"
#include "motech/render.h"
#include "mwui_menu.h"
#include "mwui_theme.h"
#include "ui_text.h"

/**
 * @module The pictures a menu draws: one PNG per skin of the theme, the font atlas and the images the screens name, read
 * through the VFS by Pack_ImageLoad.
 */

/** The pack paths of Sprite 2, the bold menu font: its atlas and the inked columns of each character. */
#define UI_HUD_FONT_PATH "fonts/hud_font.png"
#define UI_HUD_FONT_WIDTHS_PATH "data/ui_hud_font_widths.bin"

/** The pack path of the normal bank of the menu font: Font 0 of the menu resource archive. */
#define UI_FONT_PATH "fonts/menu_font.png"

/** The pack path format of the style banks 1 and up of the menu font, taking the bank number. */
#define UI_FONT_BANK_PATH_FORMAT "fonts/menu_font_%u.png"

/** The pack path of the archive metrics of the menu font, UI_FONT_METRICS_BYTES long. */
#define UI_FONT_METRICS_PATH "data/ui_menu_font.bin"

/** The thin title prompt font exported from menu archive Font 1: its normal bank. */
#define UI_PROMPT_FONT_PATH "fonts/prompt_font.png"

/** The pack path format of the style banks 1 and up of the prompt font. */
#define UI_PROMPT_FONT_BANK_PATH_FORMAT "fonts/prompt_font_%u.png"

/** The pack path of the archive metrics of the prompt font. */
#define UI_PROMPT_FONT_METRICS_PATH "data/ui_prompt_font.bin"

/** The pack path of the rock wallpaper. */
#define UI_ART_ROCK_PATH "textures/ui/rock.png"

/** The pack path of the rock inset. */
#define UI_ART_ROCK_INSET_PATH "textures/ui/rock_inset.png"

struct Pack_Image; /* assets/pack_texture.h */

/** The wallpaper images a backdrop draws. */
typedef enum { UI_ART_ROCK = 0, UI_ART_ROCK_INSET, UI_ART_COUNT } UI_AssetsArt;

/** The portraits of pack characters one asset set keeps loaded: five pages of character select and the seats of a match. One
 * more takes the place of the one that no tree named for the longest time. */
constexpr int UI_ASSETS_PORTRAITS = 128;
/** The plans of pack arenas the arena page keeps in one asset set. */
constexpr int UI_ASSETS_PLANS = 12;
/** The flat badges of the awards beside the medals of the cartridge, two for each award, and the light behind a new one. */
constexpr int UI_ASSETS_AWARDS = 512;
/** The engraved weapons of the program. */
constexpr int UI_ASSETS_WEAPONS = 24;
/** The most images, beyond the skins and the font, one asset set holds: the 201 pictures of the menu archive, the port's, the
 * portraits, the plans, the badges, the engraved weapons, the totem and the shades of UI_ShadeCompose and
 * GlassShade_Compose. */
constexpr int UI_ASSETS_MAX_IMAGES = 256 + UI_ASSETS_PORTRAITS + UI_ASSETS_PLANS + UI_ASSETS_AWARDS + UI_ASSETS_WEAPONS + 20;

/** The longest image key, with its NUL. */
constexpr int UI_ASSETS_KEY_MAX = 64;

/* The most lines of an ink. The sprites of the cartridge are finer than its 240 line menus, so a taller one is halved until it is as
 * soft as the letters beside it. The cursor of character select, the tallest shape the menus bring themselves, stays as it is. */
constexpr uint32_t UI_ASSETS_INK_LINES = 34;

/** The key of the veiled totem, which every set holds from the start. */
#define UI_ASSETS_TOTEM_KEY "builtin/veiled_totem"
/** The key of the question mark of a random arena, which every set holds too. */
#define UI_ASSETS_RANDOM_KEY "builtin/random_mark"

/**
 * The loaded pictures.
 * @behavior Owns the decoded skins, the font atlas and the font bound to it, and the images the screens named.
 * @invariant Every skin of the theme is loaded and has the size the theme names, or the load failed.
 */
typedef struct UI_Assets UI_Assets;

/**
 * Loads every picture of the theme.
 * @behavior Reads and decodes the PNG of each skin of the theme, every style bank of the menu font and of the prompt font
 *           with their archive metrics, and the two wallpaper images through the VFS.
 * @invariant A missing file is MOTECH_ERR_NOT_FOUND, a file whose size differs from the theme or whose metrics break their
 *            invariant is MOTECH_ERR_FORMAT. Nothing is substituted and nothing is returned on failure, so a pack without
 *            the archive menu font refuses to boot the UI.
 */
int UI_AssetsLoad(MoTechVfs *vfs, const MwuiTheme *theme, UI_Assets **out);

/**
 * Reads the archive metrics of a font.
 * @behavior Reads the file at path through the VFS and decodes it with UI_FontMetricsDecode.
 * @invariant A missing file is MOTECH_ERR_NOT_FOUND. A file that is not exactly UI_FONT_METRICS_BYTES, or holds a bad bank
 *            count or line height, is MOTECH_ERR_FORMAT. Nothing is written to out on failure.
 */
int UI_AssetsFontMetrics(MoTechVfs *vfs, const char *path, UI_FontMetrics *out);

/**
 * Wraps pictures the caller owns.
 * @behavior Builds assets over borrowed images, one per skin and one per wallpaper art, and over a copy of the plain font
 *           bank atlases with their gutters and archive metrics. Used by tests and by a host that decodes the pictures
 *           itself. It has no prompt font, so UI_AssetsPromptFont answers the menu font.
 * @invariant The skins and the art outlive the assets. UI_AssetsFree frees none of the images of the caller. A skin or art
 *            with no pixels is MOTECH_ERR_NOT_FOUND.
 */
int UI_AssetsBorrow(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *const font_banks[],
                    const UI_FontMetrics *font_metrics, const MoTechImage art[UI_ART_COUNT], UI_Assets **out);

/**
 * Adds a borrowed image under a key.
 * @behavior Makes the image the one MWUI_IMAGE nodes of that key draw.
 * @invariant The image outlives the assets. A second add of one key is MOTECH_ERR_EXISTS, a full set is
 *            MOTECH_ERR_NOMEM, a key that is empty or too long, or an image with no pixels, is MOTECH_ERR_INVALID.
 */
int UI_AssetsAddImage(UI_Assets *assets, const char *key, const MoTechImage *image);

/**
 * Lets an image go.
 * @behavior Forgets the key, and frees the pixels when the assets loaded them.
 * @invariant MOTECH_ERR_NOT_FOUND for a key that is not held, MOTECH_ERR_INVALID with no assets or no key. No tree on a layer
 *            may name the key.
 */
int UI_AssetsRemoveImage(UI_Assets *assets, const char *key);

/**
 * Gives the clear texels of a picture the colour of the picture beside them.
 * @behavior The archive keys its clear texels with a bright green, which a linear filter draws as a fringe along every edge.
 *           Each clear texel next to an inked one takes the mean colour of those, every other one turns black, and all of them
 *           stay clear.
 * @param rgba The picture, 4 bytes a texel, changed in place.
 * @param width Its width.
 * @param height Its height.
 */
void UI_AssetsEdgeFill(uint8_t *rgba, uint32_t width, uint32_t height);

/**
 * Turns a picture into its ink: white all over, as solid as the picture had its brightest colour there. The soft edge of a shape
 * that darkens stays soft, and a glow of another hue goes nearly clear, because it lacks a part of that colour. A picture taller than
 * UI_ASSETS_INK_LINES is halved until it is not.
 * @param picture The picture, changed in place.
 */
void UI_AssetsInk(struct Pack_Image *picture);

/**
 * Turns the icon of a pack weapon into the shape a steel tile has cut into it: white all over. An icon that stands free keeps its
 * outline, whatever its colours, and one with no clear texel is taken as an ink. It is halved as an ink is.
 * @param picture The picture, changed in place.
 */
void UI_AssetsEtch(struct Pack_Image *picture);

/**
 * Loads every image a tree names.
 * @behavior Walks the tree. An MWUI_IMAGE node whose key is not held yet is read as images/ui/<key>.png through the VFS
 *           and its clear texels filled by UI_AssetsEdgeFill.
 *           The openings of a console are sealed too (console_steel.h). A "cap/" key is only checked against the steel cap
 *           pack: the scene draws it from the pack's sheet and the assets never hold it. An
 *           "icon/<number>" key is the portrait of a pack character. At most UI_ASSETS_PORTRAITS of them stay loaded, and
 *           none that this tree names is dropped. A portrait that does not decode hides its character with the reason and
 *           leaves a clear picture. An "ink/<path>" key is the shape in textures/<path>.png that UI_AssetsInk leaves, for a
 *           node to draw through a colour of its own. An "etch/<number>" key is the picture of a pack weapon as UI_AssetsEtch
 *           leaves it. It counts as a portrait. A "plain/<console>" key is the picture of a console with its strap painted out
 *           (console_strap.h), made from the one the set holds or loads for it.
 * @invariant A missing image is MOTECH_ERR_NOT_FOUND and nothing is substituted. The VFS may be nullptr only when every
 *            key is held already.
 */
int UI_AssetsPrepare(UI_Assets *assets, MoTechVfs *vfs, const MwuiNode *root);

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
 * Two neighbouring sweep pictures taken apart: the black both hold, the black only the later one holds and the black only the
 * earlier one holds. No texel is in both of the last two.
 * @behavior Drawn over one another at shares 1, t and 1 - t they cover exactly as much as the two pictures mixed at t.
 * @invariant The three have the size of the pictures.
 */
typedef struct UI_SweepBlend {
    MoTechImage shared, arriving, leaving;
} UI_SweepBlend;

/**
 * The blend of a sweep picture into the next one.
 * @behavior Returns it for a picture under MENU_SWEEP_SOLID - 1, once a tree with a sweep was prepared.
 * @invariant The images live as long as the assets. nullptr before that, and for any other picture.
 */
const UI_SweepBlend *UI_AssetsSweepBlend(const UI_Assets *assets, int picture);

/**
 * The image of a key.
 * @behavior Returns the image an MWUI_IMAGE node of that key draws, or nullptr when the key is not held.
 * @invariant The image lives until the next change of the images.
 */
const MoTechImage *UI_AssetsImage(const UI_Assets *assets, const char *key);

/**
 * A wallpaper image.
 * @behavior Returns the rock or the rock inset image.
 * @invariant The image lives as long as the assets. nullptr for a missing assets or an art out of range.
 */
const MoTechImage *UI_AssetsBackdrop(const UI_Assets *assets, UI_AssetsArt which);

/**
 * The healed stone every rock screen shares: the rock, enlarged, with its inset patched in and its grain smoothed.
 * @behavior Returns the single rock image ready to sample with linear filtering. menu_rock.h holds the healing.
 * @invariant The image lives as long as the assets. nullptr when assets is missing.
 */
const MoTechImage *UI_AssetsRock(const UI_Assets *assets);

/**
 * The title vignette texture: the fades to black at the head and the foot of the original's title.
 * @behavior Returns the precomputed black-alpha vignette covering the title rock under linear filtering.
 * @invariant The image lives as long as the assets. nullptr when assets is missing.
 */
const MoTechImage *UI_AssetsVignette(const UI_Assets *assets);

/**
 * The thin title prompt font.
 * @behavior Returns the archive Font 1 of a loaded set, and the menu font for a set built by UI_AssetsBorrow.
 */
const UI_Font *UI_AssetsPromptFont(const UI_Assets *assets);

/**
 * Sprite 2, the bold menu font of the boot screens, without its colour.
 * @behavior Returns Sprite 2 of a loaded set, and the menu font for a set built by UI_AssetsBorrow.
 */
const UI_Font *UI_AssetsHudFont(const UI_Assets *assets);

/**
 * The menu font.
 * @behavior Returns the archive Font 0 bound to its style banks.
 * @invariant The font lives as long as the assets.
 */
const UI_Font *UI_AssetsFont(const UI_Assets *assets);

/**
 * The menu font as white ink.
 * @behavior Returns Font 0 with one bank: every glyph white, its shade kept as alpha, so a line shows the exact tint it is
 *           drawn with.
 * @invariant The font lives as long as the assets. nullptr when assets is missing.
 */
const UI_Font *UI_AssetsInkFont(const UI_Assets *assets);

#endif

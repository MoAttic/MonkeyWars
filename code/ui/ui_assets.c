/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_assets.c
 * @brief Loads the menu skins, the font atlas and the named images through Pack_ImageLoad.
 */
#include "ui_assets.h"
#include "menu_transition.h"
#include "glass_shade.h"
#include "ui_shade.h"
#include "archive_art.h"
#include "ui/screens/console_steel.h"
#include "ui/screens/console_strap.h"
#include "assets/pack_arsenal.h"

#include <math.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "assets/pack_cast.h"
#include "assets/pack_texture.h"
#include "qcommon/com_curves.h"
#include "qcommon/com_hash.h"
#include "qcommon/com_opaque.h"
#include "renderer/r_glyph_atlas.h"
#include "menu_rock.h"
#include "sys/sys_boot_bar.h"
#include "steel_caps.h"

/** Where the 67x73 rock inset sits inside the 284x183 rock. */
enum { ROCK_INSET_X = 18, ROCK_INSET_Y = 110 };
/** Size of the smooth continuous title vignette texture sampled with linear filtering. */
enum { VIGNETTE_W = 256, VIGNETTE_H = 144 };

typedef struct ImageSlot {
    char key[UI_ASSETS_KEY_MAX];
    Pack_Image pixels;
    uint8_t *composed;
    MoTechImage image;
    uint32_t used; /* the turn of the last tree that named it */
} ImageSlot;

/** The atlases of a font, one per bank, with the gutters its glyphs are drawn through. */
typedef struct FontBanks {
    R_GlyphAtlas atlas[UI_FONT_BANKS_MAX];
    MoTechImage image[UI_FONT_BANKS_MAX];
} FontBanks;

/** The pairs of neighbouring sweep pictures. */
enum { SWEEP_PAIRS = MENU_SWEEP_SOLID - 1 };

struct UI_Assets {
    Pack_Image skin_pixels[MWUI_SKIN_COUNT];
    MoTechImage skin[MWUI_SKIN_COUNT];
    FontBanks font_banks;
    UI_Font font;
    FontBanks prompt_banks;
    UI_Font prompt_font;
    bool has_prompt_font;
    FontBanks hud_banks; /* Sprite 2 without its colour */
    UI_Font hud_font;
    bool has_hud_font;
    uint8_t *ink_rgba;
    MoTechImage ink_image;
    UI_Font ink_font;
    Pack_Image art_pixels[UI_ART_COUNT];
    MoTechImage art[UI_ART_COUNT];
    uint8_t *rock_rgba;
    MoTechImage rock_image;
    uint8_t *vignette_rgba;
    MoTechImage vignette_image;
    uint8_t *sweep_rgba; /* the pixels of every image of sweep_blend, nullptr until they are built */
    UI_SweepBlend sweep_blend[SWEEP_PAIRS];
    ImageSlot images[UI_ASSETS_MAX_IMAGES];
    uint32_t image_hashes[UI_ASSETS_MAX_IMAGES]; /* of the key of each slot, side by side for the search */
    int image_count;
    uint32_t turn; /* counts the trees prepared */
};

/**
 * Finds the slot of a key. A frame asks for hundreds of pictures, so only a slot of the same hash has its key compared.
 * @param assets the assets
 * @param key the key
 * @return the slot, or nullptr when the key is not held
 */
static ImageSlot *slot_of(const UI_Assets *assets, const char *key)
{
    if (!assets || !key)
        return nullptr;
    const uint32_t hash = Com_Fnv32Bytes(COM_FNV32_OFFSET, key, strlen(key));
    for (int i = 0; i < assets->image_count; i++)
        if (assets->image_hashes[i] == hash && strcmp(assets->images[i].key, key) == 0)
            return Com_Opaque(&assets->images[i]);
    return nullptr;
}

/**
 * Frees a slot. The last slot takes its place.
 * @param assets the assets
 * @param slot one of their slots
 */
static void slot_drop(UI_Assets *assets, ImageSlot *slot)
{
    Pack_ImageFree(&slot->pixels);
    free(slot->composed);
    ImageSlot *last = &assets->images[--assets->image_count];
    if (slot != last) {
        *slot = *last;
        assets->image_hashes[slot - assets->images] = assets->image_hashes[assets->image_count];
    }
    memset(last, 0, sizeof *last);
}

/**
 * Tells whether a key names the shape of a pack weapon that is cut into steel.
 * @param key the key
 * @return true for "etch/" and a number
 */
static bool is_etched(const char *key)
{
    return strncmp(key, "etch/", 5) == 0;
}

/**
 * Tells whether a key names a picture of a pack weapon.
 * @param key the key
 * @return true for "arms/" or "etch/" and a number
 */
static bool is_arms(const char *key)
{
    return strncmp(key, "arms/", 5) == 0 || is_etched(key);
}

/** What the key of the picture of a pack level starts with. */
static const char k_level[] = "level/";

/**
 * Tells whether a key names the picture of a pack level.
 * @param key the key
 * @return true for "level/" and a number
 */
static bool is_level(const char *key)
{
    return strncmp(key, k_level, sizeof k_level - 1) == 0;
}

/**
 * Finds the picture of a pack level by its number.
 * @param key a level key
 * @return the pack path, nullptr for a number that names no pack level
 */
static const char *level_picture(const char *key)
{
    char *end = nullptr;
    const unsigned long number = strtoul(key + sizeof k_level - 1, &end, 10);
    for (size_t p = 0; *end == '\0' && p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        for (size_t i = 0; i < pack->arena_count; ++i)
            if (pack->arenas[i].level == number)
                return pack->arenas[i].portrait;
    }
    return nullptr;
}

/**
 * Tells whether a key names a picture of a pack, which is loaded on demand and leaves again.
 * @param key the key
 * @return true for "icon/", "arms/", "etch/" or "level/" and a number
 */
static bool is_portrait(const char *key)
{
    return strncmp(key, "icon/", 5) == 0 || is_arms(key) || is_level(key);
}

/** What the key of an ink starts with. */
static const char k_ink[] = "ink/";

/**
 * Tells whether a key names an ink.
 * @param key the key
 * @return true for "ink/" and a path under textures
 */
static bool is_ink(const char *key)
{
    return strncmp(key, k_ink, sizeof k_ink - 1) == 0;
}

/** A picture made from that of a console: what its key starts with, before the key of the console, and what makes it in place. */
typedef struct ConsolePaint {
    const char *prefix;
    void (*paint)(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side);
} ConsolePaint;

/** The console with its strap painted out, the warm steel of its strap, and the edge its drawer leaves. */
static const ConsolePaint k_paints[] = {{"plain/", ConsoleStrap_Plain}, {"warm/", ConsoleStrap_Heat}, {"rest/", ConsoleSteel_Join}};

/**
 * Finds how the picture of a key is made from that of a console.
 * @param key the key
 * @return the way, nullptr for a key with a picture of its own
 */
static const ConsolePaint *paint_of(const char *key)
{
    for (size_t i = 0; i < sizeof k_paints / sizeof k_paints[0]; ++i)
        if (strncmp(key, k_paints[i].prefix, strlen(k_paints[i].prefix)) == 0)
            return &k_paints[i];
    return nullptr;
}

/**
 * Makes room for one more loaded portrait. The one that no tree named for the longest time leaves. One the tree of this turn
 * names stays, so a tree of more portraits than the bound finds the slots full.
 * @param assets the assets
 */
static void portrait_room(UI_Assets *assets)
{
    int loaded = 0;
    ImageSlot *oldest = nullptr;
    for (int i = 0; i < assets->image_count; i++) {
        ImageSlot *slot = &assets->images[i];
        if (!is_portrait(slot->key) || !slot->pixels.rgba)
            continue;
        ++loaded;
        const bool older = !oldest || assets->turn - slot->used > assets->turn - oldest->used;
        if (slot->used != assets->turn && older)
            oldest = slot;
    }
    if (loaded >= UI_ASSETS_PORTRAITS && oldest)
        slot_drop(assets, oldest);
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
    memcpy(slot->key, key, strlen(key) + 1);
    assets->image_hashes[assets->image_count] = Com_Fnv32Bytes(COM_FNV32_OFFSET, key, strlen(key));
    slot->used = assets->turn;
    *status = MOTECH_OK;
    return slot;
}

/**
 * Checks a borrowed image the loader is about to keep.
 * @param image the image
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for no pixels, or MOTECH_ERR_FORMAT for a side above what the renderer takes or
 *         a byte size a size_t cannot hold
 */
static int borrowed_check(const MoTechImage *image)
{
    if (!image->rgba || image->width == 0 || image->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    if (image->width > MOTECH_RENDER_MAX_DIMENSION || image->height > MOTECH_RENDER_MAX_DIMENSION ||
        image->width > SIZE_MAX / 4u / image->height)
        return MOTECH_ERR_FORMAT;
    return MOTECH_OK;
}

/**
 * Generates the title vignette texture: the fades to black at the head and the foot of the original's title picture. Measured
 * on that picture against the bare stone, in shares of its height. The stone between them keeps all of its light, and nothing
 * fades toward the sides.
 */
static int build_vignette(UI_Assets *assets)
{
    const float head_black = 0.033f, head_full = 0.308f;
    const float foot_full = 0.726f, foot_black = 0.977f;
    uint8_t *rgba = calloc((size_t)VIGNETTE_W * (size_t)VIGNETTE_H, 4u);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    for (int y = 0; y < VIGNETTE_H; ++y) {
        const float at = ((float)y + 0.5f) / (float)VIGNETTE_H;
        const float head = fminf(fmaxf((at - head_black) / (head_full - head_black), 0.0f), 1.0f);
        const float foot = fminf(fmaxf((foot_black - at) / (foot_black - foot_full), 0.0f), 1.0f);
        const uint8_t alpha = (uint8_t)lroundf(255.0f * (1.0f - Com_Smoothstep(head) * Com_Smoothstep(foot)));
        for (int x = 0; x < VIGNETTE_W; ++x)
            rgba[((size_t)y * (size_t)VIGNETTE_W + (size_t)x) * 4u + 3u] = alpha;
    }
    assets->vignette_rgba = rgba;
    assets->vignette_image = (MoTechImage){VIGNETTE_W, VIGNETTE_H, rgba};
    return MOTECH_OK;
}

/**
 * Places the inset on the rock, cut to what the rock holds.
 * @param rock the rock
 * @param inset the patch, whose corner lies on the rock
 * @param ox the column of its corner
 * @param oy the row of its corner
 * @return the rectangle it covers
 */
static MenuRockPatch inset_patch(const MoTechImage *rock, const MoTechImage *inset, int ox, int oy)
{
    const uint32_t cw = inset->width < rock->width - (uint32_t)ox ? inset->width : rock->width - (uint32_t)ox;
    const uint32_t ch = inset->height < rock->height - (uint32_t)oy ? inset->height : rock->height - (uint32_t)oy;
    return (MenuRockPatch){ox, oy, ox + (int)cw, oy + (int)ch};
}

/**
 * Lays the opaque texels of the inset over the rock.
 * @param rgba the rock's pixels
 * @param rock the rock
 * @param inset the patch
 * @param patch where it goes, cut to the rock
 */
static void stamp_inset(uint8_t *rgba, const MoTechImage *rock, const MoTechImage *inset, MenuRockPatch patch)
{
    const uint32_t cw = (uint32_t)(patch.x1 - patch.x0), ch = (uint32_t)(patch.y1 - patch.y0);
    for (uint32_t y = 0; y < ch; ++y) {
        for (uint32_t x = 0; x < cw; ++x) {
            const uint8_t *sp = inset->rgba + ((size_t)y * inset->width + x) * 4u;
            uint8_t *dp = rgba + ((size_t)((uint32_t)patch.y0 + y) * rock->width + ((uint32_t)patch.x0 + x)) * 4u;
            if (sp[3]) {
                dp[0] = sp[0];
                dp[1] = sp[1];
                dp[2] = sp[2];
                dp[3] = 255;
            }
        }
    }
}

/**
 * Composites the rock and its inset patch into the one healed stone, then builds the smooth vignette texture.
 * @param assets the assets, their wallpaper art set
 * @return MOTECH_OK or MOTECH_ERR_NOMEM
 */
static int build_backdrops(UI_Assets *assets)
{
    const MoTechImage *rock = &assets->art[UI_ART_ROCK];
    const MoTechImage *inset = &assets->art[UI_ART_ROCK_INSET];
    const size_t bytes = (size_t)rock->width * (size_t)rock->height * 4u;
    uint8_t *rgba = malloc(bytes);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    memcpy(rgba, rock->rgba, bytes);
    int status = MOTECH_OK;
    const bool subpatch = inset->width < rock->width || inset->height < rock->height;
    const int ox = subpatch ? ROCK_INSET_X : 0;
    const int oy = subpatch ? ROCK_INSET_Y : 0;
    const bool patched = inset->width > 0 && inset->height > 0;
    const bool inside = (uint32_t)ox < rock->width && (uint32_t)oy < rock->height;
    if (patched && inside) {
        const MenuRockPatch patch = inset_patch(rock, inset, ox, oy);
        stamp_inset(rgba, rock, inset, patch);
        if (subpatch)
            status = menu_rock_seam(rgba, (int)rock->width, (int)rock->height, patch);
    }
    /* The whole stone, inset included, heals as one picture, so the patch and the rock stay one stone. */
    if (status == MOTECH_OK)
        status = menu_rock_smooth(rgba, (int)rock->width, (int)rock->height);
    if (status != MOTECH_OK) {
        free(rgba);
        return status;
    }
    const int zoom = menu_rock_zoom((int)rock->width, (int)rock->height);
    if (zoom > 1) {
        uint8_t *large = menu_rock_enlarge(rgba, (int)rock->width, (int)rock->height, zoom);
        free(rgba);
        if (!large)
            return MOTECH_ERR_NOMEM;
        rgba = large;
    }
    assets->rock_rgba = rgba;
    assets->rock_image = (MoTechImage){rock->width * (uint32_t)zoom, rock->height * (uint32_t)zoom, rgba};
    return build_vignette(assets);
}

/**
 * Builds the ink of the menu font: its normal bank as a white picture whose alpha is the brightness of the glyph shade, so
 * a line drawn from it shows the exact tint it is given and its edges stay soft.
 * @param assets the assets, their menu font bound
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or the refusal of the font
 */
static int build_ink(UI_Assets *assets)
{
    const MoTechImage *bank = assets->font.banks[UI_FONT_STYLE_NORMAL];
    const size_t texels = (size_t)bank->width * (size_t)bank->height;
    uint8_t *rgba = malloc(texels * 4u);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    int brightest = 1;
    for (size_t i = 0; i < texels; ++i)
        for (size_t c = 0; c < 3; ++c)
            if (bank->rgba[4u * i + 3u] && bank->rgba[4u * i + c] > brightest)
                brightest = bank->rgba[4u * i + c];
    for (size_t i = 0; i < texels; ++i) {
        const uint8_t *px = bank->rgba + 4u * i;
        const int red_green = px[0] > px[1] ? px[0] : px[1];
        const int light = red_green > px[2] ? red_green : px[2];
        rgba[4u * i] = rgba[4u * i + 1u] = rgba[4u * i + 2u] = 255;
        rgba[4u * i + 3u] = (uint8_t)(px[3] * light / brightest);
    }
    assets->ink_rgba = rgba;
    assets->ink_image = (MoTechImage){bank->width, bank->height, rgba};
    UI_FontMetrics metrics = assets->font.metrics;
    metrics.bank_count = 1;
    return UI_FontInit(&assets->ink_font, &(const MoTechImage *){&assets->ink_image}, &metrics);
}

/**
 * Makes the shade pictures the wide pages draw and those of the glass panel, and holds them under their keys, so they are there with the
 * set.
 * @param assets the assets, which hold their backdrops and no image yet
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int build_shades(UI_Assets *assets)
{
    static const char *const wide[] = UI_SHADE_KEYS;
    static const char *const glass[] = GLASS_SHADE_KEYS;
    enum { WIDE = sizeof wide / sizeof wide[0], ALL = WIDE + sizeof glass / sizeof glass[0] };
    for (int i = 0; i < ALL; i++) {
        const char *key = i < WIDE ? wide[i] : glass[i - WIDE];
        int status;
        ImageSlot *slot = slot_take(assets, key, &status);
        if (!slot)
            return status;
        uint32_t width = 0, height = 0;
        status = i < WIDE ? UI_ShadeCompose(key, &slot->composed, &width, &height)
                          : GlassShade_Compose(key, UI_AssetsRock(assets), &slot->composed, &width, &height);
        if (status != MOTECH_OK)
            return status;
        slot->image = (MoTechImage){width, height, slot->composed};
        assets->image_count++;
    }
    return MOTECH_OK;
}

/**
 * Decodes the pictures of the program the menus draw and holds each under its key.
 * @param assets the assets
 * @param vfs the mounted layers, whose picture at its path takes the place of the program's own, or nullptr
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int hold_builtins(UI_Assets *assets, MoTechVfs *vfs)
{
    static const struct {
        const char *key, *path;
    } held[] = {{UI_ASSETS_TOTEM_KEY, BUILTIN_TOTEM_PICTURE}, {UI_ASSETS_RANDOM_KEY, BUILTIN_RANDOM_PICTURE}};
    for (size_t i = 0; i < sizeof held / sizeof held[0]; ++i) {
        int status;
        ImageSlot *slot = slot_take(assets, held[i].key, &status);
        if (!slot)
            return status;
        status = Builtin_ImageLoad(vfs, held[i].path, &slot->pixels);
        if (status != MOTECH_OK)
            return status;
        slot->image = (MoTechImage){slot->pixels.width, slot->pixels.height, slot->pixels.rgba};
        assets->image_count++;
    }
    return MOTECH_OK;
}

/**
 * Holds one bank of a font: a copy of its plain atlas with a gutter around each cell.
 * @param plain the atlas as a pack holds it
 * @param bank the bank
 * @param banks receives the atlas, whose pixels the caller frees
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int hold_bank(const MoTechImage *plain, unsigned bank, FontBanks *banks)
{
    static const R_GlyphGrid grid = {.columns = UI_FONT_COLUMNS, .rows = UI_FONT_ROWS, .gutter = UI_FONT_GUTTER};
    R_GlyphAtlas *atlas = &banks->atlas[bank];
    const int status = R_GlyphAtlasPad(plain->rgba, plain->width, plain->height, grid, atlas);
    if (status == MOTECH_OK)
        banks->image[bank] = (MoTechImage){atlas->width, atlas->height, atlas->rgba};
    return status;
}

/**
 * Binds a font to the banks held for it.
 * @param banks the banks, which outlive the font
 * @param metrics the archive record
 * @param font receives the bound font
 * @return MOTECH_OK or the refusal of the font
 */
static int bind_banks(const FontBanks *banks, const UI_FontMetrics *metrics, UI_Font *font)
{
    const MoTechImage *images[UI_FONT_BANKS_MAX];
    for (unsigned b = 0; b < UI_FONT_BANKS_MAX; b++)
        images[b] = &banks->image[b];
    return UI_FontInit(font, images, metrics);
}

/**
 * Holds a copy of the plain atlases a caller owns and binds a font to them.
 * @param plain the atlases, one per bank the metrics name
 * @param metrics the archive record
 * @param banks receives the copies
 * @param font receives the bound font
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing atlas, or the refusal of an atlas or the font
 */
static int copy_font(const MoTechImage *const plain[], const UI_FontMetrics *metrics, FontBanks *banks, UI_Font *font)
{
    if (metrics->bank_count > (int16_t)UI_FONT_BANKS_MAX)
        return MOTECH_ERR_FORMAT;
    for (int16_t b = 0; b < metrics->bank_count; b++) {
        const int status = plain[b] ? hold_bank(plain[b], (unsigned)b, banks) : MOTECH_ERR_INVALID;
        if (status != MOTECH_OK)
            return status;
    }
    return bind_banks(banks, metrics, font);
}

/**
 * Builds what a set derives from its loaded pictures and font: the backdrops, the ink, the shades and the program's own
 * pictures, in that order, stopping at the first refusal.
 * @param assets the assets, their art and menu font set
 * @param vfs the mounted layers, or nullptr
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int build_derived(UI_Assets *assets, MoTechVfs *vfs)
{
    int status = build_backdrops(assets);
    if (status == MOTECH_OK)
        status = build_ink(assets);
    if (status == MOTECH_OK)
        status = build_shades(assets);
    if (status == MOTECH_OK)
        status = hold_builtins(assets, vfs);
    return status;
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
    for (unsigned b = 0; b < UI_FONT_BANKS_MAX; b++) {
        free(assets->font_banks.atlas[b].rgba);
        free(assets->prompt_banks.atlas[b].rgba);
        free(assets->hud_banks.atlas[b].rgba);
    }
    for (int i = 0; i < UI_ART_COUNT; i++)
        Pack_ImageFree(&assets->art_pixels[i]);
    free(assets->rock_rgba);
    free(assets->vignette_rgba);
    free(assets->ink_rgba);
    free(assets->sweep_rgba);
    for (int i = 0; i < assets->image_count; i++) {
        Pack_ImageFree(&assets->images[i].pixels);
        free(assets->images[i].composed);
    }
    free(assets);
}

/**
 * Loads one archive font: its metrics file and one atlas per style bank, each held with its gutters. Bank 0 is at path, the
 * others by number.
 * @param vfs the vfs
 * @param path the pack path of bank 0
 * @param prompt whether it is the title prompt font, whose banks have paths of their own
 * @param metrics_path the pack path of the metrics file
 * @param banks receives the banks, whose pixels the caller frees
 * @param font receives the bound font
 * @return MOTECH_OK or a negative MoTechStatus, MOTECH_ERR_NOT_FOUND for a missing file
 */
static int load_font(MoTechVfs *vfs, const char *path, bool prompt, const char *metrics_path,
                     FontBanks *banks, UI_Font *font)
{
    UI_FontMetrics metrics;
    int status = UI_AssetsFontMetrics(vfs, metrics_path, &metrics);
    for (int16_t b = 0; status == MOTECH_OK && b < metrics.bank_count; b++) {
        char bank_path[96];
        int length;
        if (b == 0)
            length = snprintf(bank_path, sizeof bank_path, "%s", path);
        else if (prompt)
            length = snprintf(bank_path, sizeof bank_path, UI_PROMPT_FONT_BANK_PATH_FORMAT, (unsigned)b);
        else
            length = snprintf(bank_path, sizeof bank_path, UI_FONT_BANK_PATH_FORMAT, (unsigned)b);
        if (length < 0 || length >= (int)sizeof bank_path) {
            status = MOTECH_ERR_INVALID;
            break;
        }
        Pack_Image plain = {0};
        status = Pack_ImageLoad(vfs, bank_path, &plain);
        if (status == MOTECH_OK)
            status = hold_bank(&(const MoTechImage){plain.width, plain.height, plain.rgba}, (unsigned)b, banks);
        Pack_ImageFree(&plain);
    }
    return status == MOTECH_OK ? bind_banks(banks, &metrics, font) : status;
}

/**
 * Loads Sprite 2, the bold menu font, from the pack's HUD atlas and widths, without its colour.
 * @param vfs the vfs
 * @param assets the assets
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int load_hud_font(MoTechVfs *vfs, UI_Assets *assets)
{
    Pack_Image plain = {0};
    int status = Pack_ImageLoad(vfs, UI_HUD_FONT_PATH, &plain);
    if (status == MOTECH_OK)
        status = hold_bank(&(const MoTechImage){plain.width, plain.height, plain.rgba}, 0, &assets->hud_banks);
    Pack_ImageFree(&plain);
    if (status != MOTECH_OK)
        return status;
    void *bytes = nullptr;
    size_t size = 0;
    status = motech_vfs_read(vfs, UI_HUD_FONT_WIDTHS_PATH, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    UI_FontMetrics metrics = {.letter_spacing = SYS_BOOT_HUD_SPACING, .bank_count = 1};
    if (size == UI_FONT_COUNT) {
        memcpy(metrics.widths, bytes, UI_FONT_COUNT);
        metrics.widths[0] = SYS_BOOT_HUD_SPACE;
    }
    motech_vfs_free(bytes);
    if (size != UI_FONT_COUNT)
        return MOTECH_ERR_FORMAT;
    const R_GlyphAtlas *atlas = &assets->hud_banks.atlas[0];
    sys_boot_font_neutral(atlas->rgba, (size_t)atlas->width * atlas->height);
    metrics.line_height = (int16_t)(atlas->height / UI_FONT_ROWS - 2u * UI_FONT_GUTTER);
    status = bind_banks(&assets->hud_banks, &metrics, &assets->hud_font);
    assets->has_hud_font = status == MOTECH_OK;
    return status;
}

/**
 * Loads the PNG of each skin of the theme, which must have the size the theme gives it.
 * @param vfs the vfs
 * @param theme the theme
 * @param assets the assets
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int load_skins(MoTechVfs *vfs, const MwuiTheme *theme, UI_Assets *assets)
{
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        const int status = Pack_ImageLoad(vfs, spec->pack_path, &assets->skin_pixels[i]);
        if (status != MOTECH_OK)
            return status;
        const Pack_Image *pixels = &assets->skin_pixels[i];
        const bool sized = pixels->width == (uint32_t)spec->width && pixels->height == (uint32_t)spec->height;
        if (!sized)
            return MOTECH_ERR_FORMAT;
        assets->skin[i] = (MoTechImage){pixels->width, pixels->height, pixels->rgba};
    }
    return MOTECH_OK;
}

/**
 * Loads the wallpaper pictures.
 * @param vfs the vfs
 * @param assets the assets
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int load_art(MoTechVfs *vfs, UI_Assets *assets)
{
    static const char *const art_path[UI_ART_COUNT] = {UI_ART_ROCK_PATH, UI_ART_ROCK_INSET_PATH};
    for (int i = 0; i < UI_ART_COUNT; i++) {
        const int status = Pack_ImageLoad(vfs, art_path[i], &assets->art_pixels[i]);
        if (status != MOTECH_OK)
            return status;
        assets->art[i] = (MoTechImage){assets->art_pixels[i].width, assets->art_pixels[i].height,
                                       assets->art_pixels[i].rgba};
    }
    return MOTECH_OK;
}

/**
 * Reads and decodes the PNG of each skin of the theme and the font banks through Pack_ImageLoad.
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
    int status = load_skins(vfs, theme, assets);
    if (status == MOTECH_OK)
        status = load_font(vfs, UI_FONT_PATH, false, UI_FONT_METRICS_PATH, &assets->font_banks, &assets->font);
    if (status == MOTECH_OK) {
        /* The thin title prompt font, Archive Font 1, is as required as the menu font: a missing file fails the load. */
        status = load_font(vfs, UI_PROMPT_FONT_PATH, true, UI_PROMPT_FONT_METRICS_PATH,
                           &assets->prompt_banks, &assets->prompt_font);
        assets->has_prompt_font = status == MOTECH_OK;
    }
    if (status == MOTECH_OK)
        status = load_hud_font(vfs, assets);
    if (status == MOTECH_OK)
        status = load_art(vfs, assets);
    if (status == MOTECH_OK)
        status = build_derived(assets, vfs);
    if (status != MOTECH_OK) {
        UI_AssetsFree(assets);
        return status;
    }
    *out = assets;
    return MOTECH_OK;
}

/**
 * Reads a font metrics file through the VFS.
 * @param vfs the vfs
 * @param path the pack path of the file
 * @param out receives the record on success
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsFontMetrics(MoTechVfs *vfs, const char *path, UI_FontMetrics *out)
{
    if (!vfs || !path || !out)
        return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    const int decoded = UI_FontMetricsDecode(bytes, size, out);
    motech_vfs_free(bytes);
    return decoded;
}

/**
 * Builds assets over borrowed images, one per skin, the font banks with their archive metrics and one per wallpaper art.
 * Used by tests and by a host that decodes the pictures itself. The skins and the art must outlive the assets. The font
 * atlases are plain grids and are copied with their gutters.
 * @param skins the skins
 * @param font_banks the font atlases, one per bank the metrics name
 * @param font_metrics the archive record of the font
 * @param art the wallpaper images
 * @param out the out
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_AssetsBorrow(const MoTechImage skins[MWUI_SKIN_COUNT], const MoTechImage *const font_banks[],
                    const UI_FontMetrics *font_metrics, const MoTechImage art[UI_ART_COUNT], UI_Assets **out)
{
    const bool pictured = skins && art;
    const bool lettered = font_banks && font_metrics;
    if (!pictured || !lettered || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    UI_Assets *assets = calloc(1, sizeof *assets);
    if (!assets)
        return MOTECH_ERR_NOMEM;
    int status = MOTECH_OK;
    for (int i = MWUI_SKIN_NONE + 1; status == MOTECH_OK && i < MWUI_SKIN_COUNT; i++) {
        status = borrowed_check(&skins[i]);
        assets->skin[i] = skins[i];
    }
    for (int i = 0; status == MOTECH_OK && i < UI_ART_COUNT; i++) {
        status = borrowed_check(&art[i]);
        assets->art[i] = art[i];
    }
    if (status == MOTECH_OK)
        status = copy_font(font_banks, font_metrics, &assets->font_banks, &assets->font);
    if (status == MOTECH_OK)
        status = build_derived(assets, nullptr);
    if (status != MOTECH_OK) {
        UI_AssetsFree(assets);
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
    if (!assets || !image || borrowed_check(image) != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    int status;
    ImageSlot *slot = slot_take(assets, key, &status);
    if (!slot)
        return status;
    slot->image = *image;
    assets->image_count++;
    return MOTECH_OK;
}

int UI_AssetsRemoveImage(UI_Assets *assets, const char *key)
{
    if (!assets || !key)
        return MOTECH_ERR_INVALID;
    ImageSlot *slot = slot_of(assets, key);
    if (!slot)
        return MOTECH_ERR_NOT_FOUND;
    slot_drop(assets, slot);
    return MOTECH_OK;
}

void UI_AssetsEdgeFill(uint8_t *rgba, uint32_t width, uint32_t height)
{
    for (size_t at = 0; rgba && at < (size_t)width * (size_t)height; ++at) {
        uint8_t *px = rgba + 4u * at;
        if (px[3] != 0)
            continue;
        const size_t x = at % width, y = at / width;
        unsigned sum[3] = {0, 0, 0}, inked = 0;
        for (size_t ny = y > 0 ? y - 1 : 0; ny <= y + 1 && ny < height; ++ny) {
            for (size_t nx = x > 0 ? x - 1 : 0; nx <= x + 1 && nx < width; ++nx) {
                const uint8_t *near = rgba + 4u * (ny * width + nx);
                if (near[3] == 0)
                    continue;
                for (size_t c = 0; c < 3; ++c)
                    sum[c] += near[c];
                ++inked;
            }
        }
        for (size_t c = 0; c < 3; ++c)
            px[c] = (uint8_t)(inked > 0 ? sum[c] / inked : 0);
    }
}

/**
 * Finds the pack file of an image key.
 * @param key the key, "icon/<character number>" for the portrait of a pack character, "arms/<picture number>" or
 *            "etch/<picture number>" for a picture of a pack weapon, else the name of a menu picture
 * @param menu receives the path of a menu picture
 * @return the path, or nullptr for a number that names no pack character or a key too long for a path
 */
static const char *image_path(const char *key, char menu[96])
{
    if (is_ink(key))
        return snprintf(menu, 96, "textures/%s.png", key + sizeof k_ink - 1) < 96 ? menu : nullptr;
    if (!is_portrait(key))
        return snprintf(menu, 96, "textures/ui/%s.png", key) < 96 ? menu : nullptr;
    if (is_level(key))
        return level_picture(key);
    char *end = nullptr;
    const long number = strtol(key + 5, &end, 10);
    const bool numbered = end != key + 5 && *end == '\0';
    if (is_arms(key))
        return !numbered || number > INT_MAX ? nullptr : Pack_ArsenalPicture((int)number);
    const bool cast = number >= PACK_CHARACTER_FIRST && number <= PACK_CHARACTER_LAST;
    if (!numbered || !cast)
        return nullptr;
    const Pack_Character *character = Pack_CastByNumber((int)number);
    return character ? character->portrait : nullptr;
}

/**
 * The picture of a pack character that brings no portrait: one clear pixel, so the page draws what stands behind it.
 * @param out receives the pixel
 * @return MOTECH_OK or MOTECH_ERR_NOMEM
 */
static int clear_pixel(Pack_Image *out)
{
    uint8_t *rgba = calloc(4, 1);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    *out = (Pack_Image){.width = 1, .height = 1, .rgba = rgba};
    return MOTECH_OK;
}

/**
 * Loads the picture of a path. A portrait that does not decode hides its character and is a clear pixel, so one broken
 * character never closes a page.
 * @param vfs the vfs
 * @param key the key
 * @param path the pack path, empty for a pack character that brings no portrait
 * @param out receives the pixels
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int load_picture(MoTechVfs *vfs, const char *key, const char *path, Pack_Image *out)
{
    if (path[0] == '\0')
        return clear_pixel(out);
    const int status = Builtin_ImageLoad(vfs, path, out);
    if (status == MOTECH_OK || status == MOTECH_ERR_NOMEM || !is_portrait(key))
        return status;
    if (is_level(key)) {
        (void)fprintf(stderr, "ui: the picture %s of a pack level does not decode\n", path);
        return clear_pixel(out);
    }
    const int number = (int)strtol(key + 5, nullptr, 10);
    if (is_arms(key))
        Pack_ArsenalHide(PACK_WEAPON_FIRST + (number - PACK_PICTURE_FIRST) / PACK_PICTURE_COUNT, "its icon does not decode");
    else
        Pack_CastHide(number, "its portrait does not decode");
    return clear_pixel(out);
}

/**
 * Halves a picture whose colour is one all over, in place. Each texel gets the mean alpha of the four it stands for.
 * @param picture the picture
 */
static void halve(Pack_Image *picture)
{
    const size_t from = picture->width, width = picture->width / 2, height = picture->height / 2;
    uint8_t *rgba = picture->rgba;
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const uint8_t *upper = rgba + 4u * (2u * y * from + 2u * x), *lower = upper + 4u * from;
            const unsigned sum = (unsigned)upper[3] + upper[7] + lower[3] + lower[7];
            rgba[4u * (y * width + x) + 3u] = (uint8_t)((sum + 2u) / 4u);
        }
    }
    picture->width = (uint32_t)width;
    picture->height = (uint32_t)height;
}

/**
 * Tells how much of a colour a texel has: the least share of its three channels, by the alpha of the texel.
 * @param px the texel
 * @param colour the colour. A channel it lacks counts for nothing
 * @return 0 for none to 255 for all
 */
static uint8_t share_of(const uint8_t *px, const uint8_t colour[3])
{
    int least = 255;
    for (size_t c = 0; c < 3; ++c) {
        const int share = colour[c] > 0 ? px[c] * 255 / colour[c] : 255;
        least = share < least ? share : least;
    }
    return (uint8_t)(least * px[3] / 255);
}

void UI_AssetsInk(Pack_Image *picture)
{
    const size_t texels = (size_t)picture->width * picture->height;
    uint8_t brightest[3] = {0, 0, 0};
    int light = 0;
    for (size_t i = 0; i < texels; ++i) {
        const uint8_t *px = picture->rgba + 4u * i;
        const int sum = (px[0] + px[1] + px[2]) * px[3];
        if (sum > light) {
            light = sum;
            memcpy(brightest, px, sizeof brightest);
        }
    }
    for (size_t i = 0; i < texels; ++i) {
        uint8_t *px = picture->rgba + 4u * i;
        px[3] = light > 0 ? share_of(px, brightest) : 0;
        px[0] = px[1] = px[2] = 255;
    }
    while (picture->height > UI_ASSETS_INK_LINES && picture->width > 1)
        halve(picture);
}

void UI_AssetsEtch(Pack_Image *picture)
{
    static const uint8_t white[3] = {255, 255, 255};
    const size_t texels = (size_t)picture->width * picture->height;
    bool stands_free = false;
    for (size_t i = 0; i < texels && !stands_free; ++i)
        stands_free = picture->rgba[4u * i + 3u] == 0;
    for (size_t i = 0; i < texels && stands_free; ++i)
        memcpy(picture->rgba + 4u * i, white, sizeof white);
    UI_AssetsInk(picture);
}

/**
 * Makes a picture ready for a linear filter: its clear texels take the colour beside them, and the openings of a console are sealed.
 * @param key the key
 * @param picture the picture, changed in place
 */
static void ready_edges(const char *key, Pack_Image *picture)
{
    UI_AssetsEdgeFill(picture->rgba, picture->width, picture->height);
    if (strcmp(key, UI_ART_CONSOLE_LEFT) == 0)
        ConsoleSteel_Seal(picture->rgba, picture->width, picture->height, CONSOLE_SIDE_LEFT);
    else if (strcmp(key, UI_ART_CONSOLE_RIGHT) == 0)
        ConsoleSteel_Seal(picture->rgba, picture->width, picture->height, CONSOLE_SIDE_RIGHT);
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
    if (is_portrait(key))
        portrait_room(assets);
    ImageSlot *slot = slot_take(assets, key, &status);
    if (!slot)
        return status;
    if (!vfs) {
        status = MOTECH_ERR_NOT_FOUND;
    } else {
        char menu[96];
        const char *path = image_path(key, menu);
        status = path ? load_picture(vfs, key, path, &slot->pixels) : MOTECH_ERR_NOT_FOUND;
        if (status == MOTECH_OK) {
            if (is_ink(key))
                UI_AssetsInk(&slot->pixels);
            else if (is_etched(key))
                UI_AssetsEtch(&slot->pixels);
            else
                ready_edges(key, &slot->pixels);
            slot->image = (MoTechImage){slot->pixels.width, slot->pixels.height, slot->pixels.rgba};
        }
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "ui assets: image key %s refused, status %d, vfs %s\n", key, status,
                      vfs ? "mounted" : "missing");
        Pack_ImageFree(&slot->pixels);
        return status;
    }
    assets->image_count++;
    return MOTECH_OK;
}

/**
 * Makes a picture from that of a console, which the set then holds too.
 * @param assets the assets
 * @param vfs the vfs
 * @param key the key, which is not held yet
 * @param way how it is made
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int paint_console(UI_Assets *assets, MoTechVfs *vfs, const char *key, const ConsolePaint *way)
{
    const char *console = key + strlen(way->prefix);
    int status = slot_of(assets, console) ? MOTECH_OK : load_key(assets, vfs, console);
    if (status != MOTECH_OK)
        return status;
    const MoTechImage from = *UI_AssetsImage(assets, console);
    ImageSlot *slot = slot_take(assets, key, &status);
    if (!slot)
        return status;
    const size_t bytes = (size_t)4 * from.width * from.height;
    slot->composed = malloc(bytes);
    if (!slot->composed)
        return MOTECH_ERR_NOMEM;
    memcpy(slot->composed, from.rgba, bytes);
    way->paint(slot->composed, from.width, from.height,
               strcmp(console, UI_ART_CONSOLE_RIGHT) == 0 ? CONSOLE_SIDE_RIGHT : CONSOLE_SIDE_LEFT);
    slot->image = (MoTechImage){from.width, from.height, slot->composed};
    assets->image_count++;
    return MOTECH_OK;
}

/**
 * Makes sure the picture of one image key can be drawn. A "cap/" key is drawn from the sheet of the steel pack, so it is
 * checked and never held. Every other key is loaded once.
 * @param assets the assets
 * @param vfs the vfs
 * @param key the key
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a cap the pack lacks, or the refusal of the load
 */
static int ready_key(UI_Assets *assets, MoTechVfs *vfs, const char *key)
{
    if (strncmp(key, "cap/", 4) == 0) {
        SteelCap cap;
        return steel_cap_from_key(key, &cap) == 0 ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
    }
    ImageSlot *held = slot_of(assets, key);
    if (!held) {
        const ConsolePaint *way = paint_of(key);
        return way ? paint_console(assets, vfs, key, way) : load_key(assets, vfs, key);
    }
    held->used = assets->turn;
    return MOTECH_OK;
}

/**
 * Takes the alpha of two sweep pictures apart, texel by texel, into the three images of their blend.
 * @param from the picture that stands
 * @param to the picture that comes, of the same size
 * @param rgba room for the three images, cleared
 */
static void split_sweep_pair(const MoTechImage *from, const MoTechImage *to, uint8_t *rgba)
{
    const size_t texels = (size_t)from->width * (size_t)from->height;
    for (size_t i = 0; i < texels; ++i) {
        const size_t alpha = i * 4u + 3u;
        const unsigned a = from->rgba[alpha], b = to->rgba[alpha];
        const unsigned shared = a < b ? a : b, open = 255u - shared;
        rgba[alpha] = (uint8_t)shared;
        if (open == 0)
            continue;
        rgba[texels * 4u + alpha] = (uint8_t)(((b - shared) * 255u + open / 2u) / open);
        rgba[texels * 8u + alpha] = (uint8_t)(((a - shared) * 255u + open / 2u) / open);
    }
}

/**
 * Builds the blend of every pair of neighbouring sweep pictures, once.
 * @param assets the assets, holding every picture of the sweep
 * @return MOTECH_OK, MOTECH_ERR_NOMEM, or MOTECH_ERR_FORMAT for pictures of unlike sizes
 */
static int build_sweep_blend(UI_Assets *assets)
{
    if (assets->sweep_rgba)
        return MOTECH_OK;
    const MoTechImage *first = &slot_of(assets, menu_sweep_key(0))->image;
    const uint32_t width = first->width, height = first->height;
    for (int picture = 1; picture < MENU_SWEEP_SOLID; ++picture) {
        const MoTechImage *image = &slot_of(assets, menu_sweep_key(picture))->image;
        if (image->width != width || image->height != height)
            return MOTECH_ERR_FORMAT;
    }
    const size_t bytes = (size_t)width * (size_t)height * 4u;
    uint8_t *rgba = calloc((size_t)SWEEP_PAIRS * 3u, bytes);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    for (int pair = 0; pair < SWEEP_PAIRS; ++pair) {
        uint8_t *at = rgba + (size_t)pair * 3u * bytes;
        split_sweep_pair(&slot_of(assets, menu_sweep_key(pair))->image, &slot_of(assets, menu_sweep_key(pair + 1))->image, at);
        assets->sweep_blend[pair] = (UI_SweepBlend){.shared = {width, height, at},
                                                    .arriving = {width, height, at + bytes},
                                                    .leaving = {width, height, at + 2u * bytes}};
    }
    assets->sweep_rgba = rgba;
    return MOTECH_OK;
}

/**
 * Loads the pictures of the sweeps and builds their blends.
 * @param assets the assets
 * @param vfs the vfs
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int ready_sweep(UI_Assets *assets, MoTechVfs *vfs)
{
    int status = MOTECH_OK;
    for (int picture = 0; status == MOTECH_OK && picture < MENU_SWEEP_SOLID; ++picture)
        status = ready_key(assets, vfs, menu_sweep_key(picture));
    return status == MOTECH_OK ? build_sweep_blend(assets) : status;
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
        const int status = ready_key(assets, vfs, node->text_key);
        if (status != MOTECH_OK)
            return status;
    }
    if (node->sweep != 0) {
        const int status = ready_sweep(assets, vfs);
        if (status != MOTECH_OK)
            return status;
    }
    if (node->kind == MWUI_TABS) { /* the two arrows the scene draws beside the name of the tab */
        static const char *const arrows[] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
        for (int i = 0; i < 2; i++) {
            if (!slot_of(assets, arrows[i])) {
                const int status = load_key(assets, vfs, arrows[i]);
                if (status != MOTECH_OK)
                    return status;
            }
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
    assets->turn++;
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

const UI_SweepBlend *UI_AssetsSweepBlend(const UI_Assets *assets, int picture)
{
    const bool built = assets && assets->sweep_rgba;
    const bool paired = picture >= 0 && picture < SWEEP_PAIRS;
    if (!built || !paired)
        return nullptr;
    return &assets->sweep_blend[picture];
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

const MoTechImage *UI_AssetsRock(const UI_Assets *assets)
{
    return assets && assets->rock_rgba ? &assets->rock_image : nullptr;
}

const MoTechImage *UI_AssetsVignette(const UI_Assets *assets)
{
    return assets && assets->vignette_rgba ? &assets->vignette_image : nullptr;
}

const UI_Font *UI_AssetsPromptFont(const UI_Assets *assets)
{
    if (!assets)
        return nullptr;
    return assets->has_prompt_font ? &assets->prompt_font : &assets->font;
}

const UI_Font *UI_AssetsHudFont(const UI_Assets *assets)
{
    if (!assets)
        return nullptr;
    return assets->has_hud_font ? &assets->hud_font : &assets->font;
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

const UI_Font *UI_AssetsInkFont(const UI_Assets *assets)
{
    return assets ? &assets->ink_font : nullptr;
}

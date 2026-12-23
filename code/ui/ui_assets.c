/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_assets.c
 * @brief Loads the menu skins, the font atlas and the named images through Pack_ImageLoad.
 */
#include "ui_assets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_texture.h"
#include "menu_grade.h"
#include "steel_caps.h"

/** The integer scale a steel cap is composed at before the renderer fits it to its box. */
enum { CAP_IMAGE_SCALE = 4 };
/** Where the 67x73 rock inset sits inside the 284x183 rock, and the half-width of the linear seam bridge. */
enum { ROCK_INSET_X = 18, ROCK_INSET_Y = 110, ROCK_SEAM_BAND = 1 };
/** Size of the smooth continuous title vignette texture sampled with linear filtering. */
enum { VIGNETTE_W = 256, VIGNETTE_H = 144 };

/** Size of one frame of the CRT static, three texels to a pixel of a 1080 line target. */
enum { STATIC_W = 320, STATIC_H = 180 };

/** The most opacity a texel of the static has, out of 255: the static stays a faint grain over the stone. */
enum { STATIC_ALPHA_MAX = 44 };

typedef struct ImageSlot {
    char key[UI_ASSETS_KEY_MAX];
    Pack_Image pixels;
    uint8_t *composed;
    MoTechImage image;
} ImageSlot;

struct UI_Assets {
    Pack_Image skin_pixels[MWUI_SKIN_COUNT];
    MoTechImage skin[MWUI_SKIN_COUNT];
    Pack_Image font_pixels[UI_FONT_BANKS_MAX];
    MoTechImage font_image[UI_FONT_BANKS_MAX];
    UI_Font font;
    Pack_Image prompt_font_pixels[UI_FONT_BANKS_MAX];
    MoTechImage prompt_font_image[UI_FONT_BANKS_MAX];
    UI_Font prompt_font;
    bool has_prompt_font;
    Pack_Image art_pixels[UI_ART_COUNT];
    MoTechImage art[UI_ART_COUNT];
    uint8_t *rock_rgba;
    MoTechImage rock_image;
    uint8_t *vignette_rgba;
    MoTechImage vignette_image;
    uint8_t *shadow_rgba;
    MoTechImage shadow_image;
    uint8_t *static_rgba;
    MoTechImage static_image[UI_ASSETS_STATIC_FRAMES];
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
 * Clamps a coordinate to [0, limit - 1] and reads one RGBA pixel as floats in [0, 1].
 */
static void sample_px(const uint8_t *src, int w, int h, int x, int y, float out[4])
{
    x = x < 0 ? 0 : (x >= w ? w - 1 : x);
    y = y < 0 ? 0 : (y >= h ? h - 1 : y);
    const uint8_t *p = src + ((size_t)y * (size_t)w + (size_t)x) * 4u;
    out[0] = (float)p[0];
    out[1] = (float)p[1];
    out[2] = (float)p[2];
    out[3] = (float)p[3];
}

/**
 * Bridges every interior edge of the inset box by linear interpolation between the texels just outside the band,
 * eliminating the seam line when the rock wallpaper is filtered on the GPU (MenuInsetSeam port).
 */
static void bridge_inset_seam(uint8_t *rgba, uint32_t w, uint32_t h, int x0, int y0, int x1, int y1, int band)
{
    if (!rgba || band <= 0 || w == 0 || h == 0)
        return;
    const size_t bytes = (size_t)w * (size_t)h * 4u;
    uint8_t *src = malloc(bytes);
    if (!src)
        return;
    memcpy(src, rgba, bytes);
    const int iw = (int)w, ih = (int)h;
    const bool bx0 = x0 > 0 && x0 < iw, bx1 = x1 > 0 && x1 < iw;
    const bool by0 = y0 > 0 && y0 < ih, by1 = y1 > 0 && y1 < ih;
    const float denom = (float)(2 * band + 1);
    for (int py = 0; py < ih; ++py) {
        const bool rows = py >= y0 - band && py < y1 + band;
        for (int px = 0; px < iw; ++px) {
            const bool cols = px >= x0 - band && px < x1 + band;
            int ex = -1, ey = -1;
            if (rows) {
                if (bx0 && px >= x0 - band && px < x0 + band)
                    ex = x0;
                else if (bx1 && px >= x1 - band && px < x1 + band)
                    ex = x1;
            }
            if (cols) {
                if (by0 && py >= y0 - band && py < y0 + band)
                    ey = y0;
                else if (by1 && py >= y1 - band && py < y1 + band)
                    ey = y1;
            }
            if (ex < 0 && ey < 0)
                continue;
            float res[4];
            if (ex >= 0 && ey >= 0) {
                const int lx = ex - band - 1, hx = ex + band;
                const int ly = ey - band - 1, hy = ey + band;
                const float tx = (float)(px - lx) / denom;
                const float ty = (float)(py - ly) / denom;
                float c00[4], c10[4], c01[4], c11[4];
                sample_px(src, iw, ih, lx, ly, c00);
                sample_px(src, iw, ih, hx, ly, c10);
                sample_px(src, iw, ih, lx, hy, c01);
                sample_px(src, iw, ih, hx, hy, c11);
                for (int k = 0; k < 4; ++k) {
                    const float top = c00[k] + (c10[k] - c00[k]) * tx;
                    const float bot = c01[k] + (c11[k] - c01[k]) * tx;
                    res[k] = top + (bot - top) * ty;
                }
            } else if (ex >= 0) {
                const int lx = ex - band - 1, hx = ex + band;
                const float tx = (float)(px - lx) / denom;
                float c0[4], c1[4];
                sample_px(src, iw, ih, lx, py, c0);
                sample_px(src, iw, ih, hx, py, c1);
                for (int k = 0; k < 4; ++k)
                    res[k] = c0[k] + (c1[k] - c0[k]) * tx;
            } else {
                const int ly = ey - band - 1, hy = ey + band;
                const float ty = (float)(py - ly) / denom;
                float c0[4], c1[4];
                sample_px(src, iw, ih, px, ly, c0);
                sample_px(src, iw, ih, px, hy, c1);
                for (int k = 0; k < 4; ++k)
                    res[k] = c0[k] + (c1[k] - c0[k]) * ty;
            }
            uint8_t *dst = rgba + ((size_t)py * (size_t)w + (size_t)px) * 4u;
            for (int k = 0; k < 4; ++k) {
                long v = lroundf(res[k]);
                dst[k] = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
            }
        }
    }
    free(src);
}

/**
 * Generates the smooth continuous title vignette texture (top, bottom and radial smoothsteps over calm stone).
 */
static int build_vignette(UI_Assets *assets)
{
    const float top_end = 0.30f, top_max = 0.85f;
    const float bottom_start = 0.60f, bottom_max = 0.88f;
    const float radial_inner = 0.45f, radial_outer = 1.00f, radial_max = 0.28f;
    const float stone_light = 0.86f;
    const float fw = (float)VIGNETTE_W, fh = (float)VIGNETTE_H;
    const float half_diag = 0.5f * hypotf(fw, fh);
    uint8_t *rgba = calloc((size_t)VIGNETTE_W * (size_t)VIGNETTE_H, 4u);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    for (int y = 0; y < VIGNETTE_H; ++y) {
        const float fy = ((float)y + 0.5f) / fh;
        const float top_t = fminf(fmaxf(fy / top_end, 0.0f), 1.0f);
        const float top = 1.0f - top_max * (1.0f - top_t * top_t * (3.0f - 2.0f * top_t));
        const float bot_t = fminf(fmaxf((fy - bottom_start) / (1.0f - bottom_start), 0.0f), 1.0f);
        const float bottom = 1.0f - bottom_max * (bot_t * bot_t * (3.0f - 2.0f * bot_t));
        for (int x = 0; x < VIGNETTE_W; ++x) {
            const float fx = ((float)x + 0.5f) / fw;
            const float d = hypotf((fx - 0.5f) * fw, (fy - 0.5f) * fh) / half_diag;
            const float rad_t = fminf(fmaxf((d - radial_inner) / (radial_outer - radial_inner), 0.0f), 1.0f);
            const float round = 1.0f - radial_max * (rad_t * rad_t * (3.0f - 2.0f * rad_t));
            const float light = top * bottom * round * stone_light;
            const long alpha = lroundf(255.0f * (1.0f - light));
            rgba[((size_t)y * (size_t)VIGNETTE_W + (size_t)x) * 4u + 3u] =
                (uint8_t)(alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha));
        }
    }
    assets->vignette_rgba = rgba;
    assets->vignette_image = (MoTechImage){VIGNETTE_W, VIGNETTE_H, rgba};
    return MOTECH_OK;
}

/**
 * Generates the nine slice picture of the soft shadow along the window edges of a rock screen.
 */
static int build_shadow(UI_Assets *assets)
{
    enum { SIZE = 2 * MENU_SHADOW_EDGE + MENU_SHADOW_CORE };
    uint8_t *rgba = calloc((size_t)SIZE * (size_t)SIZE, 4u);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    menu_shadow_image(rgba);
    assets->shadow_rgba = rgba;
    assets->shadow_image = (MoTechImage){SIZE, SIZE, rgba};
    return MOTECH_OK;
}

/**
 * Generates the frames of the CRT static: grey grain of a random grey and a random faint opacity per texel, a different
 * grain in each frame, from a fixed seed so every run draws the same frames.
 */
static int build_static(UI_Assets *assets)
{
    const size_t frame_bytes = (size_t)STATIC_W * (size_t)STATIC_H * 4u;
    uint8_t *rgba = malloc(frame_bytes * (size_t)UI_ASSETS_STATIC_FRAMES);
    if (!rgba)
        return MOTECH_ERR_NOMEM;
    uint32_t state = 0x2545F491u;
    for (size_t i = 0; i < frame_bytes * (size_t)UI_ASSETS_STATIC_FRAMES; i += 4u) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        const uint8_t grey = (uint8_t)(state >> 8);
        rgba[i] = grey;
        rgba[i + 1u] = grey;
        rgba[i + 2u] = grey;
        rgba[i + 3u] = (uint8_t)((state >> 16) % (uint32_t)(STATIC_ALPHA_MAX + 1));
    }
    assets->static_rgba = rgba;
    for (int f = 0; f < UI_ASSETS_STATIC_FRAMES; ++f)
        assets->static_image[f] = (MoTechImage){STATIC_W, STATIC_H, rgba + frame_bytes * (size_t)f};
    return MOTECH_OK;
}

/**
 * Composites the rock and its inset patch into a single seamless texture, then builds the smooth vignette texture.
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
    const bool subpatch = inset->width < rock->width || inset->height < rock->height;
    const int ox = subpatch ? ROCK_INSET_X : 0;
    const int oy = subpatch ? ROCK_INSET_Y : 0;
    if (inset->width > 0 && inset->height > 0 && (uint32_t)ox < rock->width && (uint32_t)oy < rock->height) {
        const uint32_t cw = inset->width < rock->width - (uint32_t)ox ? inset->width : rock->width - (uint32_t)ox;
        const uint32_t ch = inset->height < rock->height - (uint32_t)oy ? inset->height : rock->height - (uint32_t)oy;
        for (uint32_t y = 0; y < ch; ++y) {
            for (uint32_t x = 0; x < cw; ++x) {
                const uint8_t *sp = inset->rgba + ((size_t)y * inset->width + x) * 4u;
                uint8_t *dp = rgba + ((size_t)((uint32_t)oy + y) * rock->width + ((uint32_t)ox + x)) * 4u;
                if (sp[3]) {
                    dp[0] = sp[0];
                    dp[1] = sp[1];
                    dp[2] = sp[2];
                    dp[3] = 255;
                }
            }
        }
        if (subpatch)
            bridge_inset_seam(rgba, rock->width, rock->height, ox, oy, ox + (int)cw, oy + (int)ch, ROCK_SEAM_BAND);
    }
    /* The whole stone, inset included, takes the one grade, so the patch and the rock stay one colour. */
    menu_grade_image(rgba, (size_t)rock->width * (size_t)rock->height);
    assets->rock_rgba = rgba;
    assets->rock_image = (MoTechImage){rock->width, rock->height, rgba};
    int status = build_vignette(assets);
    if (status == MOTECH_OK)
        status = build_shadow(assets);
    return status != MOTECH_OK ? status : build_static(assets);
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
        Pack_ImageFree(&assets->font_pixels[b]);
        Pack_ImageFree(&assets->prompt_font_pixels[b]);
    }
    for (int i = 0; i < UI_ART_COUNT; i++)
        Pack_ImageFree(&assets->art_pixels[i]);
    free(assets->rock_rgba);
    free(assets->vignette_rgba);
    free(assets->shadow_rgba);
    free(assets->static_rgba);
    for (int i = 0; i < assets->image_count; i++) {
        Pack_ImageFree(&assets->images[i].pixels);
        free(assets->images[i].composed);
    }
    free(assets);
}

/**
 * Loads one archive font: its metrics file and one atlas per style bank. Bank 0 is at path, the others at the format.
 * @param vfs the vfs
 * @param path the pack path of bank 0
 * @param bank_format the printf format of the pack path of bank 1 and up, taking the bank number
 * @param metrics_path the pack path of the metrics file
 * @param pixels receives the decoded banks, which the caller frees
 * @param images receives the images over the decoded banks
 * @param font receives the bound font
 * @return MOTECH_OK or a negative MoTechStatus, MOTECH_ERR_NOT_FOUND for a missing file
 */
static int load_font(MoTechVfs *vfs, const char *path, const char *bank_format, const char *metrics_path,
                     Pack_Image pixels[UI_FONT_BANKS_MAX], MoTechImage images[UI_FONT_BANKS_MAX], UI_Font *font)
{
    UI_FontMetrics metrics;
    int status = UI_AssetsFontMetrics(vfs, metrics_path, &metrics);
    const MoTechImage *banks[UI_FONT_BANKS_MAX] = {nullptr};
    for (int16_t b = 0; status == MOTECH_OK && b < metrics.bank_count; b++) {
        char bank_path[96];
        if (b == 0) {
            snprintf(bank_path, sizeof bank_path, "%s", path);
        } else if (snprintf(bank_path, sizeof bank_path, bank_format, (unsigned)b) >= (int)sizeof bank_path) {
            status = MOTECH_ERR_INVALID;
            break;
        }
        status = Pack_ImageLoad(vfs, bank_path, &pixels[b]);
        if (status == MOTECH_OK) {
            images[b] = (MoTechImage){pixels[b].width, pixels[b].height, pixels[b].rgba};
            banks[b] = &images[b];
        }
    }
    return status == MOTECH_OK ? UI_FontInit(font, banks, &metrics) : status;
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
    int status = load_font(vfs, UI_FONT_PATH, UI_FONT_BANK_PATH_FORMAT, UI_FONT_METRICS_PATH, assets->font_pixels,
                           assets->font_image, &assets->font);
    if (status == MOTECH_OK) {
        /* The thin title prompt font, Archive Font 1, is as required as the menu font: a missing file fails the load. */
        status = load_font(vfs, UI_PROMPT_FONT_PATH, UI_PROMPT_FONT_BANK_PATH_FORMAT, UI_PROMPT_FONT_METRICS_PATH,
                           assets->prompt_font_pixels, assets->prompt_font_image, &assets->prompt_font);
        assets->has_prompt_font = status == MOTECH_OK;
    }
    static const char *const art_path[UI_ART_COUNT] = {UI_ART_ROCK_PATH, UI_ART_ROCK_INSET_PATH};
    for (int i = 0; status == MOTECH_OK && i < UI_ART_COUNT; i++) {
        status = Pack_ImageLoad(vfs, art_path[i], &assets->art_pixels[i]);
        if (status == MOTECH_OK)
            assets->art[i] = (MoTechImage){assets->art_pixels[i].width, assets->art_pixels[i].height,
                                           assets->art_pixels[i].rgba};
    }
    if (status == MOTECH_OK)
        status = build_backdrops(assets);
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
 * Used by tests and by a host that decodes the pictures itself. The images must outlive the assets.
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
    if (!skins || !font_banks || !font_metrics || !art || !out)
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
    int status = UI_FontInit(&assets->font, font_banks, font_metrics);
    if (status == MOTECH_OK)
        status = build_backdrops(assets);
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
        if (snprintf(path, sizeof path, "textures/ui/%s.png", key) >= (int)sizeof path)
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

const MoTechImage *UI_AssetsRock(const UI_Assets *assets)
{
    return assets && assets->rock_rgba ? &assets->rock_image : nullptr;
}

const MoTechImage *UI_AssetsVignette(const UI_Assets *assets)
{
    return assets && assets->vignette_rgba ? &assets->vignette_image : nullptr;
}

const MoTechImage *UI_AssetsShadow(const UI_Assets *assets)
{
    return assets && assets->shadow_rgba ? &assets->shadow_image : nullptr;
}

const MoTechImage *UI_AssetsStatic(const UI_Assets *assets, int frame)
{
    if (!assets || !assets->static_rgba || frame < 0 || frame >= UI_ASSETS_STATIC_FRAMES)
        return nullptr;
    return &assets->static_image[frame];
}

const UI_Font *UI_AssetsPromptFont(const UI_Assets *assets)
{
    if (!assets)
        return nullptr;
    return assets->has_prompt_font ? &assets->prompt_font : &assets->font;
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

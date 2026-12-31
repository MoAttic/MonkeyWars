/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_cursor.c
 * @brief The menu cursor over MoTech's cursor module and SDL: PNG decode, pack generation reload, the area filter and the
 * hardware color cursors.
 */
#include "ui_cursor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_surface.h>

#include "assets/pack_png.h"
#include "assets/pack_texture.h"
#include "qcommon/com_opaque.h"

/* The sides a cursor takes are multiples of this, and its hotspot is the side divided by it. */
enum { CURSOR_UNIT = 16, CURSOR_STATES = 2, CURSOR_ART_STYLES = UI_CURSOR_OFF };

/* The pack paths of the normal and the hover image of each style. */
static const struct {
    const char *normal, *hover;
} style_paths[CURSOR_ART_STYLES] = {
    [UI_CURSOR_PLASMA] = {MOTECH_CURSOR_PATH_NORMAL, MOTECH_CURSOR_PATH_HOVER},
    [UI_CURSOR_TEKBOW] = {UI_CURSOR_TEKBOW_PATH_NORMAL, UI_CURSOR_TEKBOW_PATH_HOVER},
};

/* One set for each style with art, loaded and dropped together. */
static MoTechCursorSet g_sets[CURSOR_ART_STYLES];
static MoTechVfs *g_vfs;
static const MoTechCvarRegistry *g_cvars;
static struct {
    float x, y;
    bool present, captured;
} g_pointer;
/* The height of the picture on screen, in window units. */
static float g_picture_h;
/* The SDL cursors of the normal and the hover state of one style at one side, and the one SDL holds (nullptr for its
 * default). */
static struct {
    SDL_Cursor *state[CURSOR_STATES];
    SDL_Cursor *shown;
    int side;
    UiCursorStyle style;
} g_hardware;

/**
 * Decodes one PNG for the cursor module.
 * @param user Unused.
 * @param data The file bytes.
 * @param size The file length.
 * @param out Receives the decoded image.
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int decode_png(void *user, const void *data, size_t size, MoTechImage *out)
{
    (void)user;
    Pack_Image image;
    const int status = Pack_PngDecode(data, size, &image);
    if (status != MOTECH_OK)
        return status;
    *out = (MoTechImage){image.width, image.height, image.rgba};
    return MOTECH_OK;
}

/**
 * Frees the pixels decode_png made.
 * @param user Unused.
 * @param image The image to free.
 */
static void release_png(void *user, MoTechImage *image)
{
    (void)user;
    free(Com_Opaque(image->rgba));
    *image = (MoTechImage){0};
}

static const MoTechCursorDecoder png_decoder = {.user = nullptr, .decode = decode_png, .release = release_png};

int UI_CursorDownscale(const MoTechImage *source, int side, uint8_t *out)
{
    const bool given = source && source->rgba && out;
    if (!given || side < 1)
        return MOTECH_ERR_INVALID;
    const bool square = source->width == source->height;
    if (!square || (uint32_t)side > source->width || source->width > UI_CURSOR_ART_SIDE)
        return MOTECH_ERR_INVALID;
    /* In steps of one side-th of a source pixel, a source pixel is `side` long and an output pixel `from` long, so every
     * overlap is a whole number and an output pixel has the area from * from. */
    const uint32_t from = source->width, to = (uint32_t)side;
    const uint64_t area = (uint64_t)from * from;
    for (uint32_t y = 0; y < to; ++y) {
        for (uint32_t x = 0; x < to; ++x) {
            uint64_t color[3] = {0, 0, 0}, alpha = 0;
            for (uint32_t row = y * from / to; row * to < (y + 1u) * from; ++row) {
                const uint32_t tall = SDL_min((row + 1u) * to, (y + 1u) * from) - SDL_max(row * to, y * from);
                for (uint32_t column = x * from / to; column * to < (x + 1u) * from; ++column) {
                    const uint32_t wide =
                        SDL_min((column + 1u) * to, (x + 1u) * from) - SDL_max(column * to, x * from);
                    const uint8_t *pixel = &source->rgba[((size_t)row * from + column) * 4u];
                    const uint64_t weight = (uint64_t)wide * tall * pixel[3];
                    alpha += weight;
                    for (int c = 0; c < 3; ++c)
                        color[c] += weight * pixel[c];
                }
            }
            uint8_t *pixel = &out[((size_t)y * to + x) * 4u];
            /* Color is averaged by coverage, so a clear pixel lends its neighbors none of its color. */
            for (int c = 0; c < 3; ++c)
                pixel[c] = alpha ? (uint8_t)((color[c] + alpha / 2u) / alpha) : 0;
            pixel[3] = (uint8_t)((alpha + area / 2u) / area);
        }
    }
    return MOTECH_OK;
}

/** Hands SDL its default cursor back when it holds one of ours. */
static void show_default(void)
{
    if (g_hardware.shown && SDL_SetCursor(SDL_GetDefaultCursor()))
        g_hardware.shown = nullptr;
}

/** Destroys the SDL cursors, so the next apply builds them again. */
static void drop_cursors(void)
{
    show_default();
    for (int i = 0; i < CURSOR_STATES; ++i) {
        SDL_DestroyCursor(g_hardware.state[i]);
        g_hardware.state[i] = nullptr;
    }
    g_hardware.shown = nullptr;
    g_hardware.side = 0;
}

/**
 * Makes one SDL color cursor from an image.
 * @param image The source image.
 * @param side The side of the cursor in pixels.
 * @return The cursor, or nullptr with the reason printed
 */
static SDL_Cursor *cursor_create(const MoTechImage *image, int side)
{
    static uint8_t pixels[UI_CURSOR_ART_SIDE * UI_CURSOR_ART_SIDE * 4];
    if (UI_CursorDownscale(image, side, pixels) != MOTECH_OK)
        return nullptr;
    SDL_Surface *surface = SDL_CreateSurfaceFrom(side, side, SDL_PIXELFORMAT_RGBA32, pixels, side * 4);
    SDL_Cursor *cursor = surface ? SDL_CreateColorCursor(surface, side / CURSOR_UNIT, side / CURSOR_UNIT) : nullptr;
    if (!cursor)
        (void)fprintf(stderr, "ui: the %d pixel menu cursor was not made: %s\n", side, SDL_GetError());
    SDL_DestroySurface(surface);
    return cursor;
}

/**
 * Builds both cursors of one style at one side, keeping the ones that already have both.
 * @param style A style with art.
 * @param side The side in pixels.
 * @return MOTECH_OK or MOTECH_ERR_IO when SDL refuses a cursor
 */
static int build_cursors(UiCursorStyle style, int side)
{
    if (side == g_hardware.side && style == g_hardware.style)
        return MOTECH_OK;
    drop_cursors();
    g_hardware.state[0] = cursor_create(&g_sets[style].normal, side);
    g_hardware.state[1] = g_hardware.state[0] ? cursor_create(&g_sets[style].hover, side) : nullptr;
    if (!g_hardware.state[1]) {
        drop_cursors();
        return MOTECH_ERR_IO;
    }
    g_hardware.side = side;
    g_hardware.style = style;
    return MOTECH_OK;
}

/* MoTech's cursor module reads its own two paths, so a style is read through a pack view that names its files instead. */
typedef struct {
    MoTechPackApi pack;
    UiCursorStyle style;
} StylePack;

/**
 * The pack path a style reads for one of MoTech's cursor paths.
 * @param view The style view.
 * @param path The path MoTech asks for.
 * @return The file of the style
 */
static const char *style_path(const StylePack *view, const char *path)
{
    if (!strcmp(path, MOTECH_CURSOR_PATH_NORMAL))
        return style_paths[view->style].normal;
    return strcmp(path, MOTECH_CURSOR_PATH_HOVER) ? path : style_paths[view->style].hover;
}

/**
 * MoTechPackApi exists over a style view.
 * @param self The StylePack.
 * @param path The path asked for.
 * @return 1 or 0
 */
static int style_exists(void *self, const char *path)
{
    const StylePack *view = self;
    return view->pack.exists(view->pack.self, style_path(view, path));
}

/**
 * MoTechPackApi read over a style view.
 * @param self The StylePack.
 * @param path The path asked for.
 * @param data Receives the bytes.
 * @param size Receives their count.
 * @return The status of the pack behind the view
 */
static int style_read(void *self, const char *path, void **data, size_t *size)
{
    const StylePack *view = self;
    return view->pack.read(view->pack.self, style_path(view, path), data, size);
}

/**
 * MoTechPackApi release over a style view.
 * @param self The StylePack.
 * @param data Bytes that style_read gave.
 */
static void style_release(void *self, void *data)
{
    const StylePack *view = self;
    view->pack.release(view->pack.self, data);
}

/**
 * Loads the images of one style.
 * @param vfs The VFS to read.
 * @param style A style with art.
 * @param set An empty set that receives the images.
 * @return MOTECH_OK, or a negative status that leaves the set empty
 */
static int load_style(MoTechVfs *vfs, UiCursorStyle style, MoTechCursorSet *set)
{
    StylePack view = {.style = style};
    motech_vfs_pack_api(vfs, &view.pack);
    const MoTechPackApi api = {&view, style_exists, style_read, style_release};
    const float tip = 1.0f / (float)CURSOR_UNIT;
    const int status = motech_cursor_load(set, &api, &png_decoder, motech_vfs_generation(vfs),
                                          (MoTechCursorHotspot){tip, tip});
    if (status != MOTECH_OK)
        return status;
    const bool normal = set->normal.width == UI_CURSOR_ART_SIDE && set->normal.height == UI_CURSOR_ART_SIDE;
    const bool hover = set->hover.width == UI_CURSOR_ART_SIDE && set->hover.height == UI_CURSOR_ART_SIDE;
    if (!normal || !hover) {
        motech_cursor_unload(set);
        return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Loads the images of every style and takes them in place of the loaded ones.
 * @param vfs The VFS to read.
 * @return MOTECH_OK, or a negative status that leaves the loaded images alone
 */
static int take_images(MoTechVfs *vfs)
{
    MoTechCursorSet fresh[CURSOR_ART_STYLES] = {0};
    int status = MOTECH_OK;
    for (int style = 0; style < CURSOR_ART_STYLES && status == MOTECH_OK; ++style)
        status = load_style(vfs, (UiCursorStyle)style, &fresh[style]);
    if (status != MOTECH_OK) {
        for (int style = 0; style < CURSOR_ART_STYLES; ++style)
            motech_cursor_unload(&fresh[style]);
        return status;
    }
    drop_cursors();
    for (int style = 0; style < CURSOR_ART_STYLES; ++style) {
        motech_cursor_unload(&g_sets[style]);
        g_sets[style] = fresh[style];
    }
    g_vfs = vfs;
    return MOTECH_OK;
}

int UI_CursorLoad(MoTechVfs *vfs)
{
    return vfs ? take_images(vfs) : MOTECH_ERR_INVALID;
}

int UI_CursorSync(bool *reloaded)
{
    const bool stale = g_vfs && motech_vfs_generation(g_vfs) != g_sets[0].generation;
    int status = g_vfs ? MOTECH_OK : MOTECH_ERR_CONTRACT;
    if (stale)
        status = take_images(g_vfs);
    if (reloaded)
        *reloaded = stale && status == MOTECH_OK;
    return status;
}

void UI_CursorUnload(void)
{
    drop_cursors();
    for (int style = 0; style < CURSOR_ART_STYLES; ++style)
        motech_cursor_unload(&g_sets[style]);
    g_vfs = nullptr;
    g_cvars = nullptr;
    g_pointer = (typeof(g_pointer)){0};
    g_picture_h = 0.0f;
}

void UI_CursorBind(const MoTechCvarRegistry *cvars)
{
    g_cvars = cvars;
}

void UI_CursorPointerSet(float x, float y, bool present, bool captured)
{
    /* A point that is no finite number is no pointer: it cannot be hit tested. */
    const bool usable = present && isfinite(x) && isfinite(y);
    g_pointer.x = usable ? x : 0.0f;
    g_pointer.y = usable ? y : 0.0f;
    g_pointer.present = usable;
    g_pointer.captured = captured;
}

void UI_CursorPictureSet(float height)
{
    g_picture_h = height;
}

/**
 * Reads ui_cursorStyle.
 * @param style Receives the style.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for an unbound registry or a cvar that is not registered, or MOTECH_ERR_INVALID
 *         for a value that is no UiCursorStyle
 */
static int style_of_cvar(UiCursorStyle *style)
{
    if (!g_cvars)
        return MOTECH_ERR_CONTRACT;
    const MoTechCvar *var = motech_cvar_find(g_cvars, UI_CURSOR_CVAR);
    if (!var)
        return MOTECH_ERR_CONTRACT;
    if (var->integer < UI_CURSOR_PLASMA || var->integer > UI_CURSOR_OFF)
        return MOTECH_ERR_INVALID;
    *style = (UiCursorStyle)var->integer;
    return MOTECH_OK;
}

bool UI_CursorPointerGet(float *x, float *y)
{
    if (!x || !y)
        return false;
    if (!g_pointer.present || g_pointer.captured)
        return false;
    *x = g_pointer.x;
    *y = g_pointer.y;
    return true;
}

int UI_CursorApply(float design_h, bool hovering)
{
    if (!g_pointer.present) {
        show_default();
        return MOTECH_OK;
    }
    UiCursorStyle style = UI_CURSOR_OFF;
    int status = style_of_cvar(&style);
    if (status != MOTECH_OK)
        return status;
    if (!g_sets[0].loaded)
        return MOTECH_ERR_CONTRACT;
    const MoTechCursorKind kind = motech_cursor_decide(true, hovering, true, g_pointer.captured);
    if (style == UI_CURSOR_OFF || kind == MOTECH_CURSOR_HIDDEN) {
        show_default();
        return MOTECH_OK;
    }
    const int scale = motech_cursor_scale(g_picture_h, design_h);
    if (scale < 1)
        return MOTECH_ERR_INVALID;
    /* The art is only ever filtered down, so the largest cursor is the art itself. */
    status = build_cursors(style, SDL_min(scale, UI_CURSOR_ART_SIDE / CURSOR_UNIT) * CURSOR_UNIT);
    if (status != MOTECH_OK)
        return status;
    SDL_Cursor *wanted = g_hardware.state[kind == MOTECH_CURSOR_HOVER ? 1 : 0];
    if (wanted != g_hardware.shown) {
        if (!SDL_SetCursor(wanted))
            return MOTECH_ERR_IO;
        g_hardware.shown = wanted;
    }
    return MOTECH_OK;
}

const MoTechCursorSet *UI_CursorImages(UiCursorStyle style)
{
    return style >= UI_CURSOR_PLASMA && style < UI_CURSOR_OFF && g_sets[style].loaded ? &g_sets[style] : nullptr;
}

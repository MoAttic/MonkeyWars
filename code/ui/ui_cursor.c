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

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_surface.h>

#include "assets/pack_png.h"
#include "assets/pack_texture.h"

/* The sides a cursor takes are multiples of this, and its hotspot is the side divided by it. */
enum { CURSOR_UNIT = 16, CURSOR_STATES = 2 };

static MoTechCursorSet g_set;
static MoTechVfs *g_vfs;
static const MoTechCvarRegistry *g_cvars;
static struct {
    float x, y;
    bool present, captured;
} g_pointer;
/* The height of the picture on screen, in window units. */
static float g_picture_h;
/* The SDL cursors of the normal and the hover state at g_side pixels, and the one SDL holds (nullptr for its default). */
static struct {
    SDL_Cursor *state[CURSOR_STATES];
    SDL_Cursor *shown;
    int side;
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
    free((void *)image->rgba);
    *image = (MoTechImage){0};
}

static const MoTechCursorDecoder png_decoder = {.user = nullptr, .decode = decode_png, .release = release_png};

int UI_CursorDownscale(const MoTechImage *source, int side, uint8_t *out)
{
    if (!source || !source->rgba || !out || side < 1 || source->width != source->height || (uint32_t)side > source->width ||
        source->width > UI_CURSOR_ART_SIDE)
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
 * Builds both cursors at one side, keeping the ones that already have it.
 * @param side The side in pixels.
 * @return MOTECH_OK or MOTECH_ERR_IO when SDL refuses a cursor
 */
static int build_cursors(int side)
{
    if (side == g_hardware.side)
        return MOTECH_OK;
    drop_cursors();
    g_hardware.state[0] = cursor_create(&g_set.normal, side);
    g_hardware.state[1] = g_hardware.state[0] ? cursor_create(&g_set.hover, side) : nullptr;
    if (!g_hardware.state[1]) {
        drop_cursors();
        return MOTECH_ERR_IO;
    }
    g_hardware.side = side;
    return MOTECH_OK;
}

/**
 * Loads both images and takes them in place of the loaded ones.
 * @param vfs The VFS to read.
 * @return MOTECH_OK, or a negative status that leaves the loaded images alone
 */
static int take_images(MoTechVfs *vfs)
{
    MoTechPackApi api;
    motech_vfs_pack_api(vfs, &api);
    const float tip = 1.0f / (float)CURSOR_UNIT;
    MoTechCursorSet fresh = {0};
    const int status = motech_cursor_load(&fresh, &api, &png_decoder, motech_vfs_generation(vfs),
                                          (MoTechCursorHotspot){tip, tip});
    if (status != MOTECH_OK)
        return status;
    if (fresh.normal.width != UI_CURSOR_ART_SIDE || fresh.normal.height != UI_CURSOR_ART_SIDE ||
        fresh.hover.width != UI_CURSOR_ART_SIDE || fresh.hover.height != UI_CURSOR_ART_SIDE) {
        motech_cursor_unload(&fresh);
        return MOTECH_ERR_FORMAT;
    }
    drop_cursors();
    motech_cursor_unload(&g_set);
    g_set = fresh;
    g_vfs = vfs;
    return MOTECH_OK;
}

int UI_CursorLoad(MoTechVfs *vfs)
{
    return vfs ? take_images(vfs) : MOTECH_ERR_INVALID;
}

int UI_CursorSync(bool *reloaded)
{
    const bool stale = g_vfs && motech_vfs_generation(g_vfs) != g_set.generation;
    const int status = !g_vfs ? MOTECH_ERR_CONTRACT : stale ? take_images(g_vfs) : MOTECH_OK;
    if (reloaded)
        *reloaded = stale && status == MOTECH_OK;
    return status;
}

void UI_CursorUnload(void)
{
    drop_cursors();
    motech_cursor_unload(&g_set);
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
 * Reads ui_menuCursor.
 * @param enabled Receives the toggle.
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT for an unbound registry or a cvar that is not registered
 */
static int enabled_read(bool *enabled)
{
    if (!g_cvars)
        return MOTECH_ERR_CONTRACT;
    const MoTechCvar *var = motech_cvar_find(g_cvars, UI_CURSOR_CVAR);
    if (!var)
        return MOTECH_ERR_CONTRACT;
    *enabled = var->integer != 0;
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
    bool enabled = false;
    int status = enabled_read(&enabled);
    if (status != MOTECH_OK)
        return status;
    if (!g_set.loaded)
        return MOTECH_ERR_CONTRACT;
    const MoTechCursorKind kind = motech_cursor_decide(true, hovering, enabled, g_pointer.captured);
    if (kind == MOTECH_CURSOR_HIDDEN) {
        show_default();
        return MOTECH_OK;
    }
    const int scale = motech_cursor_scale(g_picture_h, design_h);
    if (scale < 1)
        return MOTECH_ERR_INVALID;
    /* The art is only ever filtered down, so the largest cursor is the art itself. */
    status = build_cursors(SDL_min(scale, UI_CURSOR_ART_SIDE / CURSOR_UNIT) * CURSOR_UNIT);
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

const MoTechCursorSet *UI_CursorImages(void)
{
    return g_set.loaded ? &g_set : nullptr;
}

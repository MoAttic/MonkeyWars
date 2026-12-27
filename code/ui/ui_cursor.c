/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_cursor.c
 * @brief The menu cursor over MoTech's cursor module: PNG decode, pack generation reload and the quad draw.
 */
#include "ui_cursor.h"

#include <math.h>
#include <stdlib.h>

#include "assets/pack_png.h"
#include "assets/pack_texture.h"

static MoTechCursorSet g_set;
static MoTechVfs *g_vfs;
static const MoTechCvarRegistry *g_cvars;
static struct {
    float x, y;
    bool present, captured;
} g_pointer;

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

/**
 * Fills the pack table of the VFS.
 * @param api Receives the table.
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT before UI_CursorLoad
 */
static int pack_of(MoTechPackApi *api)
{
    if (!g_vfs)
        return MOTECH_ERR_CONTRACT;
    motech_vfs_pack_api(g_vfs, api);
    return MOTECH_OK;
}

int UI_CursorLoad(MoTechVfs *vfs)
{
    if (!vfs)
        return MOTECH_ERR_INVALID;
    MoTechPackApi api;
    motech_vfs_pack_api(vfs, &api);
    const int status = motech_cursor_load(&g_set, &api, &png_decoder, motech_vfs_generation(vfs),
                                          (MoTechCursorHotspot){0.0f, 0.0f});
    if (status == MOTECH_OK)
        g_vfs = vfs;
    return status;
}

int UI_CursorSync(bool *reloaded)
{
    bool swapped = false;
    MoTechPackApi api;
    int status = pack_of(&api);
    if (status == MOTECH_OK)
        status = motech_cursor_reload_if(&g_set, &api, &png_decoder, motech_vfs_generation(g_vfs), &swapped);
    if (reloaded)
        *reloaded = swapped;
    return status;
}

void UI_CursorUnload(void)
{
    motech_cursor_unload(&g_set);
    g_vfs = nullptr;
    g_cvars = nullptr;
    g_pointer = (typeof(g_pointer)){0};
}

void UI_CursorBind(const MoTechCvarRegistry *cvars)
{
    g_cvars = cvars;
}

void UI_CursorPointerSet(float x, float y, bool present, bool captured)
{
    /* A point that is no finite number is no pointer: it can be neither drawn nor hit tested. */
    const bool usable = present && isfinite(x) && isfinite(y);
    g_pointer.x = usable ? x : 0.0f;
    g_pointer.y = usable ? y : 0.0f;
    g_pointer.present = usable;
    g_pointer.captured = captured;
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

bool UI_CursorCustomActive(void)
{
    bool enabled = false;
    if (!g_set.loaded || enabled_read(&enabled) != MOTECH_OK)
        return false;
    return motech_cursor_decide(g_pointer.present, false, enabled, g_pointer.captured) != MOTECH_CURSOR_HIDDEN;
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

int UI_CursorEmit(const MoTechRendererApi *renderer, float target_h, float design_h, bool hovering)
{
    if (!g_pointer.present)
        return MOTECH_OK;
    if (!renderer || !renderer->draw_quad)
        return MOTECH_ERR_INVALID;
    bool enabled = false;
    int status = enabled_read(&enabled);
    if (status != MOTECH_OK)
        return status;
    if (!g_set.loaded)
        return MOTECH_ERR_CONTRACT;
    const MoTechCursorKind kind = motech_cursor_decide(true, hovering, enabled, g_pointer.captured);
    if (kind == MOTECH_CURSOR_HIDDEN)
        return MOTECH_OK;
    const int scale = motech_cursor_scale(target_h, design_h);
    if (scale < 1)
        return MOTECH_ERR_INVALID;
    const MoTechCursorPlace place = {floorf(g_pointer.x + 0.5f), floorf(g_pointer.y + 0.5f), scale};
    MoTechQuad quad;
    status = motech_cursor_quad(&g_set, kind, &place, &quad);
    if (status != MOTECH_OK)
        return status;
    return renderer->draw_quad(renderer->self, &quad);
}

const MoTechCursorSet *UI_CursorImages(void)
{
    return g_set.loaded ? &g_set : nullptr;
}

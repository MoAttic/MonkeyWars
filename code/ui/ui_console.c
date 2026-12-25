/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_console.c
 * @brief Draws the MoTech console as a drop down drawer.
 */
#include "ui_console.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "mwui_theme.h"
#include "ui_text.h"

/** The share of the target height the drawer takes. */
constexpr float CONSOLE_DRAWER_SHARE = 0.45f;
/** The height of one console row in design units of the drawer. */
constexpr float CONSOLE_ROW_SHARE = 0.035f;
/**
 * Splits an 0xAARRGGBB color into a MoTechColor.
 * @param argb the argb
 * @return the value
 */
static MoTechColor color_of(uint32_t argb)
{
    return (MoTechColor){(uint8_t)(argb >> 16u), (uint8_t)(argb >> 8u), (uint8_t)argb, (uint8_t)(argb >> 24u)};
}

/**
 * Draws the drop down console: the drawer skin, the newest log lines above the prompt and the prompt with a caret,
 * through draw_9slice, draw_quad and the PNG font atlas. A closed console draws nothing.
 * @param assets the assets
 * @param renderer the renderer
 * @param console the console
 * @param target_w the target w
 * @param target_h the target h
 * @param design_h the design h
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_ConsoleEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console,
                   float target_w, float target_h, float design_h)
{
    if (!assets || !renderer || !console || !motech_renderer_api_complete(renderer) || !(target_w > 0.0f) ||
        !(target_h > 0.0f) || !(design_h > 0.0f) || !isfinite(target_w) || !isfinite(target_h) || !isfinite(design_h))
        return MOTECH_ERR_INVALID;
    if (!motech_console_is_open(console))
        return MOTECH_OK;
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, MWUI_SKIN_CONSOLE);
    const MoTechImage *skin = UI_AssetsSkin(assets, MWUI_SKIN_CONSOLE);
    if (!spec || !skin)
        return MOTECH_ERR_NOT_FOUND;
    const float drawer_h = target_h * CONSOLE_DRAWER_SHARE;
    const float texel = mwui_skin_texel(spec) * (target_h / design_h);
    const MoTech9Slice drawer = {
        .dst = {0.0f, 0.0f, target_w, drawer_h},
        .dst_border = {(float)spec->inset_left * texel, (float)spec->inset_top * texel, (float)spec->inset_right * texel,
                       (float)spec->inset_bottom * texel},
        .image = skin,
        .src_border = {(float)spec->inset_left, (float)spec->inset_top, (float)spec->inset_right,
                       (float)spec->inset_bottom},
        .color = {255, 255, 255, 255},
    };
    /* Finite sizes can still scale a border past a float: a target far taller than the design height. */
    if (!isfinite(drawer.dst_border.left) || !isfinite(drawer.dst_border.top) || !isfinite(drawer.dst_border.right) ||
        !isfinite(drawer.dst_border.bottom))
        return MOTECH_ERR_INVALID;
    int status = renderer->draw_9slice(renderer->self, &drawer);
    if (status != MOTECH_OK)
        return status;
    const float row_h = target_h * CONSOLE_ROW_SHARE;
    const float side = (float)spec->inset_left * texel + row_h * 0.5f;
    const float bottom = drawer_h - (float)spec->inset_bottom * texel;
    const MoTechColor text = color_of(theme->color[MWUI_COLOR_TEXT]);
    const MoTechColor focus = color_of(theme->color[MWUI_COLOR_TEXT_FOCUS]);
    const UI_Font *font = UI_AssetsFont(assets);
    /* A window too narrow to leave any room between the drawer's sides shows the drawer alone. */
    if (!(target_w - side > side))
        return MOTECH_OK;

    /* The prompt line: "> " then what is typed, then a caret. */
    char prompt[MOTECH_CONSOLE_LINE_MAX + 4];
    (void)snprintf(prompt, sizeof prompt, "> %s_", motech_console_input_line(console));
    const UI_TextBox prompt_box = {side, bottom - row_h, target_w - side, bottom};
    /* A typed line wider than the drawer keeps its end, where the caret is. */
    status = UI_TextEmitClipped(font, renderer, prompt, prompt_box, UI_TEXT_LEFT, focus, true);
    if (status != MOTECH_OK)
        return status;

    /* The newest log lines above it, the newest nearest the prompt. */
    const size_t count = motech_console_log_count(console);
    float y1 = bottom - row_h;
    for (size_t i = 0; i < count && y1 - row_h >= (float)spec->inset_top * texel; ++i) {
        const char *line = motech_console_log_line(console, count - 1 - i);
        const UI_TextBox box = {side, y1 - row_h, target_w - side, y1};
        /* A log line wider than the drawer is cut at its end: the console shows what was printed, not a refusal. */
        status = UI_TextEmitClipped(font, renderer, line, box, UI_TEXT_LEFT, text, false);
        if (status != MOTECH_OK)
            return status;
        y1 -= row_h;
    }
    return MOTECH_OK;
}

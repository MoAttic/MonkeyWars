/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_message.c
 * @brief A short message in the corner of the picture (ui_message.h).
 */
#include "ui_message.h"

#include <math.h>

#include "mwui_theme.h"
#include "qcommon/com_format.h"
#include "ui_text.h"

/** The seconds a message shows, and those of them in which it comes and in which it goes. */
constexpr double MESSAGE_SECONDS = 5.0, MESSAGE_FADE_SECONDS = 0.25;
/** The parts of a message as shares of the height of a 4:3 frame in the target: a line, the air around the lines and the way to
 * the edges. A window taller than that frame keeps its letters small enough for its width. */
constexpr float MESSAGE_LINE_SHARE = 0.035f, MESSAGE_PAD_SHARE = 0.012f, MESSAGE_EDGE_SHARE = 0.04f;
/** The most of the target width that the plate takes. */
constexpr float MESSAGE_WIDTH_SHARE = 0.6f;
/** How dark the plate is, of 255. */
constexpr float MESSAGE_PLATE_ALPHA = 176.0f;

enum { MESSAGE_LINES = 2, MESSAGE_LINE_BYTES = 256 };

static char g_lines[MESSAGE_LINES][MESSAGE_LINE_BYTES];
static double g_left; /* the seconds the message still shows */

/**
 * Shows a message in place of the last one.
 * @param title The line of gold.
 * @param text The line of white.
 */
void UI_MessageShow(const char *title, const char *text)
{
    Com_Text(g_lines[0], sizeof g_lines[0], "%s", title);
    Com_Text(g_lines[1], sizeof g_lines[1], "%s", text);
    g_left = g_lines[0][0] || g_lines[1][0] ? MESSAGE_SECONDS : 0.0;
}

/**
 * Tells whether a message shows.
 * @return True from a show until its time is over.
 */
bool UI_MessageBusy(void)
{
    return g_left > 0.0;
}

/**
 * Lets the time of the message pass.
 * @param seconds The length of a tick.
 */
void UI_MessageStep(double seconds)
{
    g_left = fmax(g_left - seconds, 0.0);
}

/**
 * Gives a color of the theme at a share of its alpha.
 * @param which The color.
 * @param shown The share, 0 to 1.
 * @return The color.
 */
static MoTechColor tint(MwuiColor which, float shown)
{
    const uint32_t argb = mwui_theme_shared()->color[which];
    return (MoTechColor){(uint8_t)(argb >> 16u), (uint8_t)(argb >> 8u), (uint8_t)argb, (uint8_t)((float)(argb >> 24u) * shown)};
}

/**
 * Measures a line, or as much of it as the font can.
 * @param font The font.
 * @param line The line.
 * @param line_h The height of a line in target pixels.
 * @param most The width to answer for a line that cannot be measured.
 * @return The width in target pixels, at most most.
 */
static float line_width(const UI_Font *font, const char *line, float line_h, float most)
{
    const float width = UI_TextMeasure(font, line, line_h);
    return width >= 0.0f ? fminf(ceilf(width) + 1.0f, most) : most;
}

/**
 * Draws the message.
 * @param assets The assets with the menu font.
 * @param renderer The renderer.
 * @param target_w The target width.
 * @param target_h The target height.
 * @return MOTECH_OK or the error of the first failed draw.
 */
int UI_MessageEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    if (!UI_MessageBusy())
        return MOTECH_OK;
    static const MwuiColor colors[MESSAGE_LINES] = {MWUI_COLOR_GOLD, MWUI_COLOR_PAUSE_TEXT};
    const UI_Font *font = UI_AssetsFont(assets);
    const float frame_h = fminf(target_h, target_w * 0.75f);
    const float line_h = frame_h * MESSAGE_LINE_SHARE, pad = frame_h * MESSAGE_PAD_SHARE, edge = frame_h * MESSAGE_EDGE_SHARE;
    const float shown = (float)fmin(fmin(g_left, MESSAGE_SECONDS - g_left) / MESSAGE_FADE_SECONDS, 1.0);
    float width = 0.0f, height = 2.0f * pad;
    for (int i = 0; i < MESSAGE_LINES; ++i) {
        if (!g_lines[i][0])
            continue;
        width = fmaxf(width, line_width(font, g_lines[i], line_h, target_w * MESSAGE_WIDTH_SHARE - 2.0f * pad));
        height += line_h;
    }
    const MoTechRect plate = {target_w - edge - width - 2.0f * pad, edge, width + 2.0f * pad, height};
    const MoTechQuad under = {.dst = plate, .color = {0, 0, 0, (uint8_t)(MESSAGE_PLATE_ALPHA * shown)}};
    int status = renderer->draw_quad(renderer->self, &under);
    float top = plate.y + pad;
    for (int i = 0; status == MOTECH_OK && i < MESSAGE_LINES; ++i) {
        if (!g_lines[i][0])
            continue;
        const UI_TextBox box = {plate.x + pad, top, plate.x + pad + width, top + line_h};
        status = UI_TextEmitClipped(font, renderer, g_lines[i], box, UI_TEXT_LEFT, tint(colors[i], shown), false);
        top += line_h;
    }
    return status;
}

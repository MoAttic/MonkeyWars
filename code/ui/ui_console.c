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
#include "qcommon/com_letters.h"
#include "ui_text.h"

/** The share of the target height the drawer takes. */
constexpr float CONSOLE_DRAWER_SHARE = 0.45f;
/** The height of one console row as a share of the target height. */
constexpr float CONSOLE_ROW_SHARE = 0.035f;
/** The most log rows a drawer of these shares holds. */
constexpr size_t CONSOLE_ROWS_MAX = 16;
/** Target pixels a wrapped row stays short of its box, more than the rounding of a float at the largest target. */
constexpr float CONSOLE_WRAP_SLACK = 0.05f;
/** The widths of the caret and of the scroll bar and the gap beside the bar, as shares of a row. */
constexpr float CONSOLE_CARET_SHARE = 0.1f, CONSOLE_BAR_SHARE = 0.16f, CONSOLE_BAR_GAP_SHARE = 0.17f;
/** The shortest thumb of the scroll bar, in rows. */
constexpr float CONSOLE_THUMB_ROWS = 0.5f;
/** The largest share of the prompt row the count of newer lines may take. */
constexpr float CONSOLE_CUE_SHARE = 0.5f;

/** Where the parts of the drawer lie on one target, in target pixels. */
typedef struct Drawer {
    MoTech9Slice skin;
    const UI_Font *font;
    float left, right;  /* the sides of the text */
    float top, bottom;  /* the glass between the skin's borders */
    float row_h;
    size_t rows;        /* the log rows above the prompt */
} Drawer;

/** One log line cut into rows: how many, and where the last CONSOLE_ROWS_MAX of them start, row i at i modulo that. */
typedef struct Wrapped {
    size_t count;
    const char *start[CONSOLE_ROWS_MAX];
} Wrapped;

/** The log lines a view holds whole: from its last line up, and from the oldest line down. */
typedef struct Held {
    size_t shown, oldest;
} Held;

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
 * Tells whether every size is a finite number above zero.
 * @param target_w the target width
 * @param target_h the target height
 * @param design_h the design height
 * @return true when a drawer can be laid out
 */
static bool sizes_usable(float target_w, float target_h, float design_h)
{
    const float sizes[] = {target_w, target_h, design_h};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        if (!(sizes[i] > 0.0f) || !isfinite(sizes[i]))
            return false;
    return true;
}

/**
 * Lays the drawer out on a target.
 * @param assets the assets
 * @param target_w the target width
 * @param target_h the target height
 * @param design_h the design height
 * @param out receives the layout
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int drawer_layout(const UI_Assets *assets, float target_w, float target_h, float design_h, Drawer *out)
{
    if (!sizes_usable(target_w, target_h, design_h))
        return MOTECH_ERR_INVALID;
    const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), MWUI_SKIN_CONSOLE);
    const MoTechImage *image = UI_AssetsSkin(assets, MWUI_SKIN_CONSOLE);
    if (!spec || !image)
        return MOTECH_ERR_NOT_FOUND;
    const float height = target_h * CONSOLE_DRAWER_SHARE;
    const float texel = mwui_skin_texel(spec) * (target_h / design_h);
    const MoTech9Slice skin = {
        .dst = {0.0f, 0.0f, target_w, height},
        .dst_border = {(float)spec->inset_left * texel, (float)spec->inset_top * texel, (float)spec->inset_right * texel,
                       (float)spec->inset_bottom * texel},
        .image = image,
        .src_border = {(float)spec->inset_left, (float)spec->inset_top, (float)spec->inset_right,
                       (float)spec->inset_bottom},
        .color = {255, 255, 255, 255},
    };
    /* Finite sizes can still scale a border past a float: a target far taller than the design height. */
    const float borders[] = {skin.dst_border.left, skin.dst_border.top, skin.dst_border.right, skin.dst_border.bottom};
    for (size_t i = 0; i < sizeof borders / sizeof borders[0]; ++i)
        if (!isfinite(borders[i]))
            return MOTECH_ERR_INVALID;
    const float row_h = target_h * CONSOLE_ROW_SHARE;
    const float side = skin.dst_border.left + row_h * 0.5f;
    *out = (Drawer){.skin = skin,
                    .font = UI_AssetsFont(assets),
                    .left = side,
                    .right = target_w - side,
                    .top = skin.dst_border.top,
                    .bottom = height - skin.dst_border.bottom,
                    .row_h = row_h};
    float y = out->bottom - 2.0f * row_h;
    while (y >= out->top && out->rows < CONSOLE_ROWS_MAX) {
        ++out->rows;
        y -= row_h;
    }
    return MOTECH_OK;
}

/**
 * The box of a row of the drawer.
 * @param drawer the layout
 * @param above how many rows it stands above the prompt, 0 for the prompt row
 * @return the box between the sides of the text
 */
static UI_TextBox row_box(const Drawer *drawer, size_t above)
{
    const float y1 = drawer->bottom - (float)above * drawer->row_h;
    return (UI_TextBox){drawer->left, y1 - drawer->row_h, drawer->right, y1};
}

/**
 * The character the console draws for one of its text. The game's font has no picture for some, and leaving one out would
 * change what a line says: [0|1] would read [01].
 * @param font the font
 * @param c the character
 * @return the character, a slash for a bar the font lacks, or a question mark for any other it lacks
 */
static char shown_as(const UI_Font *font, char c)
{
    const char stands[] = {c, c == '|' ? '/' : '?'};
    for (size_t i = 0; i < sizeof stands; ++i) {
        const char alone[] = {stands[i], '\0'};
        if (stands[i] == ' ' || UI_TextMeasure(font, alone, 1.0f) > 0.0f)
            return stands[i];
    }
    return '?';
}

/**
 * Copies the next letter of a text as the console draws it. A letter of several bytes stays as it is for the font to read.
 * @param font the font
 * @param text the text, which may be broken
 * @param size its bytes
 * @param at the place to read, moved behind the letter
 * @param out receives as many bytes as the letter has in the text
 */
static void letter_copy(const UI_Font *font, const char *text, size_t size, size_t *at, char *out)
{
    const size_t start = *at;
    (void)Com_LetterNext(text, size, at);
    memcpy(out, text + start, *at - start);
    if (*at - start == 1)
        out[0] = shown_as(font, out[0]);
}

/**
 * Counts the letters from the start of a text that fit a width.
 * @param font the font
 * @param text the text. It is cut for each measure and whole again afterwards
 * @param ends where each of its letters ends
 * @param most how many it has
 * @param width the width in target pixels
 * @param row_h the row height
 * @return the count, 0 when not even the first one fits
 */
static size_t letters_fitting(const UI_Font *font, char *text, const size_t *ends, size_t most, float width, float row_h)
{
    size_t fits = 0;
    while (fits < most) {
        const size_t half = fits + (most - fits + 1) / 2, end = ends[half - 1];
        const char kept = text[end];
        text[end] = '\0';
        if (UI_TextMeasure(font, text, row_h) <= width)
            fits = half;
        else
            most = half - 1;
        text[end] = kept;
    }
    return fits;
}

/**
 * Takes one row from the start of a log line. A row ends at a line feed, or else behind the last word that fits. A word
 * longer than the row is cut.
 * @param drawer the layout
 * @param rest what is left of the line, moved behind the row, by at least one letter while there is any
 * @param out receives the row as it is drawn
 */
static void row_take(const Drawer *drawer, const char **rest, char out[UI_TEXT_CLIP_MAX])
{
    const char *text = *rest;
    const size_t size = strcspn(text, "\n");
    size_t ends[UI_TEXT_CLIP_MAX] = {0}, count = 0, length = 0;
    for (size_t behind = 0; length < size; length = behind) {
        (void)Com_LetterNext(text, size, &behind);
        if (behind >= UI_TEXT_CLIP_MAX)
            break;
        size_t at = length;
        letter_copy(drawer->font, text, size, &at, out + length);
        ends[count++] = behind;
    }
    if (count == 0 && size > 0) { /* a letter of more joined codes than a row has bytes is one question mark */
        (void)Com_LetterNext(text, size, &length);
        out[0] = '?';
        ends[count++] = 1;
    }
    out[count > 0 ? ends[count - 1] : 0] = '\0';
    const size_t whole =
        letters_fitting(drawer->font, out, ends, count, drawer->right - drawer->left - CONSOLE_WRAP_SLACK, drawer->row_h);
    if (whole == count || count == 1) {
        *rest = text + length + (text[length] == '\n' ? 1 : 0);
        return;
    }
    size_t fits = ends[whole > 0 ? whole - 1 : 0]; /* a glyph wider than the drawer still has to go somewhere */
    size_t next = fits;
    if (out[fits] == ' ') {
        ++next; /* the blank at the break is not drawn on either row */
    } else {
        size_t word = fits;
        while (word > 0 && out[word - 1] != ' ')
            --word;
        if (word > 0)
            next = fits = word;
    }
    out[fits] = '\0';
    *rest = text + next;
}

/**
 * Cuts a log line into rows.
 * @param drawer the layout
 * @param line the line
 * @return the rows, one for an empty line
 */
static Wrapped wrap(const Drawer *drawer, const char *line)
{
    char row[UI_TEXT_CLIP_MAX];
    Wrapped out = {0};
    do {
        out.start[out.count++ % CONSOLE_ROWS_MAX] = line;
        row_take(drawer, &line, row);
    } while (*line);
    return out;
}

/**
 * Counts the log lines a view holds whole. A line taller than the view counts alone.
 * @param drawer the layout
 * @param console the console
 * @return the lines up from the last one of the view, and the lines down from the oldest
 */
static Held lines_held(const Drawer *drawer, const MoTechConsole *console)
{
    Held held = {0};
    const size_t count = motech_console_log_count(console);
    const size_t end = count - motech_console_scroll_offset(console);
    for (size_t used = 0; held.shown < end; ++held.shown) {
        used += wrap(drawer, motech_console_log_line(console, end - 1 - held.shown)).count;
        if (used > drawer->rows)
            break;
    }
    for (size_t used = 0; held.oldest < count; ++held.oldest) {
        used += wrap(drawer, motech_console_log_line(console, held.oldest)).count;
        if (used > drawer->rows)
            break;
    }
    return held;
}

/**
 * Tells whether a layout has room for words.
 * @param drawer the layout
 * @return false for a window so narrow that the sides of the drawer meet
 */
static bool has_text(const Drawer *drawer)
{
    return drawer->right > drawer->left;
}

/**
 * Tells the console how many lines its drawer shows, so it scrolls by what is on screen and stops at the oldest page.
 * @param assets the assets
 * @param console the console
 * @param target_w the target width
 * @param target_h the target height
 * @param design_h the design height
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_ConsoleFit(const UI_Assets *assets, MoTechConsole *console, float target_w, float target_h, float design_h)
{
    if (!assets || !console)
        return MOTECH_ERR_INVALID;
    if (!motech_console_is_open(console))
        return MOTECH_OK;
    Drawer drawer;
    const int status = drawer_layout(assets, target_w, target_h, design_h, &drawer);
    if (status != MOTECH_OK || !has_text(&drawer))
        return status;
    const Held held = lines_held(&drawer, console);
    motech_console_set_view(console, held.shown, held.oldest);
    return MOTECH_OK;
}

/**
 * Draws the log from the last line of the view up. A submitted command has the color of the prompt.
 * @param drawer the layout
 * @param renderer the renderer
 * @param console the console
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int draw_log(const Drawer *drawer, const MoTechRendererApi *renderer, const MoTechConsole *console)
{
    const MwuiTheme *theme = mwui_theme_shared();
    const MoTechColor output = color_of(theme->color[MWUI_COLOR_TEXT]);
    const MoTechColor command = color_of(theme->color[MWUI_COLOR_TEXT_FOCUS]);
    size_t used = 0;
    for (size_t i = motech_console_log_count(console) - motech_console_scroll_offset(console); i-- > 0;) {
        const Wrapped rows = wrap(drawer, motech_console_log_line(console, i));
        const MoTechColor color = motech_console_log_is_command(console, i) ? command : output;
        for (size_t back = 1; back <= rows.count; ++back) {
            if (++used > drawer->rows)
                return MOTECH_OK;
            char row[UI_TEXT_CLIP_MAX];
            const char *start = rows.start[(rows.count - back) % CONSOLE_ROWS_MAX];
            row_take(drawer, &start, row);
            const int status =
                UI_TextEmitClipped(drawer->font, renderer, row, row_box(drawer, used), UI_TEXT_LEFT, color, false);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Draws a flat rectangle on whole target pixels, at least one wide and one tall.
 * @param renderer the renderer
 * @param dst the rectangle
 * @param color the color
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int fill(const MoTechRendererApi *renderer, MoTechRect dst, MoTechColor color)
{
    const MoTechQuad quad = {
        .dst = {roundf(dst.x), roundf(dst.y), fmaxf(1.0f, roundf(dst.w)), fmaxf(1.0f, roundf(dst.h))}, .color = color};
    return renderer->draw_quad(renderer->self, &quad);
}

/**
 * Draws the scroll bar beside the log: a track with a thumb as long as the share of the log on screen. A log that fits the
 * drawer has none.
 * @param drawer the layout
 * @param renderer the renderer
 * @param console the console
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int draw_bar(const Drawer *drawer, const MoTechRendererApi *renderer, const MoTechConsole *console)
{
    const Held held = lines_held(drawer, console);
    const size_t count = motech_console_log_count(console);
    if (held.oldest >= count || drawer->rows == 0)
        return MOTECH_OK;
    const MwuiTheme *theme = mwui_theme_shared();
    const float limit = (float)(count - held.oldest);
    const float track_h = (float)drawer->rows * drawer->row_h;
    const float thumb_h = fmaxf(CONSOLE_THUMB_ROWS * drawer->row_h, track_h * (float)held.oldest / (float)count);
    const float back = fminf(1.0f, (float)(motech_console_scroll_offset(console)) / limit);
    MoTechRect bar = {.x = drawer->right + CONSOLE_BAR_GAP_SHARE * drawer->row_h,
                      .y = row_box(drawer, drawer->rows).y0,
                      .w = CONSOLE_BAR_SHARE * drawer->row_h,
                      .h = track_h};
    int status = fill(renderer, bar, color_of(theme->color[MWUI_COLOR_BACKDROP_DIM]));
    bar.y += (track_h - thumb_h) * (1.0f - back);
    bar.h = thumb_h;
    if (status == MOTECH_OK)
        status = fill(renderer, bar, color_of(theme->color[MWUI_COLOR_TEXT_FOCUS]));
    return status;
}

/**
 * Draws how many lines are newer than the view at the right end of the prompt row, while it is scrolled back.
 * @param drawer the layout
 * @param renderer the renderer
 * @param console the console
 * @param prompt the box of the prompt, whose right side is moved to the left of the words
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int draw_cue(const Drawer *drawer, const MoTechRendererApi *renderer, const MoTechConsole *console,
                    UI_TextBox *prompt)
{
    const size_t newer = motech_console_scroll_offset(console);
    if (newer == 0)
        return MOTECH_OK;
    char words[48];
    if (snprintf(words, sizeof words, "%zu newer %s", newer, newer == 1 ? "line" : "lines") < 0)
        return MOTECH_ERR_FORMAT;
    const float width = UI_TextMeasure(drawer->font, words, drawer->row_h) + CONSOLE_WRAP_SLACK;
    if (width > (prompt->x1 - prompt->x0) * CONSOLE_CUE_SHARE)
        return MOTECH_OK; /* a narrow window keeps the row for the prompt, and the bar still shows the place */
    UI_TextBox box = *prompt;
    box.x0 = box.x1 - width;
    prompt->x1 = box.x0 - drawer->row_h * 0.5f;
    const MoTechColor color = color_of(mwui_theme_shared()->color[MWUI_COLOR_TEXT_SUBTLE]);
    return UI_TextEmitClipped(drawer->font, renderer, words, box, UI_TEXT_RIGHT, color, false);
}

/**
 * Draws the pending line behind the prompt and over it the caret at the cursor, in a color of its own so it stands out between
 * two letters. A line wider than its box shows the part that ends at the cursor.
 * @param drawer the layout
 * @param renderer the renderer
 * @param console the console
 * @param box the box
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int draw_prompt(const Drawer *drawer, const MoTechRendererApi *renderer, const MoTechConsole *console, UI_TextBox box)
{
    constexpr size_t lead = sizeof(MOTECH_CONSOLE_PROMPT) - 1;
    char shown[sizeof(MOTECH_CONSOLE_PROMPT) + MOTECH_CONSOLE_LINE_MAX];
    const char *line = motech_console_input_line(console);
    const size_t length = strlen(line);
    memcpy(shown, MOTECH_CONSOLE_PROMPT, lead);
    for (size_t at = 0; at < length;)
        letter_copy(drawer->font, line, length, &at, shown + lead + at);
    shown[lead + length] = '\0';

    const float caret_w = CONSOLE_CARET_SHARE * drawer->row_h;
    size_t caret = lead + motech_console_input_cursor(console);
    float before;
    for (;;) {
        const char at = shown[caret];
        shown[caret] = '\0';
        before = UI_TextMeasure(drawer->font, shown, drawer->row_h);
        shown[caret] = at;
        if (caret == lead || before + caret_w <= box.x1 - box.x0)
            break;
        /* The first letter behind the prompt goes out of sight. */
        size_t letter = 0;
        (void)Com_LetterNext(shown + lead, caret - lead, &letter);
        memmove(shown + lead, shown + lead + letter, strlen(shown + lead + letter) + 1);
        caret -= letter;
    }
    const uint32_t *colors = mwui_theme_shared()->color;
    const int status = UI_TextEmitClipped(drawer->font, renderer, shown, box, UI_TEXT_LEFT,
                                          color_of(colors[MWUI_COLOR_TEXT_FOCUS]), false);
    if (status != MOTECH_OK || before + caret_w > box.x1 - box.x0)
        return status;
    const MoTechRect caret_at = {box.x0 + before - caret_w * 0.5f, box.y0, caret_w, drawer->row_h};
    return fill(renderer, caret_at, color_of(colors[MWUI_COLOR_PAUSE_TEXT]));
}

/**
 * Draws the drop down console: the drawer skin, the log at its scrollback, the scroll bar, the count of newer lines and the
 * prompt with a caret, through draw_9slice, draw_quad and the PNG font atlas. A closed console draws nothing.
 * @param assets the assets
 * @param renderer the renderer
 * @param console the console
 * @param target_w the target width
 * @param target_h the target height
 * @param design_h the design height
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_ConsoleEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console,
                   float target_w, float target_h, float design_h)
{
    if (!assets || !console || !motech_renderer_api_complete(renderer))
        return MOTECH_ERR_INVALID;
    if (!sizes_usable(target_w, target_h, design_h))
        return MOTECH_ERR_INVALID;
    if (!motech_console_is_open(console))
        return MOTECH_OK;
    Drawer drawer;
    int status = drawer_layout(assets, target_w, target_h, design_h, &drawer);
    if (status == MOTECH_OK)
        status = renderer->draw_9slice(renderer->self, &drawer.skin);
    /* A window too narrow to leave any room between the drawer's sides shows the drawer alone. */
    if (status != MOTECH_OK || !has_text(&drawer))
        return status;
    status = draw_log(&drawer, renderer, console);
    if (status == MOTECH_OK)
        status = draw_bar(&drawer, renderer, console);
    UI_TextBox prompt = row_box(&drawer, 0);
    if (status == MOTECH_OK)
        status = draw_cue(&drawer, renderer, console, &prompt);
    if (status == MOTECH_OK)
        status = draw_prompt(&drawer, renderer, console, prompt);
    return status;
}

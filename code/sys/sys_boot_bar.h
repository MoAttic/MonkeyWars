/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_BOOT_BAR_H
#define SYS_BOOT_BAR_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "renderer/r_text_shadow.h"
#include "sys_progress_bar.h"

/* The one loading screen of the start: a left aligned log with one line for each step that has begun, dots that grow behind
 * its name while it runs and Complete or Failed in a column of their own after it, over a single bar from 0 to 100 percent
 * that the whole start fills, with the steps as ranges of it. The whole percent stands behind the bar, and under it the
 * live text of what is being worked on. The text is set in a boot font, a 16 by 6 atlas of cells of the characters 32 to
 * 127 whose glyphs sit left aligned in their cell, each cell in a clear gutter (r_glyph_atlas.h): Sprite 2, the bold menu
 * font of the ROM, or the built in font of the engine before a pack has given that one (sys_boot_font.h). Everything here
 * is a plain function of the target size, the log and the font, so the video start and the menu overlay place the same bar
 * and text, at any size, with no device.
 * Rectangles and boxes are in pixels from the top left. */

enum {
    SYS_BOOT_FONT_COLUMNS = 16,
    SYS_BOOT_FONT_ROWS = 6,
    SYS_BOOT_FONT_FIRST = 32,
    SYS_BOOT_FONT_COUNT = 96,
    /* Sprite 2, the bold menu font of the ROM, holds no space glyph and no spacing: these are its gap and space, in
     * atlas pixels. */
    SYS_BOOT_HUD_SPACING = 2,
    SYS_BOOT_HUD_SPACE = 10,
    SYS_BOOT_TEXT_MAX = 64,
    /* The least height of a capital of the loading text, in target pixels. */
    SYS_BOOT_CAPITAL_LEAST = 6,
    /* The dots behind the name of a running step: one, two, three and one again, each for this many milliseconds. */
    SYS_BOOT_DOTS = 3,
    SYS_BOOT_DOT_MS = 300
};

/* Takes the colour out of the RGBA pixels of a font: each keeps its brightness as grey and its alpha, so a tint shows as
 * itself and no warm pixel of the cartridge's glyphs is left. */
static inline void sys_boot_font_neutral(uint8_t *rgba, size_t pixels) {
    for (size_t i = 0; i < pixels; ++i) {
        uint8_t *px = rgba + 4u * i;
        const uint8_t red_green = px[0] > px[1] ? px[0] : px[1];
        px[0] = px[1] = px[2] = red_green > px[2] ? red_green : px[2];
    }
}

/* A boot font over a borrowed RGBA atlas: the cell size, the clear texels on each side of a cell, the inked columns of
 * each character and the inked rows of each glyph inside its cell (bottom is one past the last inked row, a blank glyph has
 * top at or past bottom). */
typedef struct SysBootFont {
    const uint8_t *rgba;
    uint32_t width, height;
    uint32_t cell_w, cell_h;
    uint32_t gutter;
    int letter_spacing; /* the gap after each glyph, in atlas pixels, from the archive's metrics */
    bool smooth;        /* glyphs with soft edges that take any size, where pixel glyphs take whole multiples */
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    uint8_t ink_top[SYS_BOOT_FONT_COUNT];
    uint8_t ink_bottom[SYS_BOOT_FONT_COUNT];
} SysBootFont;

/* The first column of a glyph's cell in the atlas, past its gutter. */
static inline uint32_t sys_boot_cell_x(const SysBootFont *font, unsigned glyph) {
    return (glyph % SYS_BOOT_FONT_COLUMNS) * (font->cell_w + 2u * font->gutter) + font->gutter;
}

/* The first row of a glyph's cell in the atlas, past its gutter. */
static inline uint32_t sys_boot_cell_y(const SysBootFont *font, unsigned glyph) {
    return (glyph / SYS_BOOT_FONT_COLUMNS) * (font->cell_h + 2u * font->gutter) + font->gutter;
}

/* Finds the first row of a glyph that has ink and the row after its last one. A glyph with none has them the wrong way
 * round. */
static inline void sys_boot_glyph_ink(SysBootFont *font, unsigned glyph) {
    const uint32_t x0 = sys_boot_cell_x(font, glyph), y0 = sys_boot_cell_y(font, glyph);
    uint32_t top = font->cell_h, bottom = 0;
    for (uint32_t y = 0; y < font->cell_h; ++y)
        for (uint32_t x = 0; x < font->widths[glyph]; ++x)
            if (font->rgba[((size_t)(y0 + y) * font->width + x0 + x) * 4u + 3u] != 0) {
                if (y < top)
                    top = y;
                if (y + 1u > bottom)
                    bottom = y + 1u;
            }
    font->ink_top[glyph] = (uint8_t)top;
    font->ink_bottom[glyph] = (uint8_t)bottom;
}

/* Binds a font to an atlas, the gutter on each side of its cells and its widths. False for an atlas that is not a whole
 * number of 16 by 6 cells with their gutters, no gutter, no pixels, or a width past the cell. The pixels stay borrowed. */
static inline bool sys_boot_font_init(SysBootFont *font, const uint8_t *rgba, uint32_t width, uint32_t height,
                                      uint32_t gutter, const uint8_t widths[SYS_BOOT_FONT_COUNT], int letter_spacing) {
    if (!font || !rgba || !widths || width == 0 || height == 0 || width % SYS_BOOT_FONT_COLUMNS != 0 ||
        height % SYS_BOOT_FONT_ROWS != 0)
        return false;
    const uint32_t pitch_w = width / SYS_BOOT_FONT_COLUMNS, pitch_h = height / SYS_BOOT_FONT_ROWS;
    const uint32_t least = pitch_w < pitch_h ? pitch_w : pitch_h;
    if (gutter == 0 || gutter > (least - 1u) / 2u)
        return false;
    const uint32_t cell_w = pitch_w - 2u * gutter, cell_h = pitch_h - 2u * gutter;
    if (cell_h > 255u)
        return false;
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        if (widths[i] > cell_w)
            return false;
    font->rgba = rgba;
    font->width = width;
    font->height = height;
    font->cell_w = cell_w;
    font->cell_h = cell_h;
    font->gutter = gutter;
    font->letter_spacing = letter_spacing;
    font->smooth = false;
    memcpy(font->widths, widths, SYS_BOOT_FONT_COUNT);
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; ++i)
        sys_boot_glyph_ink(font, i);
    return true;
}

/* One glyph quad: where it lands in target pixels and the part of the atlas it shows (0 to 1). */
typedef struct {
    float x, y, w, h;
    float u0, v0, u1, v1;
} SysBootGlyph;

/* A laid out line: its glyphs and the box its ink covers. */
typedef struct {
    SysBootGlyph glyphs[SYS_BOOT_TEXT_MAX];
    uint32_t count;
    float left, top, right, bottom;
} SysBootText;

/* The advance of a glyph in atlas pixels: its width from the archive's metrics plus the font's letter spacing, as the menu
 * text (ui_text.h) lays a line out. 0 for a character outside the atlas. */
static inline float sys_boot_advance(const SysBootFont *font, char c) {
    const unsigned index = (unsigned char)c - SYS_BOOT_FONT_FIRST;
    if (index >= SYS_BOOT_FONT_COUNT)
        return 0.0f;
    return (float)font->widths[index] + (float)font->letter_spacing;
}

/* The atlas rows the ink of a line covers, from *top to one past the last. False for a character outside the atlas or a
 * line with no ink. */
static inline bool sys_boot_ink_rows(const SysBootFont *font, const char *text, uint32_t *top, uint32_t *bottom) {
    *top = font->cell_h;
    *bottom = 0;
    for (; *text; ++text) {
        const unsigned char c = (unsigned char)*text;
        if (c < SYS_BOOT_FONT_FIRST || c >= SYS_BOOT_FONT_FIRST + SYS_BOOT_FONT_COUNT)
            return false;
        const unsigned index = c - SYS_BOOT_FONT_FIRST;
        if (c == ' ' || font->widths[index] == 0 || font->ink_top[index] >= font->ink_bottom[index])
            continue;
        if (font->ink_top[index] < *top)
            *top = font->ink_top[index];
        if (font->ink_bottom[index] > *bottom)
            *bottom = font->ink_bottom[index];
    }
    return *bottom > *top;
}

/* The atlas rows a period, a comma or a hyphen moves down in a font that keeps every glyph at the top of its cell, such as
 * the prompt font: a period and a comma stand on the foot of the capitals and a hyphen at their middle. 0 for any other
 * character and for a font that already places it. */
static inline float sys_boot_punctuation_rows(const SysBootFont *font, char c) {
    const unsigned capital = 'H' - SYS_BOOT_FONT_FIRST, index = (unsigned char)c - SYS_BOOT_FONT_FIRST;
    if ((c != '.' && c != ',' && c != '-') || font->ink_top[capital] >= font->ink_bottom[capital] ||
        font->ink_top[index] > font->ink_top[capital])
        return 0.0f;
    const float rows = c == '-' ? ((float)font->ink_top[capital] + (float)font->ink_bottom[capital] -
                                   (float)font->ink_top[index] - (float)font->ink_bottom[index]) * 0.5f
                                : (float)font->ink_bottom[capital] - (float)font->ink_bottom[index];
    return fmaxf(rows, 0.0f);
}

/* True for a character of the atlas that draws something. */
static inline bool sys_boot_inked(const SysBootFont *font, char c) {
    const unsigned index = (unsigned char)c - SYS_BOOT_FONT_FIRST;
    if (c == ' ' || index >= SYS_BOOT_FONT_COUNT)
        return false;
    return font->widths[index] > 0 && font->ink_top[index] < font->ink_bottom[index];
}

/* Measures a line at the size of the atlas up to the right end of its ink. 0 for a character outside the atlas or a line
 * with no ink. */
static inline float sys_boot_ink_right(const SysBootFont *font, const char *text) {
    float pen = 0.0f, ink_right = 0.0f;
    for (; *text; ++text) {
        const unsigned index = (unsigned char)*text - SYS_BOOT_FONT_FIRST;
        if (index >= SYS_BOOT_FONT_COUNT)
            return 0.0f;
        if (sys_boot_inked(font, *text))
            ink_right = pen + (float)font->widths[index];
        pen += sys_boot_advance(font, *text);
    }
    return ink_right;
}

/* Lays a line out so the box its ink covers is centred on (cx, cy), `ink_h` target pixels tall and no wider than `max_w`
 * (the glyphs shrink together when the line is wider). The ink box is whole pixels at its top and left, so it centres to
 * within half a pixel on each axis. False for an empty line, a character outside the atlas, a line past SYS_BOOT_TEXT_MAX,
 * a line with no ink, or a size that is not above zero. */
static inline bool sys_boot_text_layout(const SysBootFont *font, const char *text, float cx, float cy, float max_w,
                                        float ink_h, SysBootText *out) {
    if (!font || !font->rgba || !text || !out || !(ink_h > 0.0f) || !(max_w > 0.0f))
        return false;
    *out = (SysBootText){0};
    const size_t length = strlen(text);
    uint32_t top = 0, bottom = 0;
    if (length == 0 || length > SYS_BOOT_TEXT_MAX || !sys_boot_ink_rows(font, text, &top, &bottom))
        return false;
    const float ink_right = sys_boot_ink_right(font, text);
    if (!(ink_right > 0.0f))
        return false;
    const float ink_rows = (float)(bottom - top);
    float scale = ink_h / ink_rows;
    if (ink_right * scale > max_w)
        scale = max_w / ink_right;
    const float ink_w = ink_right * scale, height = ink_rows * scale;
    const float left = roundf(cx - ink_w * 0.5f), top_y = roundf(cy - height * 0.5f);
    float pen = 0.0f;
    for (size_t i = 0; i < length; ++i) {
        const unsigned index = (unsigned char)text[i] - SYS_BOOT_FONT_FIRST;
        if (index < SYS_BOOT_FONT_COUNT && sys_boot_inked(font, text[i])) {
            const float cell_x = (float)sys_boot_cell_x(font, index);
            const float cell_y = (float)sys_boot_cell_y(font, index);
            out->glyphs[out->count++] = (SysBootGlyph){
                .x = left + pen * scale,
                .y = top_y + sys_boot_punctuation_rows(font, text[i]) * scale,
                .w = (float)font->widths[index] * scale,
                .h = height,
                .u0 = cell_x / (float)font->width,
                .v0 = (cell_y + (float)top) / (float)font->height,
                .u1 = (cell_x + (float)font->widths[index]) / (float)font->width,
                .v1 = (cell_y + (float)bottom) / (float)font->height,
            };
        }
        pen += sys_boot_advance(font, text[i]);
    }
    out->left = left;
    out->top = top_y;
    out->right = left + ink_w;
    out->bottom = top_y + height;
    return true;
}

/* Lays a line out with its capitals `capital_h` tall and their top at `top`, centred on cx, so a character taller or lower
 * than the capitals does not change their size. A line wider than max_w shrinks to it. False as sys_boot_text_layout. */
static inline bool sys_boot_capital_layout(const SysBootFont *font, const char *text, float cx, float top, float capital_h,
                                           float max_w, SysBootText *out) {
    uint32_t capital_top = 0, capital_bottom = 0, ink_top = 0, ink_bottom = 0;
    if (!font || !text || !sys_boot_ink_rows(font, "H", &capital_top, &capital_bottom) ||
        !sys_boot_ink_rows(font, text, &ink_top, &ink_bottom))
        return false;
    float scale = capital_h / (float)(capital_bottom - capital_top);
    const float middle = ((float)ink_top + (float)ink_bottom) * 0.5f - (float)capital_top;
    if (!sys_boot_text_layout(font, text, cx, top + middle * scale, INFINITY, (float)(ink_bottom - ink_top) * scale, out))
        return false;
    if (!(out->right - out->left > max_w))
        return true;
    scale *= max_w / (out->right - out->left);
    return sys_boot_text_layout(font, text, cx, top + middle * scale, INFINITY, (float)(ink_bottom - ink_top) * scale, out);
}

/* As sys_boot_capital_layout, with the left edge of the line at `left`. */
static inline bool sys_boot_left_layout(const SysBootFont *font, const char *text, float left, float top, float capital_h,
                                        float max_w, SysBootText *out) {
    if (!sys_boot_capital_layout(font, text, 0.0f, top, capital_h, max_w, out))
        return false;
    const float shift = roundf(left) - out->left;
    for (uint32_t i = 0; i < out->count; ++i)
        out->glyphs[i].x += shift;
    out->left += shift;
    out->right += shift;
    return true;
}

/* The stages of the start, in order. The unpack stage is empty on a start that finds the packs installed. */
typedef enum {
    SYS_BOOT_STAGE_VERIFY = 0,
    SYS_BOOT_STAGE_UNPACK,
    SYS_BOOT_STAGE_ASSETS,
    SYS_BOOT_STAGE_SHADERS,
    SYS_BOOT_STAGE_COUNT
} SysBootStage;

/* The prompt under the bar held after a start that unpacked a ROM. */
#define SYS_BOOT_HOLD_PROMPT "Press any button"
/* The live text of a start that has nothing left to do. */
#define SYS_BOOT_READY "Ready"

/* What the stage is doing. The unpack stage is followed by the name of its ROM. */
static inline const char *sys_boot_stage_label(SysBootStage stage) {
    switch (stage) {
    case SYS_BOOT_STAGE_VERIFY: return "Verifying ROM packs";
    case SYS_BOOT_STAGE_UNPACK: return "Extracting";
    case SYS_BOOT_STAGE_ASSETS: return "Loading game assets";
    case SYS_BOOT_STAGE_SHADERS: return "Preparing shaders";
    default: return nullptr;
    }
}

/* The range of the one bar each stage fills. The ranges follow each other without a gap from 0.0 to 1.0 and the last
 * stage, preparing shaders, ends the bar. */
typedef struct SysBootPlan {
    float start[SYS_BOOT_STAGE_COUNT];
    float end[SYS_BOOT_STAGE_COUNT];
    bool failed[SYS_BOOT_STAGE_COUNT]; /* the stage ended without its result, and the start went on */
} SysBootPlan;

static inline SysBootPlan sys_boot_plan(bool unpack) {
    static const float with_unpack[SYS_BOOT_STAGE_COUNT + 1] = {0.0f, 0.04f, 0.66f, 0.70f, 1.0f};
    static const float installed[SYS_BOOT_STAGE_COUNT + 1] = {0.0f, 0.10f, 0.10f, 0.20f, 1.0f};
    const float *edges = unpack ? with_unpack : installed;
    SysBootPlan plan = {0};
    for (int i = 0; i < SYS_BOOT_STAGE_COUNT; ++i) {
        plan.start[i] = edges[i];
        plan.end[i] = edges[i + 1];
    }
    return plan;
}

/* The place of a stage's own progress (0.0 to 1.0, held to that) on the one bar. */
static inline float sys_boot_fraction(const SysBootPlan *plan, SysBootStage stage, float local) {
    if (!plan || (unsigned)stage >= SYS_BOOT_STAGE_COUNT)
        return 0.0f;
    return plan->start[stage] + sys_progress_clamp(local) * (plan->end[stage] - plan->start[stage]);
}

/* The whole percent of a fraction: 0 to 100, 100 only when it is full. */
static inline int sys_boot_percent(float fraction) {
    const float clamped = sys_progress_clamp(fraction);
    if (clamped >= 1.0f)
        return 100;
    const int percent = (int)(clamped * 100.0f);
    return percent > 99 ? 99 : percent;
}

/* Whether work that reports itself faster than a screen shows it draws a frame now: one display frame after the last, and
 * nine times what the last one cost, so the frames take a tenth of the work's time at most. A slow device still gets four
 * frames a second. A clock that went back draws. */
static inline bool sys_boot_frame_due(uint64_t now_ns, uint64_t last_ns, uint64_t cost_ns) {
    const uint64_t least = 16000000u, most = 250000000u;
    uint64_t wait = cost_ns > most / 9u ? most : cost_ns * 9u;
    if (wait < least)
        wait = least;
    return last_ns == 0 || now_ns < last_ns || now_ns - last_ns >= wait;
}

/* The height the capitals of the loading text take on a target, in pixels. */
static inline float sys_boot_text_height(uint32_t height) {
    return fmaxf((float)height * 0.03f, (float)SYS_BOOT_CAPITAL_LEAST);
}

/* The most lines the log holds: one for each stage. */
enum { SYS_BOOT_LOG_LINES = SYS_BOOT_STAGE_COUNT };

/* Where a step of the log stands. A step that has not begun has no line. */
typedef enum { SYS_BOOT_STEP_RUNNING = 0, SYS_BOOT_STEP_DONE, SYS_BOOT_STEP_FAILED } SysBootStep;

/* What the state column says of a step: nothing while it runs. */
static inline const char *sys_boot_step_state(SysBootStep step) {
    if (step == SYS_BOOT_STEP_DONE)
        return "Complete";
    return step == SYS_BOOT_STEP_FAILED ? "Failed" : "";
}

/* One line of the log: what the step does and where it stands. */
typedef struct {
    char name[SYS_BOOT_TEXT_MAX + 1];
    SysBootStep step;
} SysBootLine;

/* What one frame of the loading screen says: the fill of the bar, the live text and the prompt under it and the lines from
 * the first step down. */
typedef struct SysBootLog {
    float fraction;
    uint32_t dots; /* behind the name of each running step, 1 to SYS_BOOT_DOTS */
    char activity[SYS_BOOT_TEXT_MAX + 1];
    const char *prompt; /* nullptr for none */
    uint32_t count;
    SysBootLine line[SYS_BOOT_LOG_LINES];
} SysBootLog;

/* The dots a running step shows at a time. */
static inline uint32_t sys_boot_dots(uint64_t milliseconds) {
    return 1u + (uint32_t)(milliseconds / SYS_BOOT_DOT_MS % SYS_BOOT_DOTS);
}

/* Sets the live part of a frame: the dots of the time and the text of what is being worked on, nullptr for none. A
 * character a boot font does not hold shows as a question mark, so no file name takes the screen down. */
static inline void sys_boot_log_live(SysBootLog *log, const char *activity, uint64_t milliseconds) {
    log->dots = sys_boot_dots(milliseconds);
    size_t length = 0;
    for (; activity && activity[length] && length < SYS_BOOT_TEXT_MAX; ++length) {
        const unsigned index = (unsigned char)activity[length] - (unsigned)SYS_BOOT_FONT_FIRST;
        log->activity[length] = index < SYS_BOOT_FONT_COUNT ? activity[length] : '?';
    }
    log->activity[length] = '\0';
}

/* Adds a line under the log, cut to what a line holds with the dots behind it. A full log takes no more. */
static inline void sys_boot_log_add(SysBootLog *log, const char *name, SysBootStep step) {
    if (log->count >= SYS_BOOT_LOG_LINES)
        return;
    SysBootLine *line = &log->line[log->count++];
    line->step = step;
    const int room = SYS_BOOT_TEXT_MAX - (step == SYS_BOOT_STEP_RUNNING ? SYS_BOOT_DOTS : 0);
    Com_Text(line->name, sizeof line->name, "%.*s", room, name);
}

/* The log at a fraction of the whole bar: one line for each stage of the plan that holds a part of the bar and that
 * the bar has reached, running while the bar is in it, then complete, or failed where the plan says so. `rom` names the
 * ROM of this start, nullptr or "" before it is known or when none is extracted. */
static inline void sys_boot_log(const SysBootPlan *plan, float fraction, const char *rom, SysBootLog *out) {
    *out = (SysBootLog){.fraction = sys_progress_clamp(fraction), .dots = 1u};
    const bool named = rom && rom[0];
    for (int s = 0; plan && s < SYS_BOOT_STAGE_COUNT; ++s) {
        const float span = plan->end[s] - plan->start[s];
        if (!(span > 0.0f) || out->fraction < plan->start[s])
            continue;
        char name[SYS_BOOT_TEXT_MAX + 1];
        if (s == SYS_BOOT_STAGE_UNPACK)
            Com_Text(name, sizeof name, "%s %.24s", sys_boot_stage_label(SYS_BOOT_STAGE_UNPACK), named ? rom : "ROM");
        else
            Com_Text(name, sizeof name, "%s", sys_boot_stage_label((SysBootStage)s));
        SysBootStep step = out->fraction >= plan->end[s] ? SYS_BOOT_STEP_DONE : SYS_BOOT_STEP_RUNNING;
        if (plan->failed[s])
            step = SYS_BOOT_STEP_FAILED;
        sys_boot_log_add(out, name, step);
    }
}

/* The colour of a step's name, or of its state: Complete is a muted white, the rest is white. No line of the loading screen
 * has a warm colour. */
static inline void sys_boot_color(SysBootStep step, bool state, uint8_t rgb[3]) {
    static const uint8_t white[3] = {255, 255, 255}, muted[3] = {204, 205, 210};
    memcpy(rgb, state && step == SYS_BOOT_STEP_DONE ? muted : white, 3);
}

/* One line of a frame: its two columns and the black that covers every state of it. */
typedef struct {
    SysBootText name, state; /* a line with no state has no state glyphs */
    SysBootStep step;
    SysBarRect patch;
} SysBootRow;

/* Everything one frame of the loading screen draws. */
typedef struct {
    SysProgressBar bar;
    uint32_t count;
    SysBootRow rows[SYS_BOOT_LOG_LINES];
    SysBootText percent;  /* the whole percent, between the right end of the bar and the margin */
    SysBootText activity; /* the live text, under the bar and set in a little */
    SysBootText prompt;   /* under the live text, no glyphs without one */
    SysBarRect live_patch; /* the black under the bar, the percent and the two texts */
} SysBootScene;

/* Lays out the name of a running step with its dots behind it. The line is always sized with every dot and shows the first
 * `dots` of them, so no letter moves as they grow. */
static inline bool sys_boot_running_layout(const SysBootFont *font, const char *name, uint32_t dots, float left, float top,
                                           float capital_h, float max_w, SysBootText *out) {
    char text[SYS_BOOT_TEXT_MAX + 1];
    Com_Text(text, sizeof text, "%.*s...", SYS_BOOT_TEXT_MAX - SYS_BOOT_DOTS, name);
    if (!sys_boot_left_layout(font, text, left, top, capital_h, max_w, out))
        return false;
    const unsigned dot = '.' - SYS_BOOT_FONT_FIRST;
    if (dots >= SYS_BOOT_DOTS || font->widths[dot] == 0 || font->ink_top[dot] >= font->ink_bottom[dot])
        return true;
    out->count -= SYS_BOOT_DOTS - dots;
    out->right = out->glyphs[out->count - 1u].x + out->glyphs[out->count - 1u].w;
    return true;
}

/* Lays out the live text with its left edge at `left` and drops the characters past `right`: a text of any length keeps the
 * size of its letters, so the ones that follow each other quickly do not jump. A text with no ink shows nothing. */
static inline void sys_boot_activity_layout(const SysBootFont *font, const char *text, float left, float right, float top,
                                            float capital_h, SysBootText *out) {
    if (!sys_boot_left_layout(font, text, left, top, capital_h, INFINITY, out)) {
        *out = (SysBootText){0};
        return;
    }
    while (out->count > 0 && out->glyphs[out->count - 1u].x + out->glyphs[out->count - 1u].w > right)
        --out->count;
    out->right = out->count > 0 ? out->glyphs[out->count - 1u].x + out->glyphs[out->count - 1u].w : left;
}

/* Lays out the whole percent on the middle of the bar, its right edge at `right`. Its letters keep the size a full bar's
 * "100%" fits the room behind the bar with. */
static inline bool sys_boot_percent_layout(const SysBootFont *font, float fraction, SysBarRect track, float right,
                                           float capital_h, SysBootText *out) {
    const float room = fmaxf(right - (float)track.x - (float)track.width - capital_h * 0.5f, 1.0f);
    SysBootText full;
    if (!sys_boot_left_layout(font, "100%", 0.0f, 0.0f, capital_h, INFINITY, &full))
        return false;
    const float letters = capital_h * fminf(1.0f, room / full.right);
    const float top = (float)track.y + ((float)track.height - letters) * 0.5f;
    char percent[8];
    Com_Text(percent, sizeof percent, "%d%%", sys_boot_percent(fraction));
    return sys_boot_left_layout(font, percent, 0.0f, top, letters, INFINITY, &full) &&
           sys_boot_left_layout(font, percent, floorf(right - full.right), top, letters, INFINITY, out);
}

/* Where the log of a frame stands. */
typedef struct {
    float left, column, right; /* left edge of the names, of the states, and the right margin */
    float capital_h, pad;      /* height of the capitals and the black around a line */
} SysBootColumns;

/* Lays out one line of the log with its top at `top`: its name, its state and the black that covers every state of it. */
static inline bool sys_boot_row_layout(const SysBootFont *font, const SysBootLine *line, uint32_t dots,
                                       const SysBootColumns *at, float top, SysBootRow *row) {
    const char *state = sys_boot_step_state(line->step);
    const float room = at->column - at->capital_h - at->left;
    const bool named = line->step == SYS_BOOT_STEP_RUNNING
                           ? sys_boot_running_layout(font, line->name, dots, at->left, top, at->capital_h, room, &row->name)
                           : sys_boot_left_layout(font, line->name, at->left, top, at->capital_h, room, &row->name);
    if (!named)
        return false;
    if (state[0] &&
        !sys_boot_left_layout(font, state, at->column, top, at->capital_h, at->right - at->column, &row->state))
        return false;
    row->step = line->step;
    row->patch = (SysBarRect){.x = (int32_t)floorf(at->left - at->pad), .y = (int32_t)floorf(top - at->pad),
                              .width = (uint32_t)ceilf(at->right - at->left + 2.0f * at->pad),
                              .height = (uint32_t)ceilf(at->capital_h + 2.0f * at->pad)};
    return true;
}

/* The height of the capitals on a target. A font of pixel glyphs takes a whole multiple of its rows, so every stroke is
 * scaled alike. */
static inline float sys_boot_capital_height(const SysBootFont *font, float rows, uint32_t height) {
    const float text_h = sys_boot_text_height(height);
    return font->smooth ? text_h : rows * fmaxf(1.0f, roundf(text_h / rows));
}

/* Lays out a frame on a target: the log from near the top, left aligned with the bar, its states in a second column, the
 * bar of sys_progress_boot_track filled to the log's fraction with its whole percent behind it, and under the bar the live
 * text and the prompt. Each line keeps its place. The capitals are sys_boot_text_height tall, and in a font of pixel glyphs
 * a whole multiple of their atlas rows so every stroke is scaled alike. A target too low for the log over the bar or the
 * texts under it has no text. False for a target with no track, no font, or a line the font cannot set. */
static inline bool sys_boot_scene(const SysBootFont *font, uint32_t width, uint32_t height, const SysBootLog *log,
                                  SysBootScene *out) {
    if (!font || !log || !out || log->count > SYS_BOOT_LOG_LINES)
        return false;
    *out = (SysBootScene){0};
    const SysBarRect track = sys_progress_boot_track(width, height);
    if (track.width == 0 || track.height == 0)
        return false;
    out->bar = sys_progress_bar(track, log->fraction);
    uint32_t capital_top = 0, capital_bottom = 0;
    if (!sys_boot_ink_rows(font, "H", &capital_top, &capital_bottom))
        return false;
    const float capital_h = sys_boot_capital_height(font, (float)(capital_bottom - capital_top), height);
    const float pitch = capital_h * 2.5f, first = roundf((float)height * 0.12f);
    const float foot = (float)track.y + (float)track.height;
    const float live_top = floorf(foot + capital_h * 0.9f), prompt_top = floorf(live_top + capital_h * 2.3f);
    if (first + pitch * (float)SYS_BOOT_LOG_LINES > (float)track.y || prompt_top + capital_h > (float)height)
        return true;
    const float left = (float)track.x, column = roundf((float)width * 0.485f);
    const float right = fmaxf((float)width - left, left + (float)track.width);
    const float pad = ceilf(fmaxf(capital_h * 0.35f, R_TextShadowOffset((float)height)));
    const SysBootColumns at = {.left = left, .column = column, .right = right, .capital_h = capital_h, .pad = pad};
    for (uint32_t i = 0; i < log->count; ++i) {
        if (!sys_boot_row_layout(font, &log->line[i], log->dots, &at, first + pitch * (float)i, &out->rows[i]))
            return false;
        ++out->count;
    }
    if (!sys_boot_percent_layout(font, log->fraction, track, right, capital_h, &out->percent))
        return false;
    if (log->prompt && !sys_boot_left_layout(font, log->prompt, left, prompt_top, capital_h, right - left, &out->prompt))
        return false;
    sys_boot_activity_layout(font, log->activity, left + capital_h, right, live_top, capital_h, &out->activity);
    const float above = fminf((float)track.y, out->percent.top) - pad;
    out->live_patch = (SysBarRect){.x = (int32_t)floorf(left - pad), .y = (int32_t)floorf(above),
                                   .width = (uint32_t)ceilf(right - left + 2.0f * pad),
                                   .height = (uint32_t)ceilf(prompt_top + capital_h + pad - above)};
    return true;
}

#endif

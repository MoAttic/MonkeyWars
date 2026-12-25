/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Glyph advances and bounds, refusal and truncation over narrow and ultra wide boxes, the HUD line
 * layout, and every prompt mark of every cart turned into the cap and words of a keyboard and of
 * each pad family. */
#include <float.h>
#include <stdio.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_seat.h"
#include "input/tests/in_test_support.h"
#include "motech/engine.h"
#include "renderer/r_font.h"
#include "renderer/r_glyph.h"
#include "uco_recorder.h"
#include "ui/button_icons.h"
#include "ui/prompt_line.h"
#include "ui/prompt_marks.h"
#include "ui/steel_caps.h"
#include "ui_test_pack.h"

static const MoTechColor white = {255, 255, 255, 255};

/* Widths 1 to 4 by glyph and one pixel of spacing, so a wrong index or a missed space shows. */
static void uneven_font(const UcoAssets *fx, UI_Font *font) {
    UI_FontMetrics m = fx->metrics;
    for (unsigned i = 0; i < UI_FONT_COUNT; ++i)
        m.widths[i] = (int8_t)(1 + i % UCO_CELL_W);
    m.letter_spacing = 1;
    const MoTechImage *const banks[UCO_BANKS] = {&fx->atlas, &fx->atlas, &fx->atlas};
    Test_Check(UI_FontInit(font, banks, &m) == MOTECH_OK, "the uneven font binds");
}

static float archive_width(const char *line) {
    int total = 0;
    for (size_t i = 0; line[i]; ++i) {
        unsigned char c = (unsigned char)line[i];
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        total += 1 + (int)((c - UI_FONT_FIRST) % UCO_CELL_W) + (i ? 1 : 0);
    }
    return (float)total;
}

static void check_measure_and_layout(const UI_Font *font) {
    const char *line = "Press 'A' to go, 0123456789";
    const float wide = archive_width(line);
    for (size_t i = 0; i < UCO_SIZE_COUNT; ++i) {
        const float h = (float)uco_sizes[i].height * 0.035f;
        const float width = UI_TextMeasure(font, line, h);
        Test_Check(fabsf(width - wide * h / UCO_CELL_H) < 0.001f * width,
                   "the width follows the glyph advances");
        const float room = (float)uco_sizes[i].width;
        const UI_TextBox box = {0.0f, 10.0f, room, 10.0f + h};
        float left[3], scale, gh, top;
        for (int a = UI_TEXT_LEFT; a <= UI_TEXT_RIGHT; ++a) {
            const int status =
                UI_TextLayout(font, line, box, (UI_TextAlign)a, &left[a], &scale, &gh, &top);
            Test_Check(status == (width <= room ? MOTECH_OK : MOTECH_ERR_FULL),
                       "a line is laid out or refused");
            if (status != MOTECH_OK)
                break;
            Test_Check(gh == box.y1 - box.y0 && top == roundf(box.y0),
                       "the glyph box is the line box");
        }
        if (width <= room)
            Test_Check(left[0] == 0.0f && left[1] == roundf((room - width) * 0.5f) &&
                           left[2] == roundf(room - width),
                       "left, centre and right place the measured width");
    }
    Test_Check(UI_TextMeasure(font, "abc", 16.0f) == UI_TextMeasure(font, "ABC", 16.0f),
               "letters have one case");
    Test_Check(UI_TextMeasure(font, "", 16.0f) == 0.0f, "an empty line has no width");
    Test_Check(UI_TextMeasure(font, "a\nb", 16.0f) < 0.0f &&
                   UI_TextMeasure(font, "\xc3\xa9", 16.0f) < 0.0f &&
                   UI_TextMeasure(font, "a", 0.0f) < 0.0f &&
                   UI_TextMeasure(font, "a", NAN) < 0.0f &&
                   UI_TextMeasure(font, "a", INFINITY) < 0.0f &&
                   UI_TextMeasure(nullptr, "a", 16.0f) < 0.0f,
               "what cannot be measured is refused");

    float left, scale, gh, top;
    const float exact = archive_width("AB");
    Test_Check(UI_TextLayout(font, "AB", (UI_TextBox){0, 0, exact, UCO_CELL_H}, UI_TEXT_LEFT, &left,
                             &scale, &gh, &top) == MOTECH_OK &&
                   UI_TextLayout(font, "AB", (UI_TextBox){0, 0, exact - 0.01f, UCO_CELL_H},
                                 UI_TEXT_LEFT, &left, &scale, &gh, &top) == MOTECH_ERR_FULL,
               "a line fits to its last pixel and no further");
    const UI_TextBox bad[] = {
        {0, 0, 0, 8}, {0, 0, 8, 0}, {8, 0, 0, 8}, {0, 0, NAN, 8}, {-FLT_MAX, 0, FLT_MAX, 8}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(UI_TextLayout(font, "A", bad[i], UI_TEXT_LEFT, &left, &scale, &gh, &top) ==
                       MOTECH_ERR_INVALID,
                   "an unusable box is refused");
}

/* The words a clipped draw shows are the longest head or tail that measures inside the box. */
static void check_clipped_box(const UI_Font *font, UcoRecorder *rec, const char *line, float room,
                              bool tail) {
    uco_recorder_clear(rec);
    const MoTechRendererApi api = uco_api(rec);
    const UI_TextBox box = {0, 0, room, UCO_CELL_H};
    Test_Check(UI_TextEmitClipped(font, &api, line, box, UI_TEXT_LEFT, white, tail) == MOTECH_OK,
               "a cut line draws");

    char shown[UI_TEXT_CLIP_MAX];
    const size_t whole = strlen(line);
    size_t length = whole < sizeof shown - 1 ? whole : sizeof shown - 1;
    const char *start = tail ? line + whole - length : line;
    for (;; --length) {
        const size_t skip =
            tail ? (whole < sizeof shown - 1 ? whole : sizeof shown - 1) - length : 0;
        memcpy(shown, start + skip, length);
        shown[length] = '\0';
        for (size_t i = 0; i < length; ++i)
            if ((unsigned char)shown[i] < 32 || (unsigned char)shown[i] > 127)
                shown[i] = '?';
        if (!length || archive_width(shown) <= room + 0.001f)
            break;
    }
    size_t n = 0;
    for (size_t i = 0; i < length; ++i) {
        if (shown[i] == ' ')
            continue;
        const char c = shown[i] >= 'a' && shown[i] <= 'z' ? (char)(shown[i] - 'a' + 'A') : shown[i];
        Test_Check(n < rec->glyph_count && rec->glyphs[n].c == c,
                   "the drawn words are the longest that fit");
        Test_Check(rec->glyphs[n].dst.x >= 0.0f &&
                       rec->glyphs[n].dst.x + rec->glyphs[n].dst.w <= room + 1.0f,
                   "a cut line stays in its box");
        ++n;
    }
    Test_Check(n == rec->glyph_count, "nothing past the cut is drawn");
}

static void check_clipping(const UcoAssets *fx, const UI_Font *font) {
    static UcoRecorder rec;
    rec.font_atlas = &fx->atlas;
    static char huge[5000];
    for (size_t i = 0; i < sizeof huge - 1; ++i)
        huge[i] = (char)('A' + i % 26);
    const char *lines[] = {
        "the quick brown fox", "a\001b\nc\xf0\x9f\x98\x80 d", "    ", "W", "", huge};
    const float rooms[] = {0.5f, 1.0f, 3.0f, 9.0f, 37.0f, 419.0f, 20000.0f};
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i)
        for (size_t r = 0; r < sizeof rooms / sizeof *rooms; ++r) {
            check_clipped_box(font, &rec, lines[i], rooms[r], false);
            check_clipped_box(font, &rec, lines[i], rooms[r], true);
        }
    const MoTechRendererApi api = uco_api(&rec);
    uco_recorder_clear(&rec);
    Test_Check(UI_TextEmit(font, &api, "a\nb", (UI_TextBox){0, 0, 100, 8}, UI_TEXT_LEFT, white) ==
                       MOTECH_ERR_FORMAT &&
                   UI_TextEmit(font, &api, "TOO WIDE", (UI_TextBox){0, 0, 2, 8}, UI_TEXT_LEFT,
                               white) == MOTECH_ERR_FULL &&
                   rec.quads == 0,
               "a menu line never wraps or squeezes: it is refused and nothing is drawn");
}

static void check_hud_layout(void) {
    const uint8_t texels[8] = {0};
    const char *known = "0AILMT.!";
    for (const char *c = known; *c; ++c)
        R_FontRememberCell(0, (unsigned char)*c, texels, 4, 4, 10);
    R_FontRememberCell(1, 'I', texels, 4, 4, 10);
    R_FontRememberCell(1, '0', texels, 4, 4, 10);
    const float unit = R_GlyphAdvance(10, 2.0f);
    R_FontPlace places[8];
    size_t count = 99;
    Test_Check(R_FontLayout(0, "I M.AT", 5.0f, 7.0f, 2.0f, places, 8, &count) == MOTECH_OK &&
                   count == 5,
               "a line lays out, its space drawn by no glyph");
    const float steps[] = {0.0f, 0.5f + 0.5f, 1.2f, 0.4f, 0.8f};
    float pen = 5.0f;
    for (size_t i = 0; i < count; ++i) {
        pen += unit * steps[i];
        Test_Check(fabsf(places[i].x - pen) < 0.001f && places[i].y == 7.0f &&
                       places[i].w == 8.0f && places[i].h == 8.0f,
                   "each glyph stands at its fractional pen");
    }
    Test_Check(R_FontLayout(1, "II", 0, 0, 2.0f, places, 8, &count) == MOTECH_OK &&
                   places[1].x == unit,
               "another language advances by the whole cell");
    count = 99;
    const char *refused[] = {"\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                             "A\xc3",    "\x80",         "\xff"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(R_FontLayout(0, refused[i], 0, 0, 1.0f, nullptr, 0, &count) ==
                       MOTECH_ERR_INVALID,
                   "bad UTF-8 is refused");
    Test_Check(R_FontLayout(0, "AAA", 0, 0, 1.0f, places, 2, &count) == MOTECH_ERR_INVALID &&
                   R_FontLayout(0, "A?", 0, 0, 1.0f, nullptr, 0, &count) == MOTECH_ERR_NOT_FOUND &&
                   R_FontLayout(0, "A", 0, 0, 0.0f, nullptr, 0, &count) == MOTECH_ERR_INVALID &&
                   R_FontLayout(0, "A", NAN, 0, 1.0f, nullptr, 0, &count) == MOTECH_ERR_INVALID &&
                   R_FontLayout(0, "AAA", FLT_MAX, 0, FLT_MAX, nullptr, 0, &count) ==
                       MOTECH_ERR_INVALID &&
                   count == 99,
               "a refused line reports no count");
    Test_Check(R_FontLayout(0, "", 0, 0, 1.0f, nullptr, 0, &count) == MOTECH_OK && count == 0,
               "an empty line");
    R_FontClear();
}

/* Every prompt mark of every cart names a cap each family can draw, with a key that round trips. */
static void check_marks_expand(void) {
    size_t prompts = 0;
    for (const PromptMarkSet *set = prompt_mark_sets; set->cart; ++set)
        for (size_t i = 0; i < set->count; ++i) {
            PromptMark mark;
            Test_Check(prompt_mark_find(prompt_mark_sets, set->cart, set->marks[i].language,
                                        set->marks[i].string, &mark) &&
                           mark.glyph == set->marks[i].glyph && mark.from == set->marks[i].from,
                       "a mark is found by cart, language and id");
            if (mark.glyph < 0)
                continue;
            ++prompts;
            for (int family = 0; family < INPUT_FAMILY_COUNT; ++family) {
                SteelCap cap, back;
                char key[STEEL_CAP_KEY_MAX], again[STEEL_CAP_KEY_MAX];
                steel_cap_for_prompt((InputFamily)family, (PromptGlyph)mark.glyph, &cap);
                Test_Check(steel_cap_key(&cap, key) == 0 && steel_cap_from_key(key, &back) == 0 &&
                               steel_cap_key(&back, again) == 0 && !strcmp(key, again),
                           "the cap of a mark has a stable image key");
                int w = 0, h = 0;
                steel_cap_size(&cap, &w, &h);
                Test_Check(w > 0 && h > 0, "the cap of a mark has a size");
            }
        }
    Test_Check(prompts > 0, "the carts have prompts");
}

/* The confirm line read into exact and short buffers, on the keyboard and each pad family. */
static void check_prompt_lines(void) {
    Test_Check(InTest_Engine() != nullptr, "the test engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK,
               "the input plugin registers");
    motech_config_unbind_all(IN_Config());
    Test_Check(IN_KeymapAssignMenu(IN_Config(), "enter", IN_MENU_CONFIRM) == MOTECH_OK,
               "Enter confirms");
    static const MoTechPromptFamily families[] = {MOTECH_PROMPT_KEYBOARD,    MOTECH_PROMPT_XBOX,
                                                  MOTECH_PROMPT_PLAYSTATION, MOTECH_PROMPT_NINTENDO,
                                                  MOTECH_PROMPT_CLASSIC,     MOTECH_PROMPT_GENERIC};
    for (size_t i = 0; i < sizeof families / sizeof *families; ++i) {
        if (families[i] != MOTECH_PROMPT_KEYBOARD)
            Test_Check(IN_SeatFamilySet(0, families[i]) == MOTECH_OK, "Player 1 takes a pad");
        char line[PROMPT_LINE_BYTES], cut[PROMPT_LINE_BYTES];
        Test_Check(prompt_press_confirm(line, sizeof line) == MOTECH_OK, "the line reads");
        const char *open = strchr(line, MWUI_CAP_MARK[0]);
        const char *close = open ? strchr(open + 1, MWUI_CAP_MARK[0]) : nullptr;
        Test_Check(
            !strncmp(line, "PRESS THE ", 10) && close && !strchr(close + 1, MWUI_CAP_MARK[0]) &&
                !strcmp(close + 1, families[i] == MOTECH_PROMPT_KEYBOARD ? " KEY" : " BUTTON"),
            "one keycap token and the noun of the device");
        const size_t need = strlen(line) + 1;
        Test_Check(prompt_press_confirm(cut, need) == MOTECH_OK && !strcmp(cut, line),
                   "an exact buffer holds it");
        for (size_t cap = 1; cap < need; ++cap)
            Test_Check(prompt_press_confirm(cut, cap) == MOTECH_ERR_INVALID && cut[0] == '\0',
                       "a short buffer is emptied, never half a keycap");
    }
    IN_SeatUnbind(0);
    IN_Shutdown();
    InTest_Destroy();
}

int main(void) {
    ui_test_pack_load();
    UcoAssets fx;
    uco_assets_open(&fx);
    UI_Font font;
    uneven_font(&fx, &font);
    check_measure_and_layout(&font);
    check_clipping(&fx, &font);
    check_hud_layout();
    check_marks_expand();
    check_prompt_lines();
    uco_assets_close(&fx);
    return 0;
}

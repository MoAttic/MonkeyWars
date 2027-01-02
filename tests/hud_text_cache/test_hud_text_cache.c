/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The text cache changes no quad and no float of the HUD and the menus, and it does its work: a frame whose text was drawn before
 * reads no UTF-8 at all. Text drawn from the cache equals the layout written out here letter by letter, the glyphs of a cleared font
 * cache are never drawn again, and a line is drawn as soon as its last glyph is known. */
#include "hud_text_frames.h"

/** The checks of a whole text and the code points read since the last reset. */
static long s_checks, s_letters;

bool real_motech_utf8_valid(const char *bytes, size_t size) __asm__("__real_motech_utf8_valid");
bool wrap_motech_utf8_valid(const char *bytes, size_t size) __asm__("__wrap_motech_utf8_valid");
bool wrap_motech_utf8_valid(const char *bytes, size_t size) {
    ++s_checks;
    return real_motech_utf8_valid(bytes, size);
}

uint32_t real_motech_utf8_next(const char *bytes, size_t size, size_t *at) __asm__("__real_motech_utf8_next");
uint32_t wrap_motech_utf8_next(const char *bytes, size_t size, size_t *at) __asm__("__wrap_motech_utf8_next");
uint32_t wrap_motech_utf8_next(const char *bytes, size_t size, size_t *at) {
    ++s_letters;
    return real_motech_utf8_next(bytes, size, at);
}

/** The share of its cell that the pen moves over a letter of the American font. */
static float pull_of(char letter, char next) {
    const bool before_t = next == 'T' || next == 't';
    switch (letter) {
    case 'I': return 0.5f;
    case '.': case '!': return 0.4f;
    case 'M': return 1.2f;
    case 'L': return before_t ? 0.7f : 1.0f;
    case 'A': return before_t ? 0.8f : 1.0f;
    default: return 1.0f;
    }
}

/** Lays an ASCII text out with nothing kept, and compares each place bit by bit. */
static void check_layout(int language, const char *text, float x, float y, float scale_x, float scale_y) {
    MoTechGlyphPlace places[64];
    size_t count = 0, at = 0;
    Test_Check(R_FontLayoutXY(language, text, x, y, scale_x, scale_y, places, 64, &count) == MOTECH_OK, "the text lays out");
    float pen = x;
    for (const char *c = text; *c; ++c) {
        R_FontGlyph glyph;
        Test_Check(R_FontLookup(language, *c == ' ' ? '0' : (unsigned char)*c, &glyph), "the font has the letter");
        const float cell = (float)glyph.width * scale_x;
        if (*c == ' ') {
            pen += cell * 0.5f;
            continue;
        }
        const float want[4] = {pen, y, (float)glyph.width * scale_x, (float)glyph.height * scale_y};
        const float got[4] = {places[at].x, places[at].y, places[at].w, places[at].h};
        Test_Check(at < count && places[at].code == (unsigned char)*c && memcmp(want, got, sizeof want) == 0,
                   "a glyph lands on the same floats");
        ++at;
        const float step = language == 0 ? cell * pull_of(*c, c[1]) : cell;
        pen += step;
    }
    Test_Check(at == count, "no glyph is left over");
}

static void layouts_are_bit_identical(void) {
    static const char *const texts[] = {"A", "ATLAS. IT HALTS!", "  MAMMAL  ", "1. 12:34.5", "LORD OF THE DEAD"};
    static const float places[] = {0.0f, 17.37f, -250.1f, 1919.9f}, scales[] = {0.3333f, 1.0f, 2.7183f};
    for (int round = 0; round < 2; ++round)
        for (int language = 0; language <= 1; ++language)
            for (size_t t = 0; t < sizeof texts / sizeof texts[0]; ++t)
                for (size_t p = 0; p < sizeof places / sizeof places[0]; ++p)
                    for (size_t s = 0; s < sizeof scales / sizeof scales[0]; ++s)
                        check_layout(language, texts[t], places[p], 4.11f, scales[s], scales[2 - s]);
}

static void unchanged_frames_read_no_text(void) {
    s_checks = s_letters = 0;
    const uint64_t first = frames_digest_of(0, 120);
    const long letters = s_letters;
    Test_Check(letters > 0, "text that is new is read");
    s_checks = s_letters = 0;
    Test_Check(frames_digest_of(0, 120) == first, "text from the cache draws the same quads");
    Test_Check(s_checks == 0 && s_letters == 0, "text that was drawn before is neither checked nor read again");
    printf("hud_text_cache: %ld code points read in 120 new frames, 0 in the same frames again\n", letters);
}

static void a_cleared_font_is_gone(void) {
    static const uint8_t texels[8 * 8 / 2] = {0x12, 0x34};
    const uint8_t white[4] = {255, 255, 255, 255};
    const R_Viewport view = {0.0f, 0.0f, 640.0f, 360.0f, 0.0f, 1.0f, true};
    MoTechGlyphPlace place;
    size_t count = 0;
    const uint64_t before = frames_digest_of(7, 1);
    R_FontClear();
    Test_Check(R_FontLayoutXY(0, "AB", 0.0f, 0.0f, 1.0f, 1.0f, nullptr, 0, &count) == MOTECH_ERR_NOT_FOUND, "no glyph is left");
    R_FontRememberCell(0, 'B', texels, 8, 8, 8); /* the numbers of the glyphs change their order */
    Test_Check(R_FontLayoutXY(0, "AB", 0.0f, 0.0f, 1.0f, 1.0f, nullptr, 0, &count) == MOTECH_ERR_NOT_FOUND, "one is missing");
    R_FontRememberCell(0, 'A', texels, 8, 8, 8);
    Test_Check(R_FontLayoutXY(0, "AB", 0.0f, 0.0f, 1.0f, 1.0f, nullptr, 0, &count) == MOTECH_OK && count == 2,
               "a line draws once its last glyph is known");
    Test_Check(R_FontLayoutXY(0, "A", 0.0f, 0.0f, 1.0f, 1.0f, &place, 1, &count) == MOTECH_OK && place.w == 8.0f,
               "the glyph has the size of the new font");
    Test_Check(R_FrameBegin(FRAMES_W, FRAMES_H) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK, "a pass opens");
    R_FontLanguageSet(0);
    Test_Check(R_HudText("AB", 0.0f, 0.0f, 1.0f, white) == MOTECH_OK, "the new glyphs draw");
    frames_digest = COM_FNV64_OFFSET;
    Test_Check(R_HudEnd() == MOTECH_OK && R_FrameDrop() == MOTECH_OK, "the pass closes");
    R_FontClear();
    frames_glyphs();
    Test_Check(frames_digest_of(7, 1) == before, "the old font draws as before once it is back, each glyph with its own image");
}

int main(void) {
    frames_start();
    layouts_are_bit_identical();
    unchanged_frames_read_no_text();
    a_cleared_font_is_gone();
    R_FontClear();
    R_PluginShutdown();
    puts("hud_text_cache: ok");
    return 0;
}

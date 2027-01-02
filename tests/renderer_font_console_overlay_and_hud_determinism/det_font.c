/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Glyph cache, advance, kerning, refusals and clear cycles of r_font.c and the glyph math of
 * r_glyph.c. The renderer lays out single lines only: a tab, a newline or a colour code is an
 * ordinary character there. */
#include "det.h"
#include "renderer/r_font.h"
#include "renderer/r_glyph.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { PLACES = 4096, LONG_TEXT = 4000 };

static void digest_layout(Det_Digest *d, int language, const char *text, float scale_x,
                          float scale_y, int expected, size_t expected_count) {
    static MoTechGlyphPlace places[PLACES];
    memset(places, Det_Poison(), sizeof places);
    size_t count = 0;
    const int status =
        R_FontLayoutXY(language, text, 17.37f, 4.11f, scale_x, scale_y, places, PLACES, &count);
    Test_Check(status == expected, "the layout status");
    Det_U64(d, (uint64_t)(int64_t)status);
    if (status != MOTECH_OK)
        return;
    Test_Check(count == expected_count, "the layout places each drawn glyph");
    Det_U64(d, count);
    for (size_t i = 0; i < count; ++i) {
        Det_U64(d, places[i].code);
        Det_F32(d, places[i].x);
        Det_F32(d, places[i].y);
        Det_F32(d, places[i].w);
        Det_F32(d, places[i].h);
    }
}

static void digest_glyphs(Det_Digest *d, int language, unsigned first, unsigned last) {
    for (unsigned code = first; code <= last; ++code) {
        R_FontGlyph glyph;
        memset(&glyph, Det_Poison(), sizeof glyph);
        const int found = R_FontLookup(language, code, &glyph);
        Det_U64(d, (uint64_t)found);
        if (found) {
            const size_t texels = (size_t)glyph.width * (size_t)glyph.height;
            Det_U64(d, (uint64_t)glyph.width);
            Det_U64(d, (uint64_t)glyph.height);
            Det_Bytes(d, glyph.texels, (texels + 1u) / 2u);
            static uint8_t rgba[64 * 64 * 4];
            Test_Check(texels * 4u <= sizeof rgba &&
                           R_GlyphExpandI4(glyph.texels, glyph.width, glyph.height, rgba) == 1,
                       "a cached glyph expands");
            Det_Bytes(d, rgba, texels * 4u);
        }
    }
}

static void math_checks(Det_Digest *d, int variant) {
    static const float scales[] = {0.0f, 0.35f, 0.8333f, 1.0f, 2.5f, 1000.0f};
    for (size_t i = 0; i < sizeof scales / sizeof *scales; ++i)
        Det_F32(d, R_GlyphAdvance(8 + variant, scales[i]));
    const R_Glyph glyph = {1.25f, 2.5f, 8.0f + (float)variant, 9.0f};
    float rect[4];
    R_GlyphQuadRect(&glyph, rect);
    Det_Floats(d, rect, 4);
    R_GlyphQuadRect(NULL, rect);
    Test_Check(rect[0] == 0.0f && rect[3] == 0.0f, "no glyph gives a zero rectangle");
    Det_Floats(d, rect, 4);
    const uint8_t black[3] = {0, 0, 0};
    const uint8_t white[3] = {255, 255, (uint8_t)(255 - variant)};
    for (unsigned alpha = 0; alpha <= 255; alpha += 51)
        Det_F32(d, R_GlyphShadowStrength(white, black, (uint8_t)alpha));
    Test_Check(R_GlyphShadowStrength(black, black, 255) == 0.0f, "a black pass has no shadow");
    Test_Check(R_GlyphExpandI4(NULL, 1, 1, (uint8_t[4]){0}) == 0, "no texels are refused");
}

void Det_FontScenario(Det_Digest *d, int variant) {
    const int width = 8 + variant * 2, height = 10;
    uint8_t texels[64];
    memset(texels, 0x3C + variant, sizeof texels);
    math_checks(d, variant);

    Test_Check(R_FontCount() == 0, "a fresh process holds no glyph");
    digest_layout(d, 0, "", 1.0f, 1.0f, MOTECH_OK, 0);
    digest_layout(d, 0, "A", 1.0f, 1.0f, MOTECH_ERR_NOT_FOUND, 0);
    digest_layout(d, 0, " ", 1.0f, 1.0f, MOTECH_ERR_NOT_FOUND, 0);

    for (int cycle = 0; cycle < 3; ++cycle) {
        Det_RememberRomGlyphs(0, width, height);
        Det_RememberRomGlyphs(1, width, height);
        R_FontRememberCell(0, '.', texels, width, height, 0);
        R_FontRememberCell(0, '!', texels, width, height, -3);
        R_FontRememberCell(1, '.', texels, width, height, width - 2);
        const size_t before = R_FontCount();
        /* The first copy of a key stays, and unusable input is ignored. */
        R_FontRemember(0, 'A', texels, width + 1, height);
        R_FontRemember(0, 'q', NULL, width, height);
        R_FontRemember(0, 'q', texels, 0, height);
        R_FontRemember(0, 'q', texels, width, -1);
        R_FontGlyph kept;
        Test_Check(R_FontCount() == before && R_FontLookup(0, 'A', &kept) == 1 &&
                       kept.width == width,
                   "the first copy of a glyph stays");
        Det_U64(d, before);

        digest_layout(d, 0, "ALT AT LT MIMI.!", 0.8333f, 0.5f, MOTECH_OK, 13);
        digest_layout(d, 1, "ALT AT", 0.8333f, 0.5f, MOTECH_OK, 5);
        digest_layout(d, 0, "1.5 0", 1.3333f, 1.3333f, MOTECH_OK, 4);
        digest_layout(d, 0, "   ", 1.0f, 1.0f, MOTECH_OK, 0);
        /* Control characters, tabs, newlines and colour codes have no glyph, so the line is
         * refused. */
        static const char *const unknown[] = {
            "A\tB", "A\nB", "A\r", "\x01", "\x7f", "^1AB", "a", "\xC3\xA9", "\xF0\x9F\x98\x80"};
        for (size_t i = 0; i < sizeof unknown / sizeof *unknown; ++i)
            digest_layout(d, 0, unknown[i], 1.0f, 1.0f, MOTECH_ERR_NOT_FOUND, 0);
        static const char *const malformed[] = {"\x80",     "\xC0\x80",     "\xC3\x28",
                                                "\xE2\x82", "\xED\xA0\x80", "\xF4\x90\x80\x80",
                                                "\xF5",     "A\xFF"};
        for (size_t i = 0; i < sizeof malformed / sizeof *malformed; ++i)
            digest_layout(d, 0, malformed[i], 1.0f, 1.0f, MOTECH_ERR_INVALID, 0);
        digest_layout(d, 0, "A", 0.0f, 1.0f, MOTECH_ERR_INVALID, 0);
        digest_layout(d, 0, "A", 1.0f, -1.0f, MOTECH_ERR_INVALID, 0);
        digest_layout(d, 0, "A", NAN, 1.0f, MOTECH_ERR_INVALID, 0);
        digest_layout(d, 0, "A", 1.0f, INFINITY, MOTECH_ERR_INVALID, 0);
        digest_layout(d, 0, "AA", 3.0e38f, 1.0f, MOTECH_ERR_INVALID, 0);

        static char long_text[LONG_TEXT + 1];
        for (size_t i = 0; i < LONG_TEXT; ++i)
            long_text[i] = (char)('A' + (i + (size_t)variant) % 26u);
        long_text[LONG_TEXT] = '\0';
        digest_layout(d, 0, long_text, 0.7f, 0.7f, MOTECH_OK, LONG_TEXT);
        size_t count = 0;
        MoTechGlyphPlace one;
        Test_Check(R_FontLayout(0, "12", 0.0f, 0.0f, 1.0f, &one, 1, &count) == MOTECH_ERR_INVALID,
                   "too small a capacity is refused");
        Test_Check(R_FontLayout(0, long_text, 0.0f, 0.0f, 1.0f, NULL, 0, &count) == MOTECH_OK &&
                       count == LONG_TEXT,
                   "counting needs no places");

        /* The table grows several times and keeps every glyph. */
        for (unsigned code = 0x400; code < 0x400 + 700; ++code)
            R_FontRemember(cycle, code, texels, width, height);
        Test_Check(R_FontCount() == before + 700, "every glyph is kept through growth");
        digest_glyphs(d, 0, '!', 'Z');
        digest_glyphs(d, cycle, 0x400, 0x420);
        digest_layout(d, cycle, "\xD0\x80\xD0\x81\xD0\x82", 1.0f, 1.0f, MOTECH_OK, 3);

        R_FontClear();
        Test_Check(R_FontCount() == 0 && !R_FontLookup(0, 'A', NULL),
                   "a clear forgets every glyph");
        digest_layout(d, 0, "A", 1.0f, 1.0f, MOTECH_ERR_NOT_FOUND, 0);
    }
    R_FontClear();
    R_FontLanguageSet(variant + 3);
    Det_U64(d, (uint64_t)R_FontLanguage());
}

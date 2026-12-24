/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pen advance of the large menu font over the width of its drawn glyph quad follows the cartridge factors at every
 * scale. The real line measure runs on the real advance table. */
#include <math.h>

#include "TYPES.H"
#include "test_check.h"

extern f32 OnScreen_GetGlyphWidth(void);
extern f32 OnScreen_FitLine(const u8 *text, s32 language, f32 limit, f32 *scale);

s32 g_creditsTextDrawingEnabled;
s32 g_hudReferenceViewportWidth = 480;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];

/* The font steps 24 units and draws a glyph as a quad of 32. */
static const float pen_unit = 24.0f;
static const float quad_width = 32.0f;

static bool near(float a, float b) {
    return fabsf(a - b) <= 1e-5f * fmaxf(1.0f, fabsf(b));
}

static void test_factors(void) {
    static const struct {
        const char *line;
        float factor; /* The sum over the line. */
    } cases[] = {
        {"M", 1.2f},  {"m", 1.2f},  {"I", 0.5f},  {"i", 0.5f},  {"!", 0.4f},  {".", 0.4f}, {"O", 1.0f},
        {"W", 1.0f},  {"8", 1.0f},  {"$", 1.0f},  {"&", 1.0f},  {"ME", 2.2f}, {"IE", 1.5f}, {"L", 1.0f},
        {"LE", 2.0f}, {"LT", 1.7f}, {"lt", 1.7f}, {"A", 1.0f},  {"AE", 2.0f}, {"AT", 1.8f}, {"at", 1.8f},
        {"TA", 2.0f}, {"", 0.0f},   {"M\nM", 1.2f},
    };
    static const float scales[] = {0.35f, 0.4225f, 1.0f, 2.5f};

    for (size_t s = 0; s < sizeof scales / sizeof *scales; ++s) {
        for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
            float scale = scales[s];
            const float pen = OnScreen_FitLine((const u8 *)cases[i].line, 0, 1000.0f, &scale);
            Test_Check(near(pen / (quad_width * scales[s]), cases[i].factor * pen_unit / quad_width), cases[i].line);
            Test_Check(scale == scales[s], "a line that fits keeps its scale");
        }
    }
}

static void test_shrink(void) {
    float scale = 2.0f;
    Test_Check(near(OnScreen_FitLine((const u8 *)"MOW", 0, 38.4f, &scale), 38.4f), "a long line shrinks to its limit");
    Test_Check(near(scale, 0.5f), "the shrunk scale is the limit over the advances");
}

int main(void) {
    Test_Check(OnScreen_GetGlyphWidth() == pen_unit, "the large font steps 24 units");
    test_factors();
    test_shrink();
    puts("glyph_advance: ok");
    return 0;
}

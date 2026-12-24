/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A line of game text shows in the environment colour of its style, as the original game blends it. The victim name beside
 * the skull counter sets white over a primitive colour of 1, so it is light and readable while it fades. The real glyph
 * draw runs and the colour it hands to the HUD is recorded. */
#include <string.h>

#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/WORLD.H"
#include "motech/status.h"
#include "renderer/r_font.h"
#include "test_check.h"

extern void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 shadow, s32 alpha, s32 language);

enum { LINES = 4, REFERENCE_W = 480, REFERENCE_H = 360 };

Shared_World g_world;
struct FontStyle g_tutorialStatusBars;
s32 g_creditsTextDrawingEnabled;
s32 g_hudReferenceViewportWidth = REFERENCE_W;
s32 g_hudReferenceViewportHeight = REFERENCE_H;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];

static uint8_t drawn[LINES][4];
static float drawn_x[LINES];
static int lines;

void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    static int font;
    (void)world;
    (void)id;
    (void)flags;
    (void)extra;
    return &font;
}
void Cache_UnlockResource(void *cache, CacheResourceNode *resource) {
    (void)cache;
    (void)resource;
}
void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cellWidth) {
    (void)handle;
    (void)index;
    (void)language;
    (void)code;
    (void)cellWidth;
}
float Menu_GetGlyphAdvance(int c, unsigned char next, float sx, float sy) {
    (void)c;
    (void)next;
    (void)sy;
    return sx;
}
int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    (void)language;
    (void)code;
    (void)out;
    return 1;
}
void R_FontLanguageSet(int language) {
    (void)language;
}
float Hud_TextAspectScale(void) {
    return 1.0f;
}
int Hud_TextXY(const char *utf8, float x, float y, float scaleX, float scaleY, const uint8_t rgba[4]) {
    (void)y;
    (void)scaleX;
    (void)scaleY;
    Test_Check(lines < LINES && !strcmp(utf8, "CYCLOPS"), "one line of the name is drawn");
    memcpy(drawn[lines], rgba, sizeof drawn[lines]);
    drawn_x[lines++] = x;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

/** Draws the name in a style and checks the colour of its last pass. */
static void check_name(const int env[3], const int prim[3], int shadow, int alpha, const uint8_t rgb[3], const char *what) {
    static u8 name[] = "CYCLOPS";
    g_tutorialStatusBars.envR = env[0];
    g_tutorialStatusBars.envG = env[1];
    g_tutorialStatusBars.envB = env[2];
    g_tutorialStatusBars.primR = prim[0];
    g_tutorialStatusBars.primG = prim[1];
    g_tutorialStatusBars.primB = prim[2];
    lines = 0;
    OnScreen_DrawTextGlyphs(name, 10.0f, 20.0f, 1.0f, 1.0f, shadow, alpha, 0);
    Test_Check(lines == 1 && !memcmp(drawn[0], rgb, 3) && drawn[0][3] == alpha, what);
}

int main(void) {
    static const int one[3] = {1, 1, 1}, black[3] = {0, 0, 0}, white[3] = {255, 255, 255}, red[3] = {255, 0, 0};
    static const int cream[3] = {255, 255, 200}, brown[3] = {86, 71, 47};
    g_tutorialStatusBars.shadowX = 2;
    g_tutorialStatusBars.shadowY = 2;

    /* The name fades out in steps of 6 and stays white under the fade. */
    for (int alpha = 255; alpha > 0; alpha -= 6)
        check_name(white, one, 0, alpha, (const uint8_t[]){255, 255, 255}, "the victim name is white at every fade");
    check_name(red, one, 0, 255, (const uint8_t[]){255, 0, 0}, "the player's own name is red");
    check_name(black, one, 0, 255, (const uint8_t[]){0, 0, 0}, "the backing of the name is black");
    check_name(cream, brown, 0, 255, (const uint8_t[]){255, 255, 200}, "menu text is cream");
    check_name(cream, brown, 1, 128, (const uint8_t[]){0, 0, 0}, "the drop shadow is black in any style");
    Test_Check(drawn_x[0] > 10.0f, "the drop shadow stands to the right of the line");
    puts("text_color: ok");
    return 0;
}

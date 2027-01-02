/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A line of game text shows in the environment colour of its style, as the original game blends it. The victim name
 * beside the skull counter sets white over a primitive colour of 1, so it is light and readable while it fades. Its
 * drop shadow falls the same few target pixels down and right in every split screen pane and on every aspect ratio.
 * The real glyph draw runs and the colour and place it hands to the HUD are recorded. */
#include <math.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/WORLD.H"
#include "motech/status.h"
#include "renderer/r_font.h"
#include "test_check.h"
#include "test_matrix.h"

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
static float drawn_x[LINES], drawn_y[LINES];
static int lines;
static float unit_x = 1.0f, unit_y = 1.0f; /* target pixels of one reference unit */
static float origin_x, origin_y;            /* target pixel of the reference origin, moved by a contain frame */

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
void Text_RememberGlyphCell(void *, s32, int, int, int) {}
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
unsigned R_FontGeneration(void) {
    return 0;
}
void R_FontLanguageSet(int language) {
    (void)language;
}
float Hud_TextAspectScale(void) {
    return 1.0f;
}
float Hud_TargetX(float x) {
    return origin_x + x * unit_x;
}
float Hud_TargetY(float y) {
    return origin_y + y * unit_y;
}
int Hud_TextXY(const char *utf8, float x, float y, float scaleX, float scaleY, float shadow, bool isShadow,
               const uint8_t rgba[4]) {
    (void)scaleX;
    (void)scaleY;
    Test_Check(lines < LINES && !strcmp(utf8, "CYCLOPS"), "one line of the name is drawn");
    memcpy(drawn[lines], rgba, sizeof drawn[lines]);
    drawn_y[lines] = y + (isShadow ? shadow : 0.0f) / unit_y;
    drawn_x[lines++] = x + (isShadow ? shadow : 0.0f) / unit_x;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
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

/** Draws a shadow pass into a target of a size and checks its offset in target pixels. */
static void check_shadow(float width, float height, float pixels, const char *what) {
    static u8 name[] = "CYCLOPS";
    unit_x = width / REFERENCE_W;
    unit_y = height / REFERENCE_H;
    origin_x = width / 8.0f;
    origin_y = height / 8.0f;
    lines = 0;
    OnScreen_DrawTextGlyphs(name, 10.0f, 20.0f, 1.0f, 1.0f, 1, 255, 0);
    Test_Check(lines == 1 && fabsf((drawn_x[0] - 10.0f) * unit_x - pixels) < 1e-2f &&
                   fabsf((drawn_y[0] - 20.0f) * unit_y - pixels) < 1e-2f,
               what);
}

/** The drop shadow stands to the right of its line on a reference viewport of any size. */
static int check_viewport(const TestMatrixSize *size, void *user) {
    (void)user;
    static const int cream[3] = {255, 255, 200}, brown[3] = {86, 71, 47};
    g_hudReferenceViewportWidth = (s32)size->width;
    g_hudReferenceViewportHeight = (s32)size->height;
    check_name(cream, brown, 1, 255, (const uint8_t[]){0, 0, 0}, size->label);
    Test_Check(drawn_x[0] > 10.0f && isfinite(drawn_x[0]), size->label);
    g_hudReferenceViewportWidth = REFERENCE_W;
    g_hudReferenceViewportHeight = REFERENCE_H;
    return 0;
}

/** No text, an empty line and a language with no font draw nothing. */
static void check_hostile(void) {
    static u8 name[] = "CYCLOPS", empty[] = "", next_line[] = "\nCYCLOPS";
    lines = 0;
    OnScreen_DrawTextGlyphs(nullptr, 10.0f, 20.0f, 1.0f, 1.0f, 0, 255, 0);
    OnScreen_DrawTextGlyphs(empty, 10.0f, 20.0f, 1.0f, 1.0f, 0, 255, 0);
    OnScreen_DrawTextGlyphs(next_line, 10.0f, 20.0f, 1.0f, 1.0f, 0, 255, 0);
    OnScreen_DrawTextGlyphs(name, 10.0f, 20.0f, 1.0f, 1.0f, 0, 255, -1);
    OnScreen_DrawTextGlyphs(name, 10.0f, 20.0f, 1.0f, 1.0f, 0, 255, INT32_MAX);
    Test_Check(lines == 0, "a hostile line draws nothing");
}

int main(void) {
    static const int one[3] = {1, 1, 1}, black[3] = {0, 0, 0}, white[3] = {255, 255, 255}, red[3] = {255, 0, 0};
    static const int cream[3] = {255, 255, 200}, brown[3] = {86, 71, 47};
    /* The name fades out in steps of 6 and stays white under the fade. */
    for (int alpha = 255; alpha > 0; alpha -= 6)
        check_name(white, one, 0, alpha, (const uint8_t[]){255, 255, 255}, "the victim name is white at every fade");
    check_name(red, one, 0, 255, (const uint8_t[]){255, 0, 0}, "the player's own name is red");
    check_name(black, one, 0, 255, (const uint8_t[]){0, 0, 0}, "the backing of the name is black");
    check_name(cream, brown, 0, 255, (const uint8_t[]){255, 255, 200}, "menu text is cream");
    check_name(cream, brown, 1, 128, (const uint8_t[]){0, 0, 0}, "the drop shadow is black in any style");
    Test_Check(drawn_x[0] > 10.0f, "the drop shadow stands to the right of the line");
    Test_Check(TestMatrix_EachSize(check_viewport, nullptr) == 0, "every viewport");
    check_hostile();
    /* Split screen panes are passes of one frame, so the frame alone sets the offset of 1 to 4 players. */
    check_shadow(1920.0f, 1080.0f, 2.0f, "1080p: two pixels, not two reference units");
    check_shadow(1280.0f, 720.0f, 1.0f, "720p: one pixel");
    check_shadow(320.0f, 240.0f, 1.0f, "a small target keeps one pixel");
    check_shadow(1024.0f, 768.0f, 1.0f, "4:3");
    check_shadow(3840.0f, 2160.0f, 4.0f, "2160p: four pixels");
    check_shadow(3440.0f, 1440.0f, 3.0f, "ultrawide follows the height");
    check_shadow(1080.0f, 1920.0f, 4.0f, "portrait follows the height");
    check_shadow(100000.0f, 1080.0f, 2.0f, "a very wide target follows the height");
    puts("text_color: ok");
    return 0;
}

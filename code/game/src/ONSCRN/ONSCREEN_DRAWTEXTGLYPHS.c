#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"
#include "COMMON/HUD_REFERENCE.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "ONSCRN/HUD_DRAW.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "qcommon/com_letters.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_text_shadow.h"

/* 802A8A94_2.CPP */
extern void *Scene_StartWorldEffect(Shared_World *, s32, s32, s32);
extern void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cellWidth);
extern void Cache_UnlockResource(void *, CacheResourceNode *);

typedef struct {
    s32 resource;
    f32 cell;
} TextFont;

static const TextFont fonts[] = {{2, 24}, {1, 12}, {6, 8}, {6, 6}, {5, 16}, {5, 16}, {7, 8}};

static int validFont(s32 language)
{
    return (u32)language < sizeof fonts / sizeof fonts[0];
}

f32 OnScreen_GetGlyphWidth(void)
{
    return validFont(g_creditsTextDrawingEnabled) ? fonts[g_creditsTextDrawingEnabled].cell : 0;
}

typedef struct {
    u8 index;
    int icon;
    f32 advance;
} TextStep;

/* The glyph index of a letter without one. */
enum { NO_GLYPH = 255 };

/* Gives the glyph of a letter in the font of a language. The glyph tables of the cartridge name a glyph for ß that has no ink and one
 * for the turned ! that the font does not hold, so those two have none here. A font with no table has the characters of ASCII. */
static u8 glyphIndex(uint32_t letter, s32 language)
{
    enum { SHARP_S = 0xDF, TURNED_MARK = 0xA1, TABLED = 3 };
    if (letter > 0xFF || letter == SHARP_S || letter == TURNED_MARK)
        return NO_GLYPH;
    if (language == 0)
        return g_fontAlternateGlyphLookup[letter];
    if (language <= TABLED)
        return g_fontGlyphLookup[letter];
    return letter <= '~' ? (u8)letter : NO_GLYPH;
}

/* Tells com_letters.h what the font of a language has. */
static bool fontHas(const void *font, uint32_t letter)
{
    const s32 *const language = font;
    return letter == ' ' || glyphIndex(letter, *language) != NO_GLYPH;
}

/* Starts to read one line of game text, which a null or a newline ends. */
static Com_Letters lineLetters(const u8 *text, const s32 *language)
{
    const char *const line = text ? (const char *)text : "";
    return Com_LettersOf(line, strcspn(line, "\n"), fontHas, language);
}

static TextStep glyphStep(uint32_t letter, uint32_t next, s32 language)
{
    const f32 cell = fonts[language].cell;
    const u8 index = glyphIndex(letter, language);
    if (language == 0)
        return (TextStep){index, 0, Menu_GetGlyphAdvance((int)letter, next <= 0xFF ? (u8)next : 0, cell, cell)};
    const bool iconIndex = index == 37 || index == 43 || index == 61;
    return (TextStep){index, language == 1 && iconIndex, cell};
}

/* Hands the glyph of one letter to the font cache of the renderer, unless it is there. */
static void rememberGlyph(CacheResourceNode *font, s32 language, uint32_t letter)
{
    R_FontGlyph known;
    const u8 index = glyphIndex(letter, language);
    if (index != NO_GLYPH && !R_FontLookup(language, letter, &known))
        Text_RememberGlyphCell(font, index, language, (int)letter, (int)fonts[language].cell);
}

void OnScreen_RegisterTextGlyphs(s32 language)
{
    CacheResourceNode *font = validFont(language) ? Scene_StartWorldEffect(&g_world, fonts[language].resource, 16, 1) : NULL;
    if (!font)
        return;
    for (unsigned letter = '!'; letter <= 0xFF; ++letter) {
        rememberGlyph(font, language, letter);
        if (R_FontLookup(language, letter, NULL) && R_HudGlyphRegister(language, letter) != MOTECH_OK)
            G_Fatal("the renderer refused glyph %d of language %d", (int)letter, (int)language);
    }
    Cache_UnlockResource(0, font);
}

/* Icons keep their viewport scale when the rest of a line shrinks to fit. */
f32 OnScreen_FitLine(const u8 *text, s32 language, f32 limit, f32 *scale)
{
    f32 cells = 0, icons = 0;
    if (!validFont(language) || limit <= 0)
        return 0;
    Com_Letters letters = lineLetters(text, &language);
    uint32_t letter = 0, next = 0;
    for (bool more = Com_LettersTake(&letters, &letter); more; letter = next) {
        more = Com_LettersTake(&letters, &next);
        const TextStep step = glyphStep(letter, more ? next : 0, language);
        if (step.icon)
            icons += step.advance * ((f32)g_hudReferenceViewportWidth * HUD_PER_REF_W);
        else
            cells += step.advance;
    }
    if (cells > 0 && cells * *scale + icons > limit) {
        if (icons >= limit)
            return 0;
        *scale = (limit - icons) / cells;
    }
    return icons + cells * *scale;
}

/**
 * Draws one line of game text through R_HudText in the font of the language. The renderer reads its glyphs from the
 * font cache, so a glyph it lacks is first handed over from the font resource. Width and height carry independent
 * horizontal and vertical glyph scales. The original game blends each glyph from the primitive to the environment colour
 * by the first row of the font texture, which is white, so a line shows in the environment colour.
 * @param text Game text in UTF-8, ended by a null or a newline. What the font has for each letter is com_letters.h.
 * @param x Left edge of the line.
 * @param y Top edge of the line.
 * @param width Horizontal glyph scale.
 * @param height Vertical glyph scale.
 * @param shadow Non zero to draw the black drop shadow pass, offset by R_TextShadowOffset of the frame.
 * @param alpha Opacity of the pass.
 * @param language The game's text language, which picks its font.
 */
void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 shadow, s32 alpha, s32 language)
{
    char line[512];
    size_t length = 0;
    const struct {
        bool shadow;
        uint8_t alpha;
    } pass = {shadow != 0, (uint8_t)alpha};
    uint8_t rgba[4] = {0, 0, 0, pass.alpha};
    FontStyle *style = &g_tutorialStatusBars;
    CacheResourceNode *font;
    if (!validFont(language))
        return;
    if (pass.shadow) {
        /* The offset is target pixels, taken back to reference units through the scale of the open frame. */
        const float unitX = Hud_TargetX(1.0f) - Hud_TargetX(0.0f);
        const float unitY = Hud_TargetY(1.0f) - Hud_TargetY(0.0f);
        const float offset = R_TextShadowOffset(unitY * (float)g_hudReferenceViewportHeight);
        x += offset / unitX;
        y += offset / unitY;
    } else {
        rgba[0] = (uint8_t)style->envR;
        rgba[1] = (uint8_t)style->envG;
        rgba[2] = (uint8_t)style->envB;
    }
    font = ((void *)(uintptr_t)(Scene_StartWorldEffect(&g_world, fonts[language].resource, 16, 1)));
    if (!font)
        return;
    Com_Letters letters = lineLetters(text, &language);
    for (uint32_t letter = 0; Com_LettersTake(&letters, &letter);) {
        /* A font that lacks even the question mark leaves a space. */
        const uint32_t shown = fontHas(&language, letter) ? letter : ' ';
        rememberGlyph(font, language, shown == ' ' ? '0' : shown);
        if (length + 3 > sizeof line)
            G_Fatal("a line of game text is longer than %zu bytes", sizeof line - 3);
        length += Com_Utf8Put(shown, line + length); /* no font of the game has a letter of more than two bytes */
    }
    Cache_UnlockResource(0, font);
    line[length] = '\0';
    if (length == 0)
        return;
    R_FontLanguageSet(language);
    if (Hud_TextXY(line, x, y, width, height, rgba) != MOTECH_OK)
        G_Fatal("R_HudText failed for a line of game text in language %d", (int)language);
}


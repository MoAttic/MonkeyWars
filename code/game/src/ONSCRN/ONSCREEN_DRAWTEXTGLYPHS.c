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

static TextStep glyphStep(const u8 *text, s32 language)
{
    const u8 ch = text[0];
    const f32 cell = fonts[language].cell;
    if (language == 0)
        return (TextStep){g_fontAlternateGlyphLookup[ch], 0, Menu_GetGlyphAdvance(ch, text[1], cell, cell)};
    const u8 index = language <= 3 ? g_fontGlyphLookup[ch] : ch;
    const bool iconIndex = index == 37 || index == 43 || index == 61;
    const int icon = language == 1 && iconIndex;
    return (TextStep){index, icon, cell};
}

/* Hands the glyph of one character to the font cache of the renderer, unless it is there. */
static void rememberGlyph(CacheResourceNode *font, s32 language, u8 character)
{
    R_FontGlyph known;
    if (R_FontLookup(language, character, &known))
        return;
    const u8 text[2] = {character, 0};
    const TextStep step = glyphStep(text, language);
    if (step.index != 255)
        Text_RememberGlyphCell(font, step.index, language, character, (int)fonts[language].cell);
}

void OnScreen_RegisterTextGlyphs(s32 language)
{
    CacheResourceNode *font = validFont(language) ? Scene_StartWorldEffect(&g_world, fonts[language].resource, 16, 1) : NULL;
    if (!font)
        return;
    for (int code = '!'; code <= '~'; ++code) {
        const u8 character = (u8)code;
        rememberGlyph(font, language, character);
        if (R_FontLookup(language, character, NULL) && R_HudGlyphRegister(language, character) != MOTECH_OK)
            G_Fatal("the renderer refused glyph %d of language %d", character, (int)language);
    }
    Cache_UnlockResource(0, font);
}

/* Icons keep their viewport scale when the rest of a line shrinks to fit. */
f32 OnScreen_FitLine(const u8 *text, s32 language, f32 limit, f32 *scale)
{
    f32 cells = 0, icons = 0;
    if (!validFont(language) || limit <= 0)
        return 0;
    while (text && *text && *text != '\n') {
        const TextStep step = glyphStep(text++, language);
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
 * @param text Game text, one byte a character, ended by a null or a newline.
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
    while (text && *text && *text != '\n') {
        const TextStep step = glyphStep(text, language);
        unsigned code = step.index == 255 ? ' ' : *text;
        rememberGlyph(font, language, (u8)(code == ' ' ? '0' : code));
        if (length + 3 > sizeof line)
            G_Fatal("a line of game text is longer than %zu bytes", sizeof line - 3);
        if (code < 0x80) {
            line[length++] = (char)code;
        } else {
            line[length++] = (char)(0xC0u | code >> 6u);
            line[length++] = (char)(0x80u | (code & 0x3Fu));
        }
        ++text;
    }
    Cache_UnlockResource(0, font);
    line[length] = '\0';
    if (length == 0)
        return;
    R_FontLanguageSet(language);
    if (Hud_TextXY(line, x, y, width, height, rgba) != MOTECH_OK)
        G_Fatal("R_HudText failed for a line of game text in language %d", (int)language);
}


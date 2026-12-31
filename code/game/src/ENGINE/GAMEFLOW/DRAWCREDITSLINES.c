#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT20V1.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "ENGINE/GAMEFLOW/DRAWCREDITSLINES.H"

/* Draws the scrolling text lines from the current line index, fading each in with alpha sixteen times its distance below the top edge (capped at 255) and spacing lines ten 222ths of the screen height apart until past the bottom; the top edge is a zero-valued local, which keeps 0.0f in one saved register as the cartridge does. */





#if defined(VERSION_EU_X)
extern void OnScreen_DrawTextWithShadow(void *, f32, f32, f32, f32, s32, s32, s32);
#else
extern void OnScreen_DrawTextWithShadow(u8 *, f32, f32, f32, f32, s32, s32, s32);
#endif



void DrawCreditsLines(void) {
    s32 line;
    f32 y;
    char *text;
    f32 fade;
    s32 alpha;
    f32 top;

    top = 0.0f;
    /* A viewport of no height holds no line, and the step down it would never pass its bottom edge. */
    if (g_hudReferenceViewportHeight <= 0) {
        return;
    }
    line = g_creditsCurrentLine;
    y = g_creditsScrollPosition;
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeTwo();
    OnScreen_SetTextScale(1.0f, 1.0f);
    do {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        text = ((char *)(((void **)(g_creditsLocalizedLines[g_gameSettings.language]))[line]));
#else
        text = ((char *)(((void **)(g_creditsLocalizedLines[0]))[line]));
#endif
        if (text != 0) {
            fade = top;
            if (!(y < top)) {
                if (!(16.0f < y)) {
                    if (!(y < top)) {
                        fade = y * 16.0f;
                    }
                } else {
                    fade = 256.0f;
                }
            }
            if (fade > 255.0f) {
                fade = 255.0f;
            }
            alpha = (s32)fade;
            OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, alpha, alpha, alpha);
            if (y >= top) {
                /* The margin is a whole number of pixels. */
                const s32 left = g_hudReferenceViewportWidth * HUD_CREDITS_LEFT_MARGIN / HUD_REF_W;
                const s32 gridWidth = HUD_CREDITS_GRID_W;

#if defined(VERSION_EU_X)
                OnScreen_DrawTextWithShadow(text,
#else
                OnScreen_DrawTextWithShadow(((u8 *)(text)),
#endif
                              (f32)left,
                              y,
                              (f32)g_hudReferenceViewportWidth * (1.0f / (f32)gridWidth), (f32)g_hudReferenceViewportHeight * HUD_PER_REF_H, 1, alpha,
                              g_creditsTextDrawingEnabled);
#line 56
            }
            line++;
        }
        y += (f32)g_hudReferenceViewportHeight * 0.045045048f;
    } while (y <= (f32)g_hudReferenceViewportHeight);
}

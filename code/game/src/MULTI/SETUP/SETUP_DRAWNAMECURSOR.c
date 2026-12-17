#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"

#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/MENURECAT20V1.H"
#include "MULTI/SETUP_SETUPNAMESPINNER.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

/* The spinner's blink half-period: the float the data image places right after g_multiplayerNameEntryTimingLimits
 * (SETUP_NAME_CURSOR_CONSTANT_WORDS.CPP). */
extern const float g_multiplayerNameCursorConstantWordsUsRev1[2];

/* Draws a menu spinner: during the first half of its blink period (the timer of its g_multiplayerNameEntryStates entry up to g_multiplayerNameCursorConstantWordsUsRev1[0], the float after g_multiplayerNameEntryTimingLimits) it fills a two-pixel white bar under the digit its value selects, placed from the item's x at 0x14 by the character width Menu_GetWidgetStyle_EncodedDrawtextentrycursor reports scaled to the screen, with the style's alpha at 0x30 and 0x34, through OnScreen_SetupFillMode and OnScreen_DrawBevelBox; then draws the item through Menu_DrawLocalizedMenuItemText. */








extern int g_multiplayerNameEntryStates[];
#define g_multiplayerNameEntryStates STORAGE_VIEW(g_multiplayerNameEntryStates, Spinner [])



extern s32 Player_GetPlayerIndex(void *, void *);
extern PaddedFloatView *Menu_GetWidgetStyle(void *);

extern void Menu_DrawLocalizedMenuItemText(void *, int, int, int);

void Setup_DrawNameCursor(void *menu, MenuLocalizedTextItemView *item, void *third, StyleMultiDrawNameCursor *style) {
    s32 i;
    f32 width;
    f32 alpha;
    s32 x;
    unsigned int bits;

    i = Player_GetPlayerIndex(&g_playerViewRenderContext, GUEST_PTR(style->id, void *));
    if (g_multiplayerNameEntryStates[i].timer <= g_multiplayerNameCursorConstantWordsUsRev1[0]) {
        width = Menu_GetWidgetStyle(menu)->value * (f32)g_hudReferenceViewportWidth * g_multiplayerNameCursorWidthScale;
        x = (f32)item->x + (f32)g_multiplayerNameEntryStates[i].value * width;
        g_multiplayerItemRenderState = -1;
        alpha = style->alpha * (style->fade * (64.0f));
        OnScreen_SetupFillMode();
#if RAGE_NATIVE_SETTINGS
        {
            extern u32 n64c_f32_to_u32(f32);
            bits = n64c_f32_to_u32(alpha);
            OnScreen_DrawBevelBox(x, item->y - 2, (f32)x + width, item->y, 0, 0, 0xFF, 0xFF, 0xFF, (u8)bits);
        }
#else
        bits = !((2147483648.0f) <= alpha) ? (unsigned int)(s32)alpha : ((unsigned int)(s32)(alpha - (2147483648.0f)) | 0x80000000u);
        OnScreen_DrawBevelBox(x, item->y - 2, (f32)x + width, item->y, 0, 0, 0xFF, 0xFF, 0xFF, (u8)bits);
#endif
    }
    Menu_DrawLocalizedMenuItemText(menu, GUEST_WORD(int, item), GUEST_WORD(int, third), GUEST_WORD(int, style));
}

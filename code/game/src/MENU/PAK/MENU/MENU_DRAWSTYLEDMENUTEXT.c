#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "ONSCRN/HUD_DRAW.H"

/* Chooses a text style, updates its colours and scale, then draws the text. */
/* The values Menu_DrawStyledMenuText loads by address:
 * 0x800E2490 = 1.25 (float, k_menuTextSelectedColorScale in this cartridge's tables)
 * 0x800E2494 = 0.9 (float, unnamed in this cartridge's tables)
 * 0x800E2498 = 0.25 (float, k_menuTextDimColorScale in this cartridge's tables)
 * 0x800E28D0 = 4.48e-43 (float, g_hudReferenceViewportWidth in this cartridge's tables; not a literal: a variable, its value in the image, since g_hudReferenceViewportWidth: `sw` at %lo(g_hudReferenceViewportWidth) in Frontend_ApplyVideoMode.s)
 * 0x800E28D4 = 3.36e-43 (float, g_hudReferenceViewportHeight in this cartridge's tables)
 * 0x800E249C = 0.0035211267 (float, k_menuTextViewportWidthScale in this cartridge's tables)
 * 0x800E24A0 = 0.0045045046 (float, k_menuTextViewportHeightScale in this cartridge's tables)
 * 0x800E24A4 = 255.0 (float, k_menuTextAlphaMax in this cartridge's tables)
 * 0x800E24A8 = 1.0 (float, k_menuTextDrawScale in this cartridge's tables)
 */
u32 Defs_GetMemorySize(void);

int IsModeThirteen(void);

void Menu_DrawMenuPanel(MenuBuildState *menu, MenuBuildEntry *text, s32 relative);



                          /* unable to generate initializer: unknown type */





extern TextBoundsFont g_menuFontStyles[];


void OnScreen_SetupFillMode(void);

/* unable to generate initializer: unknown type */

void Menu_DrawStyledMenuText(MenuBuildEntry *option, CItemInfo *entry, CItemInfo *unusedBounds, MenuBuildState *menu, void *text, s32 forceTileMode) {
    f32 colorScale;
    s32 scaledRed;
    s32 scaledGreen;
    s32 scaledBlue;
    s32 scaledShadowRed;
    s32 unusedScaledShadowGreen;
    s32 unusedScaledShadowBlue;
    s32 styleIndex;
    s32 red;
    s32 green;
    s32 blue;
    s32 shadowRed;
    s32 renderMode;
    u32 styleFlags;
    u8 shadowOffset;
    TextBoundsFont *fontInfo;

    (void)unusedBounds;
    shadowOffset = 1;
    if ((IsModeThirteen() == 0) || !(option->flags & 0x40000000)) {
        if (g_gameSettings.local != 0) {
            if ((s32)option->flags < 0) {
                if (Defs_GetMemorySize() == 0x400000) {
                    goto block_5;
                }
            }
        }
    } else {
block_5:
        menu->shadowEnabled = 0;
    }
    if (option->flags & 0x08000000) {
        if (menu->shadowClearRequest != 0) {
            menu->shadowEnabled = 0;
        }
        Menu_DrawMenuPanel(menu, option, 1);
        Menu_DrawMenuPanel(menu, option, 0);
        shadowOffset = 0;
    }
    if (menu->shadowEnabled == 0) {
        shadowOffset = 0;
    }
    styleFlags = option->flags & 0x3FE0;
    styleIndex = 0;
    switch (styleFlags) {
    case 32: styleIndex = 0; break;
    case 64: styleIndex = 1; break;
    case 128: styleIndex = 2; break;
    case 0x100: styleIndex = 3; break;
    case 0x200: styleIndex = 4; break;
    case 0x400: styleIndex = 5; break;
    case 0x800: styleIndex = 6; break;
    case 0x1000: styleIndex = 7; break;
    case 0x2000: styleIndex = 8; break;
    default: styleIndex = 0; break;
    }
    fontInfo = &g_menuFontStyles[styleIndex];
    renderMode = fontInfo->kind;
    if (forceTileMode != 0) {
        renderMode = 6;
    }
    if (g_multiplayerItemRenderState != renderMode) {
        switch (renderMode) {                           /* irregular */
        case 0:
            OnScreen_SetupTextRendering();
            break;
        case 1:
            OnScreen_SetupTextRendering();
            OnScreen_LoadTextTileModeOne();
            break;
        case 2:
            OnScreen_SetupTextRendering();
            OnScreen_LoadTextTileModeTwo();
            break;
        case 6:
            OnScreen_SetupTextRendering();
            OnScreen_LoadTextTileModeOne();
            g_creditsTextDrawingEnabled = 1;
            break;
        }
        g_multiplayerItemRenderState = renderMode;
    }
    if (entry->entryIndex == menu->selected) {
        colorScale = 1.25f;
    } else if (!(option->flags & 0x01000000)) {
        colorScale = 0.25f;
    } else {
        colorScale = 0.9f;
    }
    scaledRed = (s32) ((f32) fontInfo->color0 * colorScale);
    red = 0xFF;
    if (scaledRed < 256) {
        red = scaledRed;
    }
    scaledGreen = (s32) ((f32) fontInfo->color1 * colorScale);
    green = 0xFF;
    if (scaledGreen < 256) {
        green = scaledGreen;
    }
    scaledBlue = (s32) ((f32) fontInfo->color2 * colorScale);
    blue = 0xFF;
    if (scaledBlue < 256) {
        blue = scaledBlue;
    }
    scaledShadowRed = (s32) ((f32) fontInfo->color3 * colorScale);
    shadowRed = 0xFF;
    if (scaledShadowRed < 256) {
        shadowRed = scaledShadowRed;
    }
    OnScreen_SetTextColors(red, green, blue, shadowRed,
        (s32)((f32)fontInfo->color4 * colorScale) > 0xFF ? 0xFF : (s32)((f32)fontInfo->color4 * colorScale),
        (s32)((f32)fontInfo->color5 * colorScale) > 0xFF ? 0xFF : (s32)((f32)fontInfo->color5 * colorScale));
    g_tutorialStatusBars.shadowX = (s32) fontInfo->shadowOffset;
    g_tutorialStatusBars.shadowY = (s32) fontInfo->shadowOffset;
    OnScreen_SetTextScale(fontInfo->scaleX * (f32) (g_hudReferenceViewportWidth) * HUD_PER_REF_W, fontInfo->scaleY * (f32) (g_hudReferenceViewportHeight) * HUD_PER_REF_H);
    if (shadowOffset != 0) {
        shadowOffset = fontInfo->shadowOffset;
    }
    Onscrn_DrawText(text, entry->left, entry->m_Top,(s32) (menu->openA * (menu->openB * 255.0f)), 0, (s32) shadowOffset, 1.0f, 1.0f);
}

void Menu_DrawMenuOptionSprite(MenuBuildEntry *option, CItemInfo *box, CItemInfo *unusedBounds, MenuBuildState *fadeState) {
    s32 boxAlpha;
    f32 right;
    f32 bottom;
    f32 width;
    f32 height;
    s32 *active;

    (void)unusedBounds;
    if (((IsModeThirteen() != 0) && (option->flags & 0x40000000)) || ((g_gameSettings.local != 0) && ((s32)option->flags < 0) && (Defs_GetMemorySize() == 0x400000))) {
        fadeState->shadowClearRequest = 1;
        if (g_multiplayerItemRenderState != 3) {
            g_multiplayerItemRenderState = 3;
        }
        OnScreen_SetupFillMode();
        width = (f32)box->width * box->m_ScaleX;
        height = (f32)box->height * box->m_ScaleY;
        bottom = (f32)box->m_Top;
        right = (f32)box->left;
        right += width;
        bottom += height;
        active = &g_gameSession.clockPaused;
        if (*active != 0) {
            if (g_gameSettings.local == 0) {
                boxAlpha = 128;
            } else if ((s32)option->flags < 0) {
                boxAlpha = 0xFF;
            } else {
                boxAlpha = 192;
            }
        } else {
            boxAlpha = 128;
        }
        OnScreen_DrawBevelBox(box->left, box->m_Top,(s32)right, (s32)bottom, 1, 0, 0, 0, 0, boxAlpha);
        return;
    }
    if (g_multiplayerItemRenderState != 3) {
        g_multiplayerItemRenderState = 3;
    }
    /* A picture that fills the view of its player, the tint behind the death dialog, covers the whole view on a wide target.
     * Every other picture keeps its square pixels. */
    const f32 scaleX = ((u32)option->flags & 0x10000000u) != 0 ? box->m_ScaleX / Hud_TextAspectScale() : box->m_ScaleX;
    OnScreen_DrawSpriteResource((s32)option->resource, 0, (s16)box->left, (s16)box->m_Top, scaleX, box->m_ScaleY, 1, (0xffffff00u | (u8)((s32) (fadeState->openA * (fadeState->openB * g_menuSpriteAlphaScale)))));
}

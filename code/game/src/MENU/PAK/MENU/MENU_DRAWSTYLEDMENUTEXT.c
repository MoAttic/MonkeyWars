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

int IsModeThirteen(void);

void Menu_DrawMenuPanel(MenuBuildState *menu, MenuBuildEntry *text, s32 relative);


                          /* unable to generate initializer: unknown type */


extern TextBoundsFont g_menuFontStyles[];


/* unable to generate initializer: unknown type */

/* The style an entry's flags name, one bit each from 32 on. None named is the first. */
static s32 style_of(u32 flags) {
    for (s32 style = 0; style < 9; style++) {
        if ((flags & 0x3FE0u) == 32u << (u32)style) {
            return style;
        }
    }
    return 0;
}

/* Prepares the panel and shadow of an entry. Returns whether its text casts a shadow. */
static bool prepare_panel(MenuBuildEntry *option, MenuBuildState *menu) {
    bool shadowed = true;

    if ((IsModeThirteen() != 0) && (option->flags & 0x40000000u) != 0) {
        menu->shadowEnabled = 0;
    }
    if ((option->flags & 0x08000000u) != 0) {
        if (menu->shadowClearRequest != 0) {
            menu->shadowEnabled = 0;
        }
        Menu_DrawMenuPanel(menu, option, 1);
        Menu_DrawMenuPanel(menu, option, 0);
        shadowed = false;
    }
    return shadowed && menu->shadowEnabled != 0;
}

/* Sets up the text renderer for a mode, once until another mode is drawn. */
static void set_text_mode(s32 mode) {
    if (g_multiplayerItemRenderState == mode) {
        return;
    }
    switch (mode) { /* irregular */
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
    default:
        break;
    }
    g_multiplayerItemRenderState = mode;
}

/* How bright an entry is drawn: the selected one brightest, an unavailable one dim. */
static f32 brightness(const MenuBuildEntry *option, const CItemInfo *entry, const MenuBuildState *menu) {
    if (entry->entryIndex == menu->selected) {
        return 1.25f;
    }
    return (option->flags & 0x01000000u) == 0 ? 0.25f : 0.9f;
}

/* A colour channel scaled and held to a byte's top. */
static s32 scaled_channel(s32 channel, f32 scale) {
    const s32 scaled = (s32)((f32)channel * scale);
    return scaled > 0xFF ? 0xFF : scaled;
}

void Menu_DrawStyledMenuText(MenuBuildEntry *option, CItemInfo *entry, CItemInfo *unusedBounds, MenuBuildState *menu, void *text, s32 forceTileMode) {
    (void)unusedBounds;
    bool drawShadow = prepare_panel(option, menu);
    const TextBoundsFont *fontInfo = &g_menuFontStyles[style_of(option->flags)];
    set_text_mode(forceTileMode != 0 ? 6 : fontInfo->kind);
    const f32 colorScale = brightness(option, entry, menu);
    OnScreen_SetTextColors(scaled_channel(fontInfo->color0, colorScale), scaled_channel(fontInfo->color1, colorScale),
                           scaled_channel(fontInfo->color2, colorScale), scaled_channel(fontInfo->color3, colorScale),
                           scaled_channel(fontInfo->color4, colorScale), scaled_channel(fontInfo->color5, colorScale));
    OnScreen_SetTextScale(fontInfo->scaleX * (f32) (g_hudReferenceViewportWidth) * HUD_PER_REF_W, fontInfo->scaleY * (f32) (g_hudReferenceViewportHeight) * HUD_PER_REF_H);
    if (drawShadow) {
        drawShadow = fontInfo->shadow != 0;
    }
    Onscrn_DrawText(text, entry->left, entry->m_Top,(s32) (menu->openA * (menu->openB * 255.0f)), 0, drawShadow ? 1 : 0, 1.0f, 1.0f);
}

void Menu_DrawMenuOptionSprite(MenuBuildEntry *option, CItemInfo *box, CItemInfo *unusedBounds, MenuBuildState *fadeState) {
    s32 boxAlpha;
    f32 right;
    f32 bottom;
    f32 width;
    f32 height;
    s32 *active;

    (void)unusedBounds;
    if ((IsModeThirteen() != 0) && (option->flags & 0x40000000u) != 0) {
        fadeState->shadowClearRequest = 1;
        if (g_multiplayerItemRenderState != 3) {
            g_multiplayerItemRenderState = 3;
        }
        width = (f32)box->width * box->m_ScaleX;
        height = (f32)box->height * box->m_ScaleY;
        bottom = (f32)box->m_Top;
        right = (f32)box->left;
        right += width;
        bottom += height;
        active = &g_gameSession.simFrozen;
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
    const bool fills = ((u32)option->flags & 0x10000000u) != 0;
    const f32 scaleX = fills ? box->m_ScaleX / Hud_TextAspectScale() : box->m_ScaleX;
    /* A menu of a small view is shrunk about its middle, which the tint over the whole view is not. */
    const f32 content = Hud_ContentScaleSet(1.0f);
    (void)Hud_ContentScaleSet(fills ? 1.0f : content);
    OnScreen_DrawSpriteResource((s32)option->resource, 0, (s16)box->left, (s16)box->m_Top, scaleX, box->m_ScaleY, 1, (0xffffff00u | (u8)((s32) (fadeState->openA * (fadeState->openB * g_menuSpriteAlphaScale)))));
    (void)Hud_ContentScaleSet(content);
}

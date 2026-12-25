#include <stdint.h>
#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/NAME.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "ONSCRN/HUD_DRAW.H"

u32 Defs_GetMemorySize(void);
int IsModeThirteen(void);
u8 *Menu_GetDynamicItemText(MenuBuildEntry *);
f32 Menu_MeasureLine(u8 *, f32, f32);
void *Menu_GetListContext(s8 *);
extern f32 g_menuTextScreenHeightScale;
extern f32 g_menuTextFontHeightPadding;
extern f32 g_menuTextFontHeightScale;
extern f32 g_menuTextAlternateFontHeightScale;
extern f32 g_menuTextScreenWidthScale;
extern f32 g_menuTextAlternateScreenHeightScale;
extern TextBoundsFont g_menuFontStyles[];

/* The pixel a float names. A value no pixel can hold saturates and a value that is no number is pixel zero. */
static s32 to_pixels(f32 value) {
    if (value != value) {
        return 0;
    }
    if (value >= 2147483520.0f) {
        return 2147483520;
    }
    return value <= -2147483648.0f ? INT32_MIN : (s32)value;
}

static __inline__ TextBoundsFont *textBoundsFont(MenuBuildEntry *text) {
    s32 style = 0;
    switch (text->flags & 0x3FE0u) {
    case 32: style = 0; break;
    case 64: style = 1; break;
    case 128: style = 2; break;
    case 0x100: style = 3; break;
    case 0x200: style = 4; break;
    case 0x400: style = 5; break;
    case 0x800: style = 6; break;
    case 0x1000: style = 7; break;
    case 0x2000: style = 8; break;
    default: style = 0; break;
    }
    style += MENU_LANGUAGE * 9;
    return &g_menuFontStyles[style];
}

/* Measures a text item into its metrics: size by kind (glyph run, image, three-part composite, box), then the scaled screen
 * rectangle from the item position (284 x 222 virtual screen). */
void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics) {
    MenuBuildEntry part;
    CItemInfo first, second, third;
    GameplayCamera *data;
    TextBoundsFont *font;
    TextBoundsRecord23 *box;
    u8 *string;
    s32 count, width;
    f32 size, w, sx, sy;

    data = (GameplayCamera *)Menu_GetListContext((s8 *)(((MenuBuildState *)(text->menu))->owner));
    metrics->m_ScaleY = g_menuTextDefaultScale;
    metrics->m_ScaleX = g_menuTextDefaultScale;
    switch (text->type) {
    case 0:
    case 5:
        font = textBoundsFont(text);
        if (font->kind == 0) {
            size = font->width;
            if (text->type == 5) {
                string = Menu_GetDynamicItemText(text);
            } else {
                string = ((u8 *)(((void **)(uintptr_t)(text->resource))[MENU_LANGUAGE]));
            }
            w = Menu_MeasureLine(string, size, size);
        } else {
            count = 0;
            if (text->type == 5) {
                string = Menu_GetDynamicItemText(text);
            } else {
                string = ((u8 *)(((void **)(uintptr_t)(text->resource))[MENU_LANGUAGE]));
            }
            while (string != 0 && *string != 0 && *string != '\n') {
                string++;
                count++;
            }
            w = (f32)count * font->width;
        }
        if ((text->flags & 0x08000000u) != 0) {
            metrics->height = to_pixels((f32)g_hudReferenceViewportHeight * g_menuTextScreenHeightScale);
        } else if (font->kind == 2 && g_hudReferenceViewportHeight >= 223) {
            metrics->height = to_pixels((font->height + g_menuTextFontHeightPadding) * (f32)g_hudReferenceViewportHeight *
                                        g_menuTextFontHeightScale);
        } else {
            metrics->height = to_pixels(font->height * (f32)g_hudReferenceViewportHeight * g_menuTextFontHeightScale);
        }
        /* The glyphs draw with square pixels, so a line covers fewer columns on a wide target. Measured at the drawn width
         * it centres on the view of its player. The product of a long line and a wide target needs 64 bits. */
        metrics->width = (s32)((int64_t)to_pixels(w) * g_hudReferenceViewportWidth / 284);
        metrics->width = to_pixels((f32)metrics->width * Hud_TextAspectScale());
        break;
    case 4:
        font = textBoundsFont(text);
        metrics->width = to_pixels(font->width);
        metrics->height = to_pixels(font->height * (f32)g_hudReferenceViewportHeight * g_menuTextAlternateFontHeightScale);
        break;
    case 1:
        if ((IsModeThirteen() != 0 && (text->flags & 0x40000000u) != 0) ||
            (g_gameSettings.local != 0 && (s32)text->flags < 0 && Defs_GetMemorySize() == 0x400000)) {
            metrics->width = 284;
            metrics->height = 222;
        } else {
            OnScreen_GetImageDimensions((s32)text->resource, 0, &metrics->width, &metrics->height);
        }
        if ((text->flags & 0x10000000u) != 0 && metrics->width != 0 && metrics->height != 0) {
            sx = data->viewWidth / (f32)metrics->width;
            sy = data->viewHeight / (f32)metrics->height;
        } else {
            sx = (f32)g_hudReferenceViewportWidth * g_menuTextScreenWidthScale;
            sy = (f32)g_hudReferenceViewportHeight * g_menuTextAlternateScreenHeightScale;
        }
        metrics->m_ScaleX = sx;
        metrics->m_ScaleY = sy;
        break;
    case 2:
        first = *metrics;
        part = *text;
        part.type = 0;
        Menu_MeasureMenuText(&part, &first);
        second = *metrics;
        part = *text;
        part.type = 1;
        part.resource = 0;
        Menu_MeasureMenuText(&part, &second);
        third = *metrics;
        part = *text;
        part.type = 1;
        part.resource = 0;
        Menu_MeasureMenuText(&part, &third);
        width = second.width + third.width;
        if (width < first.width) {
            width = first.width;
        }
        metrics->width = width;
        metrics->height = first.height + second.height + (third.height - second.height) / 2;
        break;
    case 3:
        box = (TextBoundsRecord23 *)(uintptr_t)(text->resource);
        metrics->width = to_pixels((f32)box->width * data->viewWidth / (f32)g_hudReferenceViewportWidth);
        metrics->height = to_pixels((f32)box->height * data->viewHeight / (f32)g_hudReferenceViewportHeight);
        break;
    default:
        metrics->width = 1;
        metrics->height = 1;
        break;
    }
    const s32 x = text->x * g_hudReferenceViewportWidth / 284;
    if ((text->flags & 0x8000u) == 0) {
        if ((text->flags & 0x4000u) != 0) {
            metrics->left = metrics->right + x;
        } else {
            metrics->left = x;
        }
    }
    metrics->right = to_pixels((f32)metrics->left + (f32)metrics->width * metrics->m_ScaleX);
    const s32 y = text->y * g_hudReferenceViewportHeight / 222;
    if ((text->flags & 0x20000u) == 0) {
        if ((text->flags & 0x10000u) != 0) {
            metrics->m_Top = metrics->m_Bottom + y;
        } else {
            metrics->m_Top = y;
        }
    }
    metrics->m_Bottom = to_pixels((f32)metrics->m_Top + (f32)metrics->height * metrics->m_ScaleY);
}

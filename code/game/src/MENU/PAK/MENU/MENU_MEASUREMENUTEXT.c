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
#include "MENU/PAK/pak_menu_entries.H"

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

/* The text of an entry: made for the moment, or the one of the language. */
static u8 *item_text(MenuBuildEntry *text) {
    if (text->type == 5) {
        return Menu_GetDynamicItemText(text);
    }
    return ((u8 *)(((void **)(uintptr_t)(text->resource))[MENU_LANGUAGE]));
}

/* The width of a text in a font: by its glyphs, or a fixed width each. */
static f32 text_width(MenuBuildEntry *text, const TextBoundsFont *font) {
    const u8 *string = item_text(text);

    if (font->kind == 0) {
        const f32 size = font->width;
        return Menu_MeasureLine((u8 *)string, size, size);
    }
    s32 count = 0;
    while (string != 0 && *string != 0 && *string != '\n') {
        string++;
        count++;
    }
    return (f32)count * font->width;
}

static void measure_run(MenuBuildEntry *text, CItemInfo *metrics) {
    const TextBoundsFont *font = textBoundsFont(text);
    const f32 w = text_width(text, font);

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
}

static void measure_image(const MenuBuildEntry *text, const GameplayCamera *data, CItemInfo *metrics) {
    if (IsModeThirteen() != 0 && (text->flags & 0x40000000u) != 0) {
        metrics->width = 284;
        metrics->height = 222;
    } else {
        OnScreen_GetImageDimensions((s32)text->resource, 0, &metrics->width, &metrics->height);
    }
    const bool fills = (text->flags & 0x10000000u) != 0 && metrics->width != 0;
    if (fills && metrics->height != 0) {
        metrics->m_ScaleX = data->viewWidth / (f32)metrics->width;
        metrics->m_ScaleY = data->viewHeight / (f32)metrics->height;
        return;
    }
    metrics->m_ScaleX = (f32)g_hudReferenceViewportWidth * g_menuTextScreenWidthScale;
    metrics->m_ScaleY = (f32)g_hudReferenceViewportHeight * g_menuTextAlternateScreenHeightScale;
}

/* A text over two images, as wide as the wider of the two rows. */
static void measure_composite(const MenuBuildEntry *text, CItemInfo *metrics) {
    MenuBuildEntry part = *text;
    CItemInfo first = *metrics;
    part.type = 0;
    Menu_MeasureMenuText(&part, &first);
    CItemInfo second = *metrics;
    part = *text;
    part.type = 1;
    part.resource = 0;
    Menu_MeasureMenuText(&part, &second);
    CItemInfo third = *metrics;
    part = *text;
    part.type = 1;
    part.resource = 0;
    Menu_MeasureMenuText(&part, &third);
    const s32 width = second.width + third.width;
    metrics->width = width < first.width ? first.width : width;
    metrics->height = first.height + second.height + (third.height - second.height) / 2;
}

static void measure_size(MenuBuildEntry *text, const GameplayCamera *data, CItemInfo *metrics) {
    switch (text->type) {
    case 0:
    case 5:
        measure_run(text, metrics);
        break;
    case 4: {
        const TextBoundsFont *font = textBoundsFont(text);
        metrics->width = to_pixels(font->width);
        metrics->height = to_pixels(font->height * (f32)g_hudReferenceViewportHeight * g_menuTextAlternateFontHeightScale);
        break;
    }
    case 1:
        measure_image(text, data, metrics);
        break;
    case 2:
        measure_composite(text, metrics);
        break;
    case 3: {
        const TextBoundsRecord23 *box = (const TextBoundsRecord23 *)(uintptr_t)(text->resource);
        metrics->width = to_pixels((f32)box->width * data->viewWidth / (f32)g_hudReferenceViewportWidth);
        metrics->height = to_pixels((f32)box->height * data->viewHeight / (f32)g_hudReferenceViewportHeight);
        break;
    }
    default:
        metrics->width = 1;
        metrics->height = 1;
        break;
    }
}

/* The screen rectangle of an entry. Flags keep a coordinate of the one before or continue from its far side. */
static void place_item(const MenuBuildEntry *text, CItemInfo *metrics) {
    const s32 x = text->x * g_hudReferenceViewportWidth / 284;
    if ((text->flags & 0x8000u) == 0) {
        metrics->left = (text->flags & 0x4000u) != 0 ? metrics->right + x : x;
    }
    metrics->right = to_pixels((f32)metrics->left + (f32)metrics->width * metrics->m_ScaleX);
    const s32 y = text->y * g_hudReferenceViewportHeight / 222;
    if ((text->flags & 0x20000u) == 0) {
        metrics->m_Top = (text->flags & 0x10000u) != 0 ? metrics->m_Bottom + y : y;
    }
    metrics->m_Bottom = to_pixels((f32)metrics->m_Top + (f32)metrics->height * metrics->m_ScaleY);
}

/* Measures a text item into its metrics: size by kind (glyph run, image, three-part composite, box), then the scaled screen
 * rectangle from the item position (284 x 222 virtual screen). */
void Menu_MeasureMenuText(MenuBuildEntry *text, CItemInfo *metrics) {
    const GameplayCamera *data =
        (const GameplayCamera *)Menu_GetListContext((s8 *)(((MenuBuildState *)(text->menu))->owner));

    metrics->m_ScaleY = g_menuTextDefaultScale;
    metrics->m_ScaleX = g_menuTextDefaultScale;
    measure_size(text, data, metrics);
    place_item(text, metrics);
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_MENU_ITEM_METRICS_H
#define COMMON_MENU_ITEM_METRICS_H

#include "TYPES.H"

typedef struct CItemInfo_t CItemInfo;
struct CItemInfo_t {
    s32 entryIndex;
    s32 width;
    s32 height;
    f32 m_ScaleX; /* 0x0C */
    f32 m_ScaleY; /* 0x10 */
    s32 left; /* 0x14 */
    s32 right; /* 0x18 */
    s32 m_Top; /* 0x1C */
    s32 m_Bottom; /* 0x20 */
};

/* The cartridge loads the low half of each coordinate, then passes signed halfwords. */
static inline void Player_GetPulsingMenuSpritePosition(const CItemInfo *caption, s32 drop,
                                                       s16 *x, s16 *y)
{
    u32 halfWidth = (u32)(caption->width >> 1);
    *x = (s16)((u16)caption->left - halfWidth * 8);
    *y = (s16)((u16)caption->m_Top + (u32)drop);
}

#define RESPAWN_PROMPT_HALF 0.5f /* the middle of a span: of the viewport and of the text line */

/* The respawn entry is flagged 0x20000000, so Menu_DrawMenuEntries zeroes its width and places left at the centre of
   the menu. The prompt text is drawn centred on that x, so it needs no half width and no fixed reference size. */
static inline s16 Player_GetRespawnPromptCenterX(const CItemInfo *caption)
{
    return (s16)caption->left;
}

/* The menu centres its entries on data->y + data->height / 2 + menu->y, where data is the viewport of the player the
   menu belongs to (the camera behind the list context of the entry): the whole screen for one player and a panel for
   two to four. The prompt text is as tall as the menu measures it, so its top sits half that height above the viewport
   centre. */
static inline s16 Player_GetRespawnPromptTop(f32 viewportTop, f32 viewportHeight, f32 menuOffsetY, f32 textHeight)
{
    f32 centre = viewportTop + viewportHeight * RESPAWN_PROMPT_HALF + menuOffsetY;
    f32 top = centre - textHeight * RESPAWN_PROMPT_HALF;
    return (s16)(top < 0.0f ? top - RESPAWN_PROMPT_HALF : top + RESPAWN_PROMPT_HALF);
}

static inline void Player_GetRespawnPromptAnchor(const CItemInfo *caption, f32 viewportTop, f32 viewportHeight,
                                                 f32 menuOffsetY, f32 textHeight, s16 *centerX, s16 *top)
{
    *centerX = Player_GetRespawnPromptCenterX(caption);
    *top = Player_GetRespawnPromptTop(viewportTop, viewportHeight, menuOffsetY, textHeight);
}

#define MENU_PADDED_LINE_MIN_HEIGHT 223 /* Menu_MeasureMenuText: reference height from which kind 2 text is padded */

/* The height the menu measures for one line of a font (Menu_MeasureMenuText, mode 0): the compact tile mode, kind 2,
   adds a padding once the reference height reaches 223 lines. */
static inline f32 Player_MeasureRespawnPromptHeight(s32 fontKind, f32 fontHeight, f32 padding, f32 heightScale,
                                                    s32 referenceHeight)
{
    if (fontKind == 2 && referenceHeight >= MENU_PADDED_LINE_MIN_HEIGHT)
        return (fontHeight + padding) * (f32)referenceHeight * heightScale;
    return fontHeight * (f32)referenceHeight * heightScale;
}

/* Any pad button pressed this frame (the low half of ControllerProfile.pressedButtons) respawns. */
static inline s32 Player_IsAnyButtonPressed(u32 pressedButtons)
{
    return (pressedButtons & 0xFFFFu) != 0;
}

/* The prompt text pulses between a third and full strength so it never disappears. amount is 0 to 255. */
static inline s32 Player_RespawnPromptAlpha(s32 amount)
{
    if (amount < 0)
        amount = 0;
    if (amount > 255)
        amount = 255;
    return 85 + amount * 170 / 255;
}

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_ITEM_METRICS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_ITEM_METRICS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

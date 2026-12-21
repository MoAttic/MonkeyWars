/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/MENU_ITEM_METRICS.H"

_Static_assert(__builtin_offsetof(CItemInfo, width) == 0x04, "menu width offset");
_Static_assert(__builtin_offsetof(CItemInfo, m_ScaleX) == 0x0c, "menu X scale offset");
_Static_assert(__builtin_offsetof(CItemInfo, m_ScaleY) == 0x10, "menu Y scale offset");
_Static_assert(__builtin_offsetof(CItemInfo, left) == 0x14, "menu X offset");
_Static_assert(__builtin_offsetof(CItemInfo, m_Top) == 0x1c, "menu Y offset");
_Static_assert(sizeof(CItemInfo) == 0x24, "menu metrics size");

int main(void)
{
    CItemInfo caption = { .left = 240 };
    s16 x, y;

    Player_GetPulsingMenuSpritePosition(&caption, 80, &x, &y);
    if (x != 240 || y != 80)
        return 1;

    caption.left = 0x12340005;
    caption.m_Top = 0x5678fff0;
    caption.width = 3;
    Player_GetPulsingMenuSpritePosition(&caption, 45, &x, &y);
    if (x != -3 || y != 29)
        return 1;

    caption.left = 0x00007ffc;
    caption.m_Top = 0x00007ff0;
    caption.width = -3;
    Player_GetPulsingMenuSpritePosition(&caption, 80, &x, &y);
    if (x != -32756 || y != -32704)
        return 1;

    /* The prompt is centred on the viewport of its player, whatever the width, height or offset of the viewport. */
    {
        const f32 tops[] = {0, 0, 120, 0, 240};
        const f32 heights[] = {480, 240, 120, 360, 240};
        for (int i = 0; i < 5; i++) {
            CItemInfo c = { .left = 320, .m_Top = 7, .width = 0 };
            s16 cx, top;
            Player_GetRespawnPromptAnchor(&c, tops[i], heights[i], 0.0f, 20.0f, &cx, &top);
            if (cx != 320 || top + 10 != (s32)(tops[i] + heights[i] / 2))
                return 1;
        }
    }
    /* Any button, not only A (0x8000), triggers the respawn. */
    if (!Player_IsAnyButtonPressed(0x8000) || !Player_IsAnyButtonPressed(0x0001) ||
        !Player_IsAnyButtonPressed(0x0020) || !Player_IsAnyButtonPressed(0x4000) ||
        Player_IsAnyButtonPressed(0) || Player_IsAnyButtonPressed(0x10000))
        return 1;
    if (Player_RespawnPromptAlpha(-5) != 85 || Player_RespawnPromptAlpha(0) != 85 ||
        Player_RespawnPromptAlpha(255) != 255 || Player_RespawnPromptAlpha(999) != 255)
        return 1;
    return 0;
}

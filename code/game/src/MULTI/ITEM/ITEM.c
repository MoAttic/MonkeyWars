#include "TYPES.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "COMMON/PLAYERRECAT64E.H"
#include "MULTI/INITIAL.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "MULTI/ITEM.H"

#if defined(VERSION_DE)
unsigned int g_multiItemTextPadding[1] = {
    0x00008021,
};
#endif
#if defined(VERSION_EU_X)
unsigned int g_multiItemTextPadding[1] = {
    0x8FB100B4,
};
#endif

void Multi_DrawPlayerItemAvailability(struct MultiplayerItemAvailabilityView *item, MenuOptionBox *box, s32 unused, struct HolderMultiIsPlayerItemAvailable *context) {
#if __SIZEOF_POINTER__ > 4
    struct ItemDef *def = GUEST_GET(item->def, struct ItemDef *);
#else
#line 24
    struct ItemDef *def = item->def;
#endif
#line 25
    s32 type = def->type;
    s32 index = def->index;
#if __SIZEOF_POINTER__ > 4
    struct PlayerItemInventoryView *player = GUEST_GET(context->player, struct PlayerItemInventoryView *);
#else
#line 27
    struct PlayerItemInventoryView *player = context->player;
#endif
#line 28
    s32 available = 0;
    switch (type) {
    case 4350:
        if (index >= 0) {
            if (index < 3) goto low;
            if (index < 6) goto high;
            break;
        low:
            available = index < player->count64D;
            break;
        high:
            available = index - 3;
            available = available < player->count64E;
        }
        break;
    case 4500:
        available = player->flags[index] != 0;
        break;
    }
    if (g_multiplayerItemRenderState != 5) {
        g_multiplayerItemRenderState = 5;
        Onscrn_SetupSpriteMode((s32)(context->fade * (context->alpha * g_playerItemAlphaScale[0])));
    }
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 51
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 52
    gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
    if (available) {
#if __SIZEOF_POINTER__ > 4
        gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 255, 255, 255, (s32)(context->fade * (context->alpha * g_playerItemAlphaScale[1])));
#else
#line 54
        gDPSetEnvColor(g_displayListCursor++, 255, 255, 255, (s32)(context->fade * (context->alpha * g_playerItemAlphaScale[1])));
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 50, 50, 50, (s32)(context->fade * (context->alpha * g_playerItemDisabledAlphaScale)));
#else
#line 56
        gDPSetEnvColor(g_displayListCursor++, 50, 50, 50, (s32)(context->fade * (context->alpha * g_playerItemDisabledAlphaScale)));
#endif
    }
    OnScreen_DrawSpriteResource(item->resource, 0, box->left, box->top, box->scaleX, box->scaleY, 1);
}

/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void Multi_EmptyItemHook(void) {
}

/* Reports whether an item is available to the player: for item type 0x10FE its index 0-2 must be below the player's count at 0x64D and 3-5 (less three) below the count at 0x64E, and for type 0x1194 the player's flag byte at 0x644 for the index must be set; any other type or index gives zero. */








/* Reports whether an item is available to the player: indices 0-2 and 3-5 of type 0x10FE are checked against the player's two counts, type 0x1194 against its flag table. */
s32 Multi_IsPlayerItemAvailable(struct MultiplayerItemAvailabilityView *item, struct HolderMultiIsPlayerItemAvailable *holder) {
#if __SIZEOF_POINTER__ > 4
    struct ItemDef *def = GUEST_GET(item->def, struct ItemDef *);
#else
#line 76
    struct ItemDef *def = item->def;
#endif
#line 77
    s32 type = def->type;
    s32 index = def->index;
#if __SIZEOF_POINTER__ > 4
    struct PlayerItemInventoryView *player = GUEST_GET(holder->player, struct PlayerItemInventoryView *);
#else
#line 79
    struct PlayerItemInventoryView *player = holder->player;
#endif
#line 80
    s32 result = 0;

    switch (type) {
    case 4350:
        if (index >= 0) {
            if (index < 3) {
                goto low;
            }
            if (index < 6) {
                goto high;
            }
            break;
        low:
            result = index < player->count64D;
            break;
        high:
            result = index - 3;
            result = result < player->count64E;
        }
        break;
    case 4500:
        result = player->flags[index] != 0;
        break;
    }
    return result;
}

/* Calls SoundElement_DisableMusicGainOverride and then returns what Menu_TryCreateMenu gives for the same three arguments. */
extern void SoundElement_DisableMusicGainOverride(void);
extern s32 Menu_TryCreateMenu(void *, void *, void *);

s32 Multi_CreateMenuWithDefaultMusicGain(void *first, void *second, void *third) {
    SoundElement_DisableMusicGainOverride();
    return Menu_TryCreateMenu(first, second, third);
}

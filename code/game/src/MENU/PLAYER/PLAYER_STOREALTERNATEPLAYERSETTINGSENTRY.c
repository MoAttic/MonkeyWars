#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCREEN.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsScreen;
#else
#line 7
#undef g_playerSettingsScreen
extern GUEST_PTR_FIELD(void *) g_playerSettingsScreen;
#define g_playerSettingsScreen STORAGE_VIEW(g_playerSettingsScreen, struct MenuStepState *)
#endif
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/INTEGERSTATE530.H"
#include "MENU/PLAYER_INITPLAYERSETTINGSSCREEN.H"
#include "MENU/PLAYER_STOREALTERNATEPLAYERSETTINGSENTRY.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "PORT/CONTROL_SCHEME.H"

/* Stores entryIndex into its own g_playerSettingsSlotByteBase entry and pushes the five settings of slot entryIndex of the g_profileSlotSettingsByte7B table into the objects g_alternatePlayerSettingsScreen holds through SmpButton_SelectListEntry_PlayerInitplayersettingsscreen and SmpSlider_SetSliderItem. Adapted from Player_SelectPlayerSettingsEntry_PlayerStorealternateplayersettingsentry with g_playerSettingsScreen changed to g_alternatePlayerSettingsScreen and the object fields moved down by eight bytes. */


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_alternatePlayerSettingsScreen;
#else
#line 18
extern GUEST_PTR_FIELD(void *) g_alternatePlayerSettingsScreen;
#define g_alternatePlayerSettingsScreen STORAGE_VIEW(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)
#endif







extern void SmpButton_SelectListEntry(void *, s32);

extern void SmpSlider_SetSliderItem(void *, s32);

extern u8 g_playerSettings[];

extern s32 SmpButton_GetListSelection(void *);

extern s32 SmpSlider_GetSliderItem(void *);

/* Releases the object g_playerSettingsScreen holds through Cache_FreeMemory, clears g_playerSettingsScreen and returns zero. */



/* Acts on the mode of the menu held first in the block g_playerSettingsScreen points to: in mode 4 it calls
   MarkMenuEventHandled and then either SmXlate_SwitchScreen with the block's word at 0x20, when that is not -1,
   or Menu_ReturnToPreviousScreen. Returns zero. */




extern s32 SmpSlider_GetTransitionMode(void *);




/* Calls MarkMenuEventHandled; when Menu_GetFocusedElementId reports 0x60, passes the word at offset 0x28 of the object
   g_playerSettingsScreen points to to Player_StorePlayerSettingsEntry, then sets its word at 0x20 to -1 and calls SmpSlider_SetTransitionMode
   on its first word with 2. Returns zero. */



void Player_SelectAlternatePlayerSettingsEntry(s32 entryIndex) {
    u8 *slot = &g_gameSettings.playerSettings[entryIndex].slot;

    Port_ShowProfileScheme(&g_profileSlotSettingsByte7B[entryIndex * 400], &g_profileSlotSettingsByte7D[entryIndex * 400], entryIndex);
    *slot = entryIndex;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->a, void *), g_profileSlotSettingsByte7B[entryIndex * 400]);
#else
#line 62
    SmpButton_SelectListEntry(g_alternatePlayerSettingsScreen->a, g_profileSlotSettingsByte7B[entryIndex * 400]);
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->b, void *), g_profileSlotSettingsByte7D[entryIndex * 400]);
#else
#line 63
    SmpButton_SelectListEntry(g_alternatePlayerSettingsScreen->b, g_profileSlotSettingsByte7D[entryIndex * 400]);
#endif
#line 64
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetSliderItem(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->c, void *), g_profileSlotSettingsByte79[entryIndex * 400]);
#else
#line 64
    SmpSlider_SetSliderItem(g_alternatePlayerSettingsScreen->c, g_profileSlotSettingsByte79[entryIndex * 400]);
#endif
#line 65
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetSliderItem(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->d, void *), g_profileSlotSettingsByte7A[entryIndex * 400]);
#else
#line 65
    SmpSlider_SetSliderItem(g_alternatePlayerSettingsScreen->d, g_profileSlotSettingsByte7A[entryIndex * 400]);
#endif
#line 66
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->e, void *), g_profileSlotSettingsByte82[entryIndex * 400]);
#else
#line 66
    SmpButton_SelectListEntry(g_alternatePlayerSettingsScreen->e, g_profileSlotSettingsByte82[entryIndex * 400]);
#endif
#line 67
}

void Player_StoreAlternatePlayerSettingsEntry(s32 entryIndex) {
    u8 *config;

    config = g_playerSettings + entryIndex * sizeof(Shared_PlayerSettingsRecord);
#if __SIZEOF_POINTER__ > 4
    g_profileSlotSettingsByte7B[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->a, void *));
#else
#line 73
    g_profileSlotSettingsByte7B[entryIndex * 400] = SmpButton_GetListSelection(g_alternatePlayerSettingsScreen->a);
#endif
#line 74
    do {
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte7D[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->b, void *));
#else
#line 75
        g_profileSlotSettingsByte7D[entryIndex * 400] = SmpButton_GetListSelection(g_alternatePlayerSettingsScreen->b);
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte79[entryIndex * 400] = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->c, void *));
#else
#line 76
        g_profileSlotSettingsByte79[entryIndex * 400] = SmpSlider_GetSliderItem(g_alternatePlayerSettingsScreen->c);
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte7A[entryIndex * 400] = SmpSlider_GetSliderItem(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->d, void *));
#else
#line 77
        g_profileSlotSettingsByte7A[entryIndex * 400] = SmpSlider_GetSliderItem(g_alternatePlayerSettingsScreen->d);
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
        g_profileSlotSettingsByte82[entryIndex * 400] = SmpButton_GetListSelection(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, struct StateMenuSelectAlternatePlayerSettingsEntry *)->e, void *));
#else
#line 78
        g_profileSlotSettingsByte82[entryIndex * 400] = SmpButton_GetListSelection(g_alternatePlayerSettingsScreen->e);
#endif
#line 79
    } while (0);
    if (n64c_control_scheme() >= 0) {
        g_profileSlotSettingsByte7B[entryIndex * 400] = PC_CONTROL_SCHEME;
        g_profileSlotSettingsByte7D[entryIndex * 400] = 0;
        g_profileSlotSettingsByte82[entryIndex * 400] = 0;
    }
    config[123] = g_profileSlotSettingsByte7B[entryIndex * 400];
    config[125] = g_profileSlotSettingsByte7D[entryIndex * 400];
    config[121] = g_profileSlotSettingsByte79[entryIndex * 400];
    config[122] = g_profileSlotSettingsByte7A[entryIndex * 400];
    config[130] = g_profileSlotSettingsByte82[entryIndex * 400];
    Port_StoreProfileScheme(entryIndex, g_profileSlotSettingsByte7B[entryIndex * 400]);
}

s32 Player_FreePlayerSettingsScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *));
#else
#line 88
    Cache_FreeMemory(g_playerSettingsScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerSettingsScreen, 0);
#else
#line 89
    g_playerSettingsScreen = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_EmptySettingsEntryHook(void) {
    return 0;
}

s32 Player_UpdatePlayerSettingsExit(void) {
#if __SIZEOF_POINTER__ > 4
    switch (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->menu, void *))) {
#else
#line 100
    switch (SmpSlider_GetTransitionMode(g_playerSettingsScreen->menu)) {
#endif
#line 101
    case 3:
        break;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->value != -1) {
#else
#line 105
        if (g_playerSettingsScreen->value != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->value);
#else
#line 106
            SmXlate_SwitchScreen(g_playerSettingsScreen->value);
#endif
        } else {
            Menu_ReturnToPreviousScreen();
        }
        break;
    }
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_EmptySettingsConfirmHook(void) {
    return 0;
}

s32 Player_ConfirmPlayerSettingsEntry(void) {
    struct MenuStepState *state;
    MarkMenuEventHandled();
#if defined(VERSION_DE)
    if (Menu_GetFocusedElementId() == 94) {
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    if (Menu_GetFocusedElementId() == 96) {
#elif defined(VERSION_EU_X)
    if (Menu_GetFocusedElementId() == 100) {
#endif
#if __SIZEOF_POINTER__ > 4
        Player_StorePlayerSettingsEntry(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item);
#else
#line 131
        Player_StorePlayerSettingsEntry(g_playerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(g_playerSettingsScreen, struct MenuStepState *);
#else
#line 132
        state = g_playerSettingsScreen;
#endif
        state->value = -1;
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_GET(state->menu, struct SliderTransitionView *), 2);
#else
#line 134
        SmpSlider_SetTransitionMode(state->menu, 2);
#endif
#line 135
    }
    return 0;
}

#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/MEASUREDRECAT0V1.H"
#include "COMMON/MEASURED.H"
#include "COMMON/MEASUREDRECAT14V4.H"
#include "COMMON/MEASUREDRECAT14V2.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ARGB_COLOR.H"
#include "COMMON/GFX.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/SCREEN.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/GROUP.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/MTX.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/COLORENTRY.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/OBJRECAT18V1.H"
#include "COMMON/ALPARAM_S.H"
#include "COMMON/ALDELAY28.H"
#include "COMMON/OSPIHANDLE_S.H"
#include "COMMON/OSTASK_T.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/CTX.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/LABEL.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/OBJB.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_alternatePlayerSettingsScreen;
#else
#line 64
extern GUEST_PTR_FIELD(void *) g_alternatePlayerSettingsScreen;
#define g_alternatePlayerSettingsScreen STORAGE_VIEW(g_alternatePlayerSettingsScreen, StyleNextState *)
#endif
#include "MENU/PLAYER_STOREALTERNATEPLAYERSETTINGSENTRY.H"
#include "MENU/PLAYER_SELECTNEXTALTERNATEPLAYERSETTINGSENTRY.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_alternatePlayerSettingsScreen holds through Cache_FreeMemory, clears g_alternatePlayerSettingsScreen and returns zero. */



/* Calls MarkMenuEventHandled; when Menu_GetFocusedElementId reports 0x1C8, passes the word at offset 0x14 of the
   object g_alternatePlayerSettingsScreen points to to Player_StoreAlternatePlayerSettingsEntry, then passes -1 to Random_SetMenuChoiceResult if Menu_GetPreviousScreenOwner
   reports 0x16 for zero and 0xB otherwise, and calls Menu_ReturnToPreviousScreen. Returns zero. */





/* Calls MarkMenuEventHandled, then passes -1 to Random_SetMenuChoiceResult when Menu_GetPreviousScreenOwner reports 0x16 for zero
   and 0xB otherwise, then calls Menu_ReturnToPreviousScreen. Returns zero. */


void MarkMenuEventHandled(void);

                                  /* extern */
extern int XStdio_FormatBuffer(void *, const char *, ...);

                  /* extern */

                               /* extern */

                               /* extern */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern s32 g_playerSettingsSlotNumberTranslations[];
#else
#endif

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_alternatePlayerSettingsEventIds, an actor kind at g_alternatePlayerSettingsEventActorKinds and a handler at g_alternatePlayerSettingsEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*AlternatePlayerSettingsEventHandler)(void *, s32, s32, s32, s32);



extern AlternatePlayerSettingsEventHandler g_alternatePlayerSettingsEventHandlers;

s32 Player_FreeAlternatePlayerSettingsScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *));
#else
#line 109
    Cache_FreeMemory(g_alternatePlayerSettingsScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_alternatePlayerSettingsScreen, 0);
#else
#line 110
    g_alternatePlayerSettingsScreen = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_EmptyAlternateSettingsEntryHook(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Player_EmptyAlternateSettingsExitHook(void) {
    return 0;
}

s32 Player_ConfirmAlternatePlayerSettingsEntry(void) {
    MarkMenuEventHandled();
#if defined(VERSION_DE)
    if (Menu_GetFocusedElementId() == 452) {
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    if (Menu_GetFocusedElementId() == 456) {
#elif defined(VERSION_EU_X)
    if (Menu_GetFocusedElementId() == 460) {
#endif
#if __SIZEOF_POINTER__ > 4
        Player_StoreAlternatePlayerSettingsEntry(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item);
#else
#line 135
        Player_StoreAlternatePlayerSettingsEntry(g_alternatePlayerSettingsScreen->item);
#endif
        Random_SetMenuChoiceResult(Menu_GetPreviousScreenOwner(0) == 22 ? -1 : 11);
        Menu_ReturnToPreviousScreen();
    }
    return 0;
}

s32 Player_CancelAlternatePlayerSettingsEntry(void) {
    MarkMenuEventHandled();
    Random_SetMenuChoiceResult(Menu_GetPreviousScreenOwner(0) == 22 ? -1 : 11);
    Menu_ReturnToPreviousScreen();
    return 0;
}

s32 Player_SelectNextAlternatePlayerSettingsEntry(s32 unused0, s32 unused1, s32 unused2, s32 selectionPressed) {
    s32 selectedEntry;

    MarkMenuEventHandled();
    if (selectionPressed == 1) {
#if __SIZEOF_POINTER__ > 4
        Player_StoreAlternatePlayerSettingsEntry(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item);
#else
#line 154
        Player_StoreAlternatePlayerSettingsEntry(g_alternatePlayerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        selectedEntry = GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item + 1;
#else
#line 155
        selectedEntry = g_alternatePlayerSettingsScreen->item + 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item = selectedEntry;
#else
#line 156
        g_alternatePlayerSettingsScreen->item = selectedEntry;
#endif
        if (selectedEntry >= 4) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item = 0;
#else
#line 158
            g_alternatePlayerSettingsScreen->item = 0;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Player_SelectAlternatePlayerSettingsEntry(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item);
#else
#line 160
        Player_SelectAlternatePlayerSettingsEntry(g_alternatePlayerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item + 1);
#else
#line 161
        XStdio_FormatBuffer(g_alternatePlayerSettingsScreen->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), g_alternatePlayerSettingsScreen->item + 1);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->label, struct Label *)->text, (void *) (GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->text));
#else
#line 162
        g_alternatePlayerSettingsScreen->label->text = (void *) (g_alternatePlayerSettingsScreen->text);
#endif
#line 163
        return 0;
    }
    return 0;
}

s32 Player_SelectPreviousAlternatePlayerSettingsEntry(s32 unused0, s32 unused1, s32 unused2, s32 selectionPressed) {
    s32 selectedEntry;

    MarkMenuEventHandled();
    if (selectionPressed == 1) {
#if __SIZEOF_POINTER__ > 4
        Player_StoreAlternatePlayerSettingsEntry(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item);
#else
#line 173
        Player_StoreAlternatePlayerSettingsEntry(g_alternatePlayerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        selectedEntry = GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item - 1;
#else
#line 174
        selectedEntry = g_alternatePlayerSettingsScreen->item - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item = selectedEntry;
#else
#line 175
        g_alternatePlayerSettingsScreen->item = selectedEntry;
#endif
        if (selectedEntry < 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item = 3;
#else
#line 177
            g_alternatePlayerSettingsScreen->item = 3;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Player_SelectAlternatePlayerSettingsEntry(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item);
#else
#line 179
        Player_SelectAlternatePlayerSettingsEntry(g_alternatePlayerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->item + 1);
#else
#line 180
        XStdio_FormatBuffer(g_alternatePlayerSettingsScreen->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), g_alternatePlayerSettingsScreen->item + 1);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->label, struct Label *)->text, (void *) (GUEST_GET(g_alternatePlayerSettingsScreen, StyleNextState *)->text));
#else
#line 181
        g_alternatePlayerSettingsScreen->label->text = (void *) (g_alternatePlayerSettingsScreen->text);
#endif
#line 182
        return 0;
    }
    return 0;
}

s32 Player_DispatchAlternatePlayerSettingsEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_alternatePlayerSettingsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 192
    if (row->handler != 0) {
#endif
#line 193
        do {
            if (row->event == eventId) {
                actor = eventObject;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, MenuElementHandler)(eventObject, eventId, eventPayload, eventValue, eventExtra);
#else
#line 198
                    return row->handler(eventObject, eventId, eventPayload, eventValue, eventExtra);
#endif
#line 199
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 202
        } while (row->handler != 0);
#endif
#line 203
    }
    return 0;
}

#if defined(VERSION_EU_X)
unsigned int func_80437304_de_padding_12826C[1] = {
    0xAC6201C0,
};
#endif

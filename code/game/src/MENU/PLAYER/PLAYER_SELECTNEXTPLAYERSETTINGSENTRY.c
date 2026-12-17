#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENU_TEXT.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSettingsScreen;
#else
#line 9
#undef g_playerSettingsScreen
extern GUEST_PTR_FIELD(void *) g_playerSettingsScreen;
#define g_playerSettingsScreen STORAGE_VIEW(g_playerSettingsScreen, struct MenuStepState *)
#endif
#include "MENU/PLAYER_INITPLAYERSETTINGSSCREEN.H"
#include "MENU/PLAYER_SELECTNEXTPLAYERSETTINGSENTRY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Calls MarkMenuEventHandled, then sets the word at offset 0x20 of the object g_playerSettingsScreen points to to -1 and
   calls SmpSlider_SetTransitionMode on the object's first word with 2, returning zero. */




extern void MarkMenuEventHandled(void);

extern void SmpSlider_SetTransitionMode(void *, s32);


                                 /* extern */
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

/* Native resident constant storage; absolute access symbols retain their addresses. */
#if defined(VERSION_US)

#elif defined(VERSION_US_REV1)

#elif defined(VERSION_DE)

#endif

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_playerSettingsEventIds, an actor kind at g_playerSettingsEventActorKinds and a handler at g_playerSettingsEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*PlayerSettingsEventHandler)(void *, s32, s32, s32, s32);



extern PlayerSettingsEventHandler g_playerSettingsEventHandlers;

s32 Player_CancelPlayerSettingsEntry(void) {
    struct MenuStepState *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerSettingsScreen, struct MenuStepState *);
#else
#line 62
    state = g_playerSettingsScreen;
#endif
    state->value = -1;
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(state->menu, void *), 2);
#else
#line 64
    SmpSlider_SetTransitionMode(state->menu, 2);
#endif
#line 65
    return 0;
}

s32 Player_SelectNextPlayerSettingsEntry(s32 unused0, s32 unused1, s32 unused2, s32 buttonState) {
    s32 nextItem;

    MarkMenuEventHandled();
    if (buttonState == 1) {
#if __SIZEOF_POINTER__ > 4
        Player_StorePlayerSettingsEntry(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item);
#else
#line 73
        Player_StorePlayerSettingsEntry(g_playerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        nextItem = GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item + 1;
#else
#line 74
        nextItem = g_playerSettingsScreen->item + 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item = nextItem;
#else
#line 75
        g_playerSettingsScreen->item = nextItem;
#endif
        if (nextItem >= 4) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item = 0;
#else
#line 77
            g_playerSettingsScreen->item = 0;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Player_SelectPlayerSettingsEntry(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item);
#else
#line 79
        Player_SelectPlayerSettingsEntry(g_playerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item + 1);
#else
#line 80
        XStdio_FormatBuffer(g_playerSettingsScreen->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), g_playerSettingsScreen->item + 1);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->label, struct Label *)->text, (void *) (GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->text));
#else
#line 81
        g_playerSettingsScreen->label->text = (void *) (g_playerSettingsScreen->text);
#endif
#line 82
        SoundElement_PlayFlatSound(3713);
        return 0;
    }
    return 0;
}

s32 Player_SelectPreviousPlayerSettingsEntry(s32 unused0, s32 unused1, s32 unused2, s32 buttonState) {
    s32 previousItem;

    MarkMenuEventHandled();
    if (buttonState == 1) {
#if __SIZEOF_POINTER__ > 4
        Player_StorePlayerSettingsEntry(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item);
#else
#line 93
        Player_StorePlayerSettingsEntry(g_playerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        previousItem = GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item - 1;
#else
#line 94
        previousItem = g_playerSettingsScreen->item - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item = previousItem;
#else
#line 95
        g_playerSettingsScreen->item = previousItem;
#endif
        if (previousItem < 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item = 3;
#else
#line 97
            g_playerSettingsScreen->item = 3;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Player_SelectPlayerSettingsEntry(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item);
#else
#line 99
        Player_SelectPlayerSettingsEntry(g_playerSettingsScreen->item);
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->item + 1);
#else
#line 100
        XStdio_FormatBuffer(g_playerSettingsScreen->text, GUEST_PTR(RW_LOCALIZED_TEXT(g_playerSettingsSlotNumberFormat, g_playerSettingsSlotNumberTranslations, g_playerSettingsSlotNumberTranslations, g_languageIndex), void *), g_playerSettingsScreen->item + 1);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->label, struct Label *)->text, (void *) (GUEST_GET(g_playerSettingsScreen, struct MenuStepState *)->text));
#else
#line 101
        g_playerSettingsScreen->label->text = (void *) (g_playerSettingsScreen->text);
#endif
#line 102
        SoundElement_PlayFlatSound(3713);
        return 0;
    }
    return 0;
}

s32 Player_DispatchPlayerSettingsEvent(void *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_playerSettingsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 113
    if (row->handler != 0) {
#endif
#line 114
        do {
            if (row->event == eventId) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, eventId, eventCode, eventValue, repeatCount);
#else
#line 119
                    return row->handler(eventTarget, eventId, eventCode, eventValue, repeatCount);
#endif
#line 120
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 123
        } while (row->handler != 0);
#endif
#line 124
    }
    return 0;
}

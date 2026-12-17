#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

#if !(defined(VERSION_DE) || defined(VERSION_EU_X))
/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_scrollingChoiceEventIds, an actor kind at g_scrollingChoiceEventKinds and a handler at g_scrollingChoiceEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */







struct MenuActorInputView;

s32 Menu_DispatchScrollingChoiceEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_scrollingChoiceEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 25
    if (row->handler != 0) {
#endif
#line 26
        do {
            if (row->event == eventId) {
                actor = eventObject;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventObject, eventId, eventPayload, eventValue, eventExtra);
#else
#line 31
                    return row->handler(eventObject, eventId, eventPayload, eventValue, eventExtra);
#endif
#line 32
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 35
        } while (row->handler != 0);
#endif
#line 36
    }
    return 0;
}
#endif

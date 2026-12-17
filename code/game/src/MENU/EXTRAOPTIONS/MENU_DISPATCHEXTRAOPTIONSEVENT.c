#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "TYPES.H"
#include "MENU/MENU_DISPATCHEXTRAOPTIONSEVENT.H"

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_extraOptionsEventCodes, an actor kind at g_extraOptionsActorKinds and a handler at g_extraOptionsEventCallbacks: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */




s32 Menu_DispatchExtraOptionsEvent(void *object, s32 event, s32 eventData, s32 eventValue, s32 eventContext) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_extraOptionsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 20
    if (row->handler != 0) {
#endif
#line 21
        do {
            if (row->event == event) {
                actor_kind = ((struct MenuActorInputView *) ((char *) object))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(object, event, eventData, eventValue, eventContext);
#else
#line 25
                    return row->handler(object, event, eventData, eventValue, eventContext);
#endif
#line 26
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 29
        } while (row->handler != 0);
#endif
#line 30
    }
    return 0;
}

#if defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
unsigned short func_80421AE8_de_padding_111FE8[4] = {
    0xA050, 0x0010, 0x0240, 0x2021,
};
#endif
#endif

#if defined(VERSION_DE)
unsigned int func_80421AE8_de_padding_187AE8[2] = {
    0x8C6303F0, 0x00402021,
};
#endif

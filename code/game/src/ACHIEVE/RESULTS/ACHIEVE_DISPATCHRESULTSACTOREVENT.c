#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "TYPES.H"
#include "ACHIEVE/ACHIEVE_DISPATCHRESULTSACTOREVENT.H"

/* Calls MarkMenuEventHandled with the arguments it was given and returns zero. */
extern void MarkMenuEventHandled(void);

s32 Achieve_AcknowledgeResultsEvent(void) {
    MarkMenuEventHandled();
    return 0;
}

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_resultsActorEventIds, an actor kind at g_resultsActorEventKinds and a handler at g_resultsActorEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*ResultsActorEventHandler)(void *, s32, s32, s32, s32);


extern ResultsActorEventHandler g_resultsActorEventHandlers;




s32 Achieve_DispatchResultsActorEvent(ActorDefinitionHeader *actor, s32 event, s32 itemId, s32 value, s32 context) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_resultsActorEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 36
    if (row->handler != 0) {
#endif
#line 37
        do {
            if (row->event == event) {
                actor_kind = actor->character;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(actor, event, itemId, value, context);
#else
#line 41
                    return row->handler(actor, event, itemId, value, context);
#endif
#line 42
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 45
        } while (row->handler != 0);
#endif
#line 46
    }
    return 0;
}

#if defined(VERSION_US)
unsigned int s_nterText[1] = {
    0x6E746572,
};
#endif

#if defined(VERSION_DE)
unsigned int func_80438F0C_de_padding_19EF0C[1] = {
    0x0C106960,
};
#endif

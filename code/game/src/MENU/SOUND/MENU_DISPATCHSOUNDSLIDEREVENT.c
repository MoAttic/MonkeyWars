#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJECTRECAT28.H"
#include "TYPES.H"
#include "FRONTEND/MENU_DISPATCHSOUNDSLIDEREVENT.H"

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_soundSliderEventIds, an actor kind at g_soundSliderEventKinds and a handler at g_soundSliderEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */

typedef s32 (*SoundSliderEventHandler)(void *, s32, s32, s32, s32);


extern FieldRow g_soundSliderEventIds[];
extern FieldRow g_soundSliderEventKinds[];
extern SoundSliderEventHandler g_soundSliderEventHandlers;




s32 Menu_DispatchSoundSliderEvent(void *eventTarget, s32 event, s32 itemId, s32 value, s32 context) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_soundSliderEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 27
        do {
            if (row->event == event) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((ResidentEventHandler)(row->handler))(eventTarget, event, itemId, value, context);
#line 33
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
#line 37
    }
    return 0;
}

#if defined(VERSION_EU_X)
unsigned int func_8043A4DC_eu_x_padding_12A4DC[1] = {
    0x0C10EB0C,
};
#endif

#if defined(VERSION_DE)
unsigned int func_804394DC_de_padding_19F4DC[1] = {
    0x2624FFB8,
};
#endif

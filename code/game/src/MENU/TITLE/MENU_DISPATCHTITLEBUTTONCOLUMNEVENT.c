#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "TYPES.H"
#include "MENU/EXTERNS.H"
#include "COMMON/CHEATCODE.H"
#include "MENU/MENU_DISPATCHTITLEBUTTONCOLUMNEVENT.H"

/* 80406A88_17.CPP */
#if defined(VERSION_EU_X)
/* Dispatches event eventId through this file's resident event table g_titleButtonEventTable: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from Menu_DispatchOptionsTransitionEvent. */

s32 Menu_DispatchTitleButtonOffsetEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_titleButtonEventTable;

    if (row->handler != 0) {
        do {
            if (row->event == eventId) {
                actor_kind = ((struct MenuActorInputView *) ((char *) widget))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
                }
            }
            row++;
        } while (row->handler != 0);
    }
    return 0;
}
#endif

#if defined(VERSION_EU_X)
unsigned int func_804389A8_eu_x_padding_1289A8[2] = {
    0xACA20188, 0x8FBF0020,
};
#endif

/* 80408AC4_36.CPP */
#if defined(VERSION_DE)
/* Dispatches event eventId through this file's resident event table g_titleButtonColumnEventTable: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

s32 Menu_DispatchTitleButtonColumnEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    const ResidentEventHandlerEntry *row = g_titleButtonColumnEventTable;

    if (row->handler != 0) {
        do {
            if (row->event == eventId) {
                s32 actor_kind = ((MenuActorInputView *)widget)->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
                }
            }
            row++;
        } while (row->handler != 0);
    }
    return 0;
}

unsigned char g_MenuDispatchtitlebuttoncolumneventTrailingBytes[8] = { 0x24, 0x05, 0x00, 0x67, 0x00, 0x00, 0x30, 0x21 };
#endif

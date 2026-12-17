#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "MENU/MENU_DISPATCHGERMANMATCHMENUEVENT.H"

#if defined(VERSION_DE)
/* Dispatches event eventId through this file's resident event table g_germanMatchMenuEventTable: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

s32 Menu_DispatchGermanMatchMenuEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    const ResidentEventHandlerEntry *row = g_germanMatchMenuEventTable;

    if (row->handler != 0) {
        do {
            if (row->event == eventId) {
                s32 actor_kind = ((MenuActorInputView *)eventObject)->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return row->handler(eventObject, eventId, eventPayload, eventValue, eventExtra);
                }
            }
            row++;
        } while (row->handler != 0);
    }
    return 0;
}

unsigned char g_MatchTrailingBytes[8] = { 0x24, 0x04, 0x00, 0x14, 0x24, 0x04, 0xFF, 0xFF };
#endif

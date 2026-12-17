#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "MENU/SELECTION_DISPATCHCHARACTERSELECTIONEVENT.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Handles a packed message whose high half is type 3 with no extra argument: when the entry named by
   its low half in the 0x4C8-byte table g_characterSelectionMenu is active and has a target, runs Menu_CyclePlayerCharacterVariant on it
   and plays sound 0xE7C; always returns 0. */




extern void Menu_CyclePlayerCharacterVariant(int);


/* Advances a player panel from its ready state and starts its selection. */





void MarkMenuEventHandled(void);

                           /* extern */
void SmpOverlay_SetSlotValue(void *, s32, s32);

         /* extern */
void Preview_SetPreviewTransformUpdate(void *, s32);

                    /* extern */
void Menu_RefreshPlayerCharacterVariants(s32);

/* Applies the chosen character when the active player panel is ready. */

void MarkMenuEventHandled(void);

                                  /* extern */
s32 Widget_ListHasFlag100(void *);

                             /* extern */
void *SmpOverlay_GetSlotValue(void *, s32);

                        /* extern */
short SmpOverlay_GetSlotNodeId(void *, s32);

                        /* extern */
void Menu_ApplySlotValueGfx(s32, s32);

                          /* extern */


#if defined(VERSION_DE)
enum { SPECIAL_CHAR = 127 };
#elif defined(VERSION_EU_X)
enum { SPECIAL_CHAR = 133 };
#else
enum { SPECIAL_CHAR = 129 };
#endif

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_characterSelectionEventIds, an actor kind at g_characterSelectionEventActorKinds and a handler at g_characterSelectionEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */



extern s32 g_characterSelectionEventIds;

extern s32 g_characterSelectionEventActorKinds;

extern WidgetEventHandler g_characterSelectionEventHandlers;

int Selection_HandleCharacterVariantCycle(int unused0, int unused1, unsigned int message, int extra) {
    int index = message & 0xFFFF;
    CharacterVariantSelectionEntry *e;

    if ((message >> 16) == 3 && extra == 0) {
#if __SIZEOF_POINTER__ > 4
        e = &((CharacterVariantSelectionEntry *)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *))[index];
#else
#line 81
        e = &((CharacterVariantSelectionEntry *)g_characterSelectionMenu)[index];
#endif
        if (e->active == 1 && e->target != -1) {
            Menu_CyclePlayerCharacterVariant(index);
            SoundElement_PlayFlatSound(3708);
        }
    }
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Selection_ReturnCharacterEventZeroA(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Selection_ReturnCharacterEventZeroB(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Selection_ReturnCharacterEventZeroC(void) {
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Selection_ReturnCharacterEventZeroD(void) {
    return 0;
}




/* extern */

s32 Selection_CancelCharacterConfirmation(s32 unused0, s32 unused1, s32 entryId) {
    s32 confirmationState;
    s32 entryIndex;
    s32 entryOffset;
    StateMenuCancelCharacterConfirmation *selectionEntry;

    MarkMenuEventHandled();
    entryIndex = entryId & 0xFFFF;
    entryOffset = entryIndex * 1224;
#if __SIZEOF_POINTER__ > 4
    selectionEntry = (StateMenuCancelCharacterConfirmation *)&((PanelRecord *)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *))[entryIndex];
#else
#line 128
    selectionEntry = (StateMenuCancelCharacterConfirmation *)&((PanelRecord *)g_characterSelectionMenu)[entryIndex];
#endif
    confirmationState = selectionEntry->confirmationState;
    switch (confirmationState) {
    case 1:
#if !RAGE_NATIVE_SETTINGS
#line 132
        if (g_gameSettings.controllerMode != 1) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 5;
#else
#line 133
            g_characterSelectionMenu->phase = 5;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 134
            g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = 3;
#else
#line 135
            g_characterSelectionMenu->result = 3;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 136
        }
#endif
        break;
    case 3:
        selectionEntry->confirmationState = 1;
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_SetSlotValue(GUEST_PTR(((s32)GUEST_GET_WORD(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay)), void *), entryIndex, 0);
#else
#line 140
        SmpOverlay_SetSlotValue(g_characterSelectionMenu->slotOverlay, entryIndex, 0);
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
        Preview_SetPreviewTransformUpdate(&(GUEST_PTR((entryOffset + GUEST_WORD(s32, GUEST_GET(g_characterSelectionMenu, SelectionScreenState *))), PanelRecord *))->target, 1);
#else
#line 141
        Preview_SetPreviewTransformUpdate(&((PanelRecord *)(entryOffset + (s32)g_characterSelectionMenu))->target, 1);
#endif
#line 142
        Menu_RefreshPlayerCharacterVariants(entryIndex);
        break;
    }
    return 0;
}

s32 Selection_ReadSelectionSlot(s32 unusedFirst, s32 unusedSecond, s32 packedPlayer) {
    s32 entryIndex;
    s32 choice;
    s32 unusedValue;
    CharacterSelectionRoot *characterSelectionRoot;

    entryIndex = packedPlayer & 0xFFFF;
#if __SIZEOF_POINTER__ > 4
    choice = SmpOverlay_GetSlotNodeId(GUEST_PTR(((s32)GUEST_GET_WORD(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay)), void *), entryIndex);
#else
#line 155
    choice = SmpOverlay_GetSlotNodeId(g_characterSelectionMenu->slotOverlay, entryIndex);
#endif
#line 156
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    characterSelectionRoot = (CharacterSelectionRoot *)((char *)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *) + (entryIndex * sizeof(SelectionScreenPlayer)));
#else
#line 157
    characterSelectionRoot = (CharacterSelectionRoot *)((char *)g_characterSelectionMenu + (entryIndex * sizeof(SelectionScreenPlayer)));
#endif
    if (characterSelectionRoot->phase == 1) {
        if (choice == SPECIAL_CHAR) Menu_ApplySlotValueGfx(entryIndex,characterSelectionRoot->choice);
#if __SIZEOF_POINTER__ > 4
        else if (Widget_ListHasFlag100(SmpOverlay_GetSlotValue(GUEST_PTR(((s32)GUEST_GET_WORD(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay)), void *),entryIndex)) == 0) Menu_ApplySlotValueGfx(entryIndex,choice);
#else
#line 160
        else if (Widget_ListHasFlag100(SmpOverlay_GetSlotValue(g_characterSelectionMenu->slotOverlay,entryIndex)) == 0) Menu_ApplySlotValueGfx(entryIndex,choice);
#endif
#line 161
    }
    return 0;
}

s32 Selection_DispatchCharacterSelectionEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_characterSelectionEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 169
    if (row->handler != 0) {
#endif
#line 170
        do {
            if (row->event == eventId) {
                actor_kind = ((struct MenuActorInputView *) ((char *) widget))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 174
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 175
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 178
        } while (row->handler != 0);
#endif
#line 179
    }
    return 0;
}

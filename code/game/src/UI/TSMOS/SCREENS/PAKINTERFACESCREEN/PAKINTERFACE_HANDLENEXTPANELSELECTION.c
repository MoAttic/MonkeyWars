#include <stddef.h>
#include "COMMON/SCREEN.H"
#include "include_asm.h"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "FRONTEND/PAKINTERFACE_BEGINSCREENEXIT.H"
#include "FRONTEND/PAKINTERFACE_COUNTACTIVEPLAYERPANELS.H"

/* 8042E080_27.CPP */
/* Cancels player playerEntryId's pickup when the state at 0x58 of its 2920-byte record is 12 and selectionPressed asks:
   sets the word at 0xBA0 to 2, clears 0xBA4, drops one from the count at 0xB9C, stamps 0x41 on
   that count's two-byte slot at 0xB8C when the slot is free, silences the sound handle taken from
   the player's entry of the slot array at 4 of the block, and reports the cancel through
   SoundElement_PlayFlatSound. Records 13 and above are left alone; the function always returns zero. */

extern void *SmpOverlay_GetSlotValue(void *root, s32 player);

s32 PAKInterface_MoveNameCursorBackward(s32 unused0, s32 unused1, s32 playerEntryId, s32 selectionPressed) {
    struct ResourceSmpFlickerCreateFlickerWidget *sound;
    struct PakMenuController *menu = g_pakProfileScreenState;
    s32 index = playerEntryId & 0xFFFF;
    PakProfilePanelState *panel;
    if (index >= 4) return 0;
    panel = &menu->players[index];
    if (panel->state == 12 && selectionPressed == 1) {
        sound = SmpOverlay_GetSlotValue(menu->root, index);
        panel->namePhase = 2;
        panel->nameTimer = 0;
        if (panel->nameCursor > 0) --panel->nameCursor;
        if (!panel->name[panel->nameCursor].available)
            panel->name[panel->nameCursor].available = 'A';
        sound->value = 0xFF;
        SoundElement_PlayFlatSound(3700);
    }
    return 0;
}

/* Handles Controller Pak menu confirmations for the active channel, clearing its status on a confirmed state-12 prompt and returning focus to an enabled widget in the list states. */
s32 Smos_GetControlRepeatLimit(void);                                /* extern */
s32 Widget_ListHasFlag100(void *);                          /* extern */
void SmpOverlay_ShowSlotNode(void *, s32, void *);                  /* extern */
void PAKInterface_RelabelSlotRows(s32);                               /* extern */
void PAKInterface_UpdatePlayerControlRows(s32);                               /* extern */
void PAKInterface_ScrollNoteList(s32, s32);                            /* extern */
void PAKInterface_DecrementNameCharacter(s32);                               /* extern */

s32 PAKInterface_HandleNextPanelSelection(s32 unusedWidget, s32 unusedEventId, s32 playerEntryId, s32 selectionPressed, s32 fifth) {
    s32 repeatMagnitude;
    s32 player;
    s32 playerState;
    MenuWidget *nextCharacterWidget;
    MenuWidget *nextChoiceWidget;
    MenuWidget *nextOptionWidget;

    player = playerEntryId & 0xFFFF;
    playerState = ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].state;
    switch (playerState) {
    case 12:
        repeatMagnitude = XMath_AbsoluteInteger(fifth);
        if (repeatMagnitude < Smos_GetControlRepeatLimit()) {
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].nameTimer = 0;
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].namePhase = 2;
        }
        if (selectionPressed == 1) {
            MarkMenuEventHandled();
            PAKInterface_DecrementNameCharacter(player);
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].namePhase = 0;
            SoundElement_PlayFlatSound(3713);
            return 0;
        }
        return 0;
    case 4:
        if (selectionPressed == 1) {
            MarkMenuEventHandled();
            PAKInterface_ScrollNoteList(player, 1);
            ((struct PakMenuController *)(g_pakProfileScreenState))->selected[player] = 0;
            SoundElement_PlayFlatSound(3700);
            return 0;
        }
        return 0;
    case 13:
        if ((((struct PakMenuController *)(g_pakProfileScreenState))->players[player].sub == 6) && (selectionPressed == 1)) {
            MarkMenuEventHandled();
            nextCharacterWidget = ((MenuWidget *)(((MenuWidget *)SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player))->next));
#line 108
loop_11:
            if (Widget_ListHasFlag100(nextCharacterWidget) != 0) {
                nextCharacterWidget = ((MenuWidget *)(nextCharacterWidget->next));
#line 111
                goto loop_11;
            }
            SmpOverlay_ShowSlotNode(((void *)((((struct PakMenuController *)(g_pakProfileScreenState))->root))), player, nextCharacterWidget);
            SoundElement_PlayFlatSound(3700);
            return 0;
        }
        return 0;
    case 22:
        if (selectionPressed == 1) {
            nextChoiceWidget = ((MenuWidget *)(((MenuWidget *)SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player))->next));
#line 121
loop_16:
            if (Widget_ListHasFlag100(nextChoiceWidget) != 0) {
                nextChoiceWidget = ((MenuWidget *)(nextChoiceWidget->next));
#line 124
                goto loop_16;
            }
            SmpOverlay_ShowSlotNode(((void *)((((struct PakMenuController *)(g_pakProfileScreenState))->root))), player, nextChoiceWidget);
            PAKInterface_RelabelSlotRows(player);
        }
        goto block_24;
    case 27:
        if (selectionPressed == 1) {
            nextOptionWidget = ((MenuWidget *)(((MenuWidget *)SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player))->next));
#line 133
loop_21:
            if (Widget_ListHasFlag100(nextOptionWidget) != 0) {
                nextOptionWidget = ((MenuWidget *)(nextOptionWidget->next));
#line 136
                goto loop_21;
            }
            SmpOverlay_ShowSlotNode(((void *)((((struct PakMenuController *)(g_pakProfileScreenState))->root))), player, nextOptionWidget);
            PAKInterface_UpdatePlayerControlRows(player);
        }
block_24:
        MarkMenuEventHandled();
        break;
    }
    return 0;
}

/* Handles Controller Pak menu confirmations and returns focus to an enabled widget for the active channel. */
extern void PAKInterface_IncrementNameCharacter(s32);
s32 PAKInterface_HandlePakMenuConfirm(s32 unused0, s32 unused1, s32 packedPlayerEvent, s32 pressState, s32 fifth) {
    WidgetReferenceNodeView *node;
    s32 player;

    player = packedPlayerEvent & 0xFFFF;
    switch (((struct PakMenuController *)(g_pakProfileScreenState))->players[player].state) {
    case 12:
        if (XMath_AbsoluteInteger(fifth) < Smos_GetControlRepeatLimit()) {
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].nameTimer = 0;
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].namePhase = 2;
        }
        if (pressState == 1) {
            MarkMenuEventHandled();
            ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].namePhase = pressState;
            PAKInterface_IncrementNameCharacter(player);
            SoundElement_PlayFlatSound(3713);
        }
        return 0;
    case 4:
        if (pressState == 1) {
            MarkMenuEventHandled();
            PAKInterface_ScrollNoteList(player, 0);
            ((struct PakMenuController *)(g_pakProfileScreenState))->selected[player] = 0;
            SoundElement_PlayFlatSound(3700);
        }
        return 0;
    case 13:
        if (((struct PakMenuController *)(g_pakProfileScreenState))->players[player].sub == 6 && pressState == 1) {
            MarkMenuEventHandled();
            node = SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player);
            node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 181
            while (Widget_ListHasFlag100(node) != 0) {
                node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 183
            }
            SmpOverlay_ShowSlotNode(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player, node);
            SoundElement_PlayFlatSound(3700);
        }
        return 0;
    case 22:
        if (pressState == 1) {
            node = SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player);
            node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 192
            while (Widget_ListHasFlag100(node) != 0) {
                node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 194
            }
            SmpOverlay_ShowSlotNode(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player, node);
            PAKInterface_RelabelSlotRows(player);
        }
        MarkMenuEventHandled();
        break;
    case 27:
        if (pressState == 1) {
            node = SmpOverlay_GetSlotValue(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player);
            node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 204
            while (Widget_ListHasFlag100(node) != 0) {
                node = ((WidgetReferenceNodeView *)(node->ref2C));
#line 206
            }
            SmpOverlay_ShowSlotNode(((void *)(((struct PakMenuController *)(g_pakProfileScreenState))->root)), player, node);
            PAKInterface_UpdatePlayerControlRows(player);
        }
        MarkMenuEventHandled();
        break;
    }
    return 0;
}

/* 8042E080_28.CPP */
/* Handles a cancel event for the player the low half of the third argument names: calls
   MarkMenuEventHandled and, when the block g_pakProfileScreenState points to is in phase 7 at 0x54, returns to screen 3
   through PAKInterface_BeginScreenExit; otherwise by the player's state at the start of its 2920-byte record at
   0x58: in state 0 it leaves for screen 0x1B unless PAKInterface_CountActivePlayerPanels reports something pending, in
   state 0xC it blanks the character at the cursor of the name at 0xB34 of the record, and in
   states 0x16 and 0x1B it closes the keyboard through PAKInterface_RelabelSlotRows_FrontendResetlinkedlocalprofile or PAKInterface_UpdatePlayerControlRows_PakinterfaceHandlenextpanelselection with -1,
   returns the player to state 0xD and redraws through PAKInterface_RefreshPlayerPanel_PakinterfaceActivateplayerpanelaction. Returns zero. Written from
   the assembly with the player index as an unsigned short parameter. */

extern void PAKInterface_RefreshPlayerPanel(s32);

s32 PAKInterface_HandlePlayerPanelBack(void *unused0, void *unused1, u16 player) {
    MarkMenuEventHandled();
    if (((struct PakMenuController *)(g_pakProfileScreenState))->phase == 7) {
        PAKInterface_BeginScreenExit(3);
        return 0;
    }
    switch (((struct PakMenuController *)(g_pakProfileScreenState))->players[player].state) {
    case 0:
        if (PAKInterface_CountActivePlayerPanels() > 0) {
            return 0;
        }
        MarkMenuEventHandled();
        PAKInterface_BeginScreenExit(27);
        return 0;
    case 12:
        MarkMenuEventHandled();
        ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].name[((struct PakMenuController *)(g_pakProfileScreenState))->players[player].nameCursor].available = ' ';
        break;
    case 22:
        MarkMenuEventHandled();
        PAKInterface_RelabelSlotRows(-1);
        ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].state = 13;
        PAKInterface_RefreshPlayerPanel(player);
        break;
    case 27:
        MarkMenuEventHandled();
        PAKInterface_UpdatePlayerControlRows(-1);
        ((struct PakMenuController *)(g_pakProfileScreenState))->players[player].state = 13;
        PAKInterface_RefreshPlayerPanel(player);
        break;
    default:
        return 0;
    }
    return 0;
}

/* Physical keyboard typing on the name entry, player state 12 (shim/name_entry.h). Each key edits the name record
   the gamepad picker edits, and moves the cursor through the picker's own steps, so the keyboard and the picker work on
   one buffer at once with no mode switch. Enter confirms through the panel's own action and Escape answers the
   create-profile prompt No. */
#include "ui/name_entry.h"

/* The name slots PAKInterface_RefreshPlayerPanel lays out for state 12, and the cap PAKInterface_MoveNameCursorForward
   puts on the cursor. */
#define PAKINTERFACE_NAME_SLOTS 7
/* The sound the picker plays when it changes the letter under the cursor. */
#define PAKINTERFACE_NAME_LETTER_SOUND 3713

extern s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode);
extern s32 PAKInterface_ActivatePlayerPanelAction(s32 unused0, s32 unused1, s32 playerEntryId);

static struct PakMenuController *PAKInterface_NameScreen(void) {
    return ((struct PakMenuController *)(g_pakProfileScreenState));
}

/* A slot the name ends at: empty or a space. The confirm drops these from the end of the name. */
static s32 PAKInterface_IsNameSlotBlank(u8 c) {
    return c == 0 || c == ' ';
}

/* A typed character lands under the cursor and the cursor steps on as the picker's right step does. A slot the cursor
   reaches for the first time holds a space, not the picker's 'A', so the name ends where the typing stops. In the last
   slot the cursor stays. */
static void PAKInterface_TypeNameCharacter(s32 player, u8 c) {
    PakProfilePanelState *panel = &PAKInterface_NameScreen()->players[player];
    s32 cursor = panel->nameCursor;
    s32 fresh;

    panel->name[cursor].available = c;
    if (cursor + 1 < PAKINTERFACE_NAME_SLOTS) {
        fresh = panel->name[cursor + 1].available == 0;
        PAKInterface_MoveNameCursorForward(0, 0, player, 1);
        if (fresh) {
            panel->name[cursor + 1].available = ' ';
        }
        return;
    }
    panel->nameTimer = 0;
    panel->namePhase = 2;
    SoundElement_PlayFlatSound(PAKINTERFACE_NAME_LETTER_SOUND);
}

/* Backspace drops the character before the cursor and pulls the rest of the name back one slot, then the cursor steps
   back as the picker's left step does. A character typed into the last slot sits under the cursor, so it is the one
   dropped. At the first slot there is nothing before the cursor. */
static void PAKInterface_EraseNameCharacter(s32 player) {
    PakProfilePanelState *panel = &PAKInterface_NameScreen()->players[player];
    s32 cursor = panel->nameCursor;
    s32 i;

    if (cursor == PAKINTERFACE_NAME_SLOTS - 1 && !PAKInterface_IsNameSlotBlank(panel->name[cursor].available)) {
        panel->name[cursor].available = ' ';
        panel->nameTimer = 0;
        panel->namePhase = 2;
        SoundElement_PlayFlatSound(PAKINTERFACE_NAME_LETTER_SOUND);
        return;
    }
    if (cursor == 0) {
        return;
    }
    for (i = cursor - 1; i < PAKINTERFACE_NAME_SLOTS - 1; i++) {
        panel->name[i].available = panel->name[i + 1].available;
    }
    panel->name[PAKINTERFACE_NAME_SLOTS - 1].available = 0;
    PAKInterface_MoveNameCursorBackward(0, 0, player, 1);
}

/* Escape leaves the name entry the way No on the create-profile prompt that opened it does (states 15 and 23 of
   PAKInterface_ActivatePlayerPanelAction): in the boot profile phase 7 to the save warning, which returns to that
   prompt, else to the idle panel. */
static void PAKInterface_CancelNameEntry(s32 player) {
    struct PakMenuController *screen = PAKInterface_NameScreen();

    if (screen->phase == 7) {
        screen->players[player].state = 26;
        screen->players[player].next = 23;
    } else {
        screen->players[player].state = 14;
    }
    PAKInterface_RefreshPlayerPanel(player);
}

/* Applies one typed key to a panel in state 12. */
static void PAKInterface_TypeNameKey(s32 player, const NameKey *key) {
    switch (key->kind) {
    case NAME_KEY_CHAR:
        PAKInterface_TypeNameCharacter(player, (u8)key->ch);
        break;
    case UI_NAME_KEY_BACKSPACE:
        PAKInterface_EraseNameCharacter(player);
        break;
    case NAME_KEY_CONFIRM:
        PAKInterface_ActivatePlayerPanelAction(0, 0, player);
        break;
    case UI_NAME_KEY_CANCEL:
        PAKInterface_CancelNameEntry(player);
        break;
    }
}

/* The screen's frame: each panel in state 12 takes the keys typed for it, in order, until one of them leaves the entry.
   Then publish the exact bitmask of panels still in state 12 so leaving state 12 invalidates any trailing queued keys
   and repeated window input ticks between game frames keep the active entry intact. */
void PAKInterface_TypeNameKeys(void) {
    const s32 players = (s32)(sizeof PAKInterface_NameScreen()->players / sizeof PAKInterface_NameScreen()->players[0]);
    NameKey key;
    unsigned active = 0;
    s32 player;

    for (player = 0; player < players; player++) {
        while (PAKInterface_NameScreen()->players[player].state == 12 && name_entry_take(player, &key)) {
            PAKInterface_TypeNameKey(player, &key);
        }
        if (PAKInterface_NameScreen()->players[player].state == 12) {
            active |= 1u << player;
        }
    }
    name_entry_set_active(active);
}

void PAKInterface_ClearNameEntry(void) {
    name_entry_set_active(0);
}

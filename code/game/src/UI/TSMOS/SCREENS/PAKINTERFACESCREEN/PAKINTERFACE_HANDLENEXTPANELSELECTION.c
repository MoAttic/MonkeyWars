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
    struct PakPanelSelectionView *row;
    char *base;
    u8 *mark;
    s32 index;
    s32 offset;
    s32 state;
    s32 count;

    index = playerEntryId & 0xFFFF;
    offset = index * 2920;
#if __SIZEOF_POINTER__ > 4
    state = ((struct PakPanelSelectionView *)(offset + (char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)))->state;
#else
#line 33
    state = ((struct PakPanelSelectionView *)(offset + (char *)g_pakProfileScreenState))->state;
#endif
    if (state == 13) {
        return 0;
    }
    if (state >= 14) {
        return 0;
    }
    if (state == 12 && selectionPressed == 1) {
#if __SIZEOF_POINTER__ > 4
        sound = SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), index);
#else
#line 41
        sound = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), index);
#endif
#if __SIZEOF_POINTER__ > 4
        row = (struct PakPanelSelectionView *)(index * sizeof(PakProfilePanelState) + (char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *));
#else
#line 42
        row = (struct PakPanelSelectionView *)(index * sizeof(PakProfilePanelState) + (char *)g_pakProfileScreenState);
#endif
        row->phase = 2;
        count = row->count;
        row->timer = 0;
        if (count > 0) {
            row->count = count - 1;
        }
#if __SIZEOF_POINTER__ > 4
        base = (char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
#else
#line 49
        base = (char *)g_pakProfileScreenState;
#endif
        mark = (u8 *)(base + ((((struct PakPanelSelectionView *)(offset + base))->count * 2) +
                              index * sizeof(PakProfilePanelState)) + (((char *)&((struct PakMenuController *)0)->players - (char *)0) + ((char *)&((PakProfilePanelState *)0)->name - (char *)0)));
        if (*mark == 0) {
            *mark = 65;
        }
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
#if __SIZEOF_POINTER__ > 4
    playerState = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state;
#else
#line 79
    playerState = g_pakProfileScreenState->players[player].state;
#endif
    switch (playerState) {
    case 12:
        repeatMagnitude = XMath_AbsoluteInteger(fifth);
        if (repeatMagnitude < Smos_GetControlRepeatLimit()) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameTimer = 0;
#else
#line 84
            g_pakProfileScreenState->players[player].nameTimer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].namePhase = 2;
#else
#line 85
            g_pakProfileScreenState->players[player].namePhase = 2;
#endif
        }
        if (selectionPressed == 1) {
            MarkMenuEventHandled();
            PAKInterface_DecrementNameCharacter(player);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].namePhase = 0;
#else
#line 90
            g_pakProfileScreenState->players[player].namePhase = 0;
#endif
            SoundElement_PlayFlatSound(3713);
            return 0;
        }
        return 0;
    case 4:
        if (selectionPressed == 1) {
            MarkMenuEventHandled();
            PAKInterface_ScrollNoteList(player, 1);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->selected[player] = 0;
#else
#line 99
            g_pakProfileScreenState->selected[player] = 0;
#endif
            SoundElement_PlayFlatSound(3700);
            return 0;
        }
        return 0;
    case 13:
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].sub == 6) && (selectionPressed == 1)) {
#else
#line 105
        if ((g_pakProfileScreenState->players[player].sub == 6) && (selectionPressed == 1)) {
#endif
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            nextCharacterWidget = GUEST_GET(((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player))->next, MenuWidget *);
#else
#line 107
            nextCharacterWidget = ((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player))->next;
#endif
#line 108
loop_11:
            if (Widget_ListHasFlag100(nextCharacterWidget) != 0) {
#if __SIZEOF_POINTER__ > 4
                nextCharacterWidget = GUEST_GET(nextCharacterWidget->next, MenuWidget *);
#else
#line 110
                nextCharacterWidget = nextCharacterWidget->next;
#endif
#line 111
                goto loop_11;
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root), void *), player, nextCharacterWidget);
#else
#line 113
            SmpOverlay_ShowSlotNode(GUEST_PTR((g_pakProfileScreenState->root), void *), player, nextCharacterWidget);
#endif
            SoundElement_PlayFlatSound(3700);
            return 0;
        }
        return 0;
    case 22:
        if (selectionPressed == 1) {
#if __SIZEOF_POINTER__ > 4
            nextChoiceWidget = GUEST_GET(((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player))->next, MenuWidget *);
#else
#line 120
            nextChoiceWidget = ((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player))->next;
#endif
#line 121
loop_16:
            if (Widget_ListHasFlag100(nextChoiceWidget) != 0) {
#if __SIZEOF_POINTER__ > 4
                nextChoiceWidget = GUEST_GET(nextChoiceWidget->next, MenuWidget *);
#else
#line 123
                nextChoiceWidget = nextChoiceWidget->next;
#endif
#line 124
                goto loop_16;
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root), void *), player, nextChoiceWidget);
#else
#line 126
            SmpOverlay_ShowSlotNode(GUEST_PTR((g_pakProfileScreenState->root), void *), player, nextChoiceWidget);
#endif
            PAKInterface_RelabelSlotRows(player);
        }
        goto block_24;
    case 27:
        if (selectionPressed == 1) {
#if __SIZEOF_POINTER__ > 4
            nextOptionWidget = GUEST_GET(((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player))->next, MenuWidget *);
#else
#line 132
            nextOptionWidget = ((MenuWidget *)SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player))->next;
#endif
#line 133
loop_21:
            if (Widget_ListHasFlag100(nextOptionWidget) != 0) {
#if __SIZEOF_POINTER__ > 4
                nextOptionWidget = GUEST_GET(nextOptionWidget->next, MenuWidget *);
#else
#line 135
                nextOptionWidget = nextOptionWidget->next;
#endif
#line 136
                goto loop_21;
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root), void *), player, nextOptionWidget);
#else
#line 138
            SmpOverlay_ShowSlotNode(GUEST_PTR((g_pakProfileScreenState->root), void *), player, nextOptionWidget);
#endif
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
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state) {
#else
#line 155
    switch (g_pakProfileScreenState->players[player].state) {
#endif
    case 12:
        if (XMath_AbsoluteInteger(fifth) < Smos_GetControlRepeatLimit()) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameTimer = 0;
#else
#line 158
            g_pakProfileScreenState->players[player].nameTimer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].namePhase = 2;
#else
#line 159
            g_pakProfileScreenState->players[player].namePhase = 2;
#endif
        }
        if (pressState == 1) {
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].namePhase = pressState;
#else
#line 163
            g_pakProfileScreenState->players[player].namePhase = pressState;
#endif
            PAKInterface_IncrementNameCharacter(player);
            SoundElement_PlayFlatSound(3713);
        }
        return 0;
    case 4:
        if (pressState == 1) {
            MarkMenuEventHandled();
            PAKInterface_ScrollNoteList(player, 0);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->selected[player] = 0;
#else
#line 172
            g_pakProfileScreenState->selected[player] = 0;
#endif
            SoundElement_PlayFlatSound(3700);
        }
        return 0;
    case 13:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].sub == 6 && pressState == 1) {
#else
#line 177
        if (g_pakProfileScreenState->players[player].sub == 6 && pressState == 1) {
#endif
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            node = SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player);
#else
#line 179
            node = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player);
#endif
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 180
            node = node->ref2C;
#endif
#line 181
            while (Widget_ListHasFlag100(node) != 0) {
#if __SIZEOF_POINTER__ > 4
                node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 182
                node = node->ref2C;
#endif
#line 183
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player, node);
#else
#line 184
            SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), player, node);
#endif
            SoundElement_PlayFlatSound(3700);
        }
        return 0;
    case 22:
        if (pressState == 1) {
#if __SIZEOF_POINTER__ > 4
            node = SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player);
#else
#line 190
            node = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player);
#endif
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 191
            node = node->ref2C;
#endif
#line 192
            while (Widget_ListHasFlag100(node) != 0) {
#if __SIZEOF_POINTER__ > 4
                node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 193
                node = node->ref2C;
#endif
#line 194
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player, node);
#else
#line 195
            SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), player, node);
#endif
            PAKInterface_RelabelSlotRows(player);
        }
        MarkMenuEventHandled();
        break;
    case 27:
        if (pressState == 1) {
#if __SIZEOF_POINTER__ > 4
            node = SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player);
#else
#line 202
            node = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player);
#endif
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 203
            node = node->ref2C;
#endif
#line 204
            while (Widget_ListHasFlag100(node) != 0) {
#if __SIZEOF_POINTER__ > 4
                node = GUEST_GET(node->ref2C, WidgetReferenceNodeView *);
#else
#line 205
                node = node->ref2C;
#endif
#line 206
            }
#if __SIZEOF_POINTER__ > 4
            SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), player, node);
#else
#line 207
            SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), player, node);
#endif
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
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 7) {
#else
#line 230
    if (g_pakProfileScreenState->phase == 7) {
#endif
        PAKInterface_BeginScreenExit(3);
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state) {
#else
#line 234
    switch (g_pakProfileScreenState->players[player].state) {
#endif
    case 0:
        if (PAKInterface_CountActivePlayerPanels() > 0) {
            return 0;
        }
        MarkMenuEventHandled();
        PAKInterface_BeginScreenExit(27);
        return 0;
    case 12:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nameCursor].available = ' ';
#else
#line 244
        g_pakProfileScreenState->players[player].name[g_pakProfileScreenState->players[player].nameCursor].available = ' ';
#endif
        break;
    case 22:
        MarkMenuEventHandled();
        PAKInterface_RelabelSlotRows(-1);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 13;
#else
#line 249
        g_pakProfileScreenState->players[player].state = 13;
#endif
        PAKInterface_RefreshPlayerPanel(player);
        break;
    case 27:
        MarkMenuEventHandled();
        PAKInterface_UpdatePlayerControlRows(-1);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 13;
#else
#line 255
        g_pakProfileScreenState->players[player].state = 13;
#endif
        PAKInterface_RefreshPlayerPanel(player);
        break;
    default:
        return 0;
    }
    return 0;
}

#if RAGE_NATIVE_SETTINGS
/* Physical keyboard typing on the name entry, player state 12 (shim/n64c_name_entry.h). Each key edits the name record
   the gamepad picker edits, and moves the cursor through the picker's own steps, so the keyboard and the picker work on
   one buffer at once with no mode switch. Enter confirms through the panel's own action and Escape answers the
   create-profile prompt No. */
#include "ui/n64c_name_entry.h"

/* The name slots PAKInterface_RefreshPlayerPanel lays out for state 12, and the cap PAKInterface_MoveNameCursorForward
   puts on the cursor. */
#define PAKINTERFACE_NAME_SLOTS 7
/* The sound the picker plays when it changes the letter under the cursor. */
#define PAKINTERFACE_NAME_LETTER_SOUND 3713

extern s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode);
extern s32 PAKInterface_ActivatePlayerPanelAction(s32 unused0, s32 unused1, s32 playerEntryId);

static struct PakMenuController *PAKInterface_NameScreen(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
#else
    return g_pakProfileScreenState;
#endif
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
static void PAKInterface_TypeNameKey(s32 player, const N64cNameKey *key) {
    switch (key->kind) {
    case N64C_NAME_KEY_CHAR:
        PAKInterface_TypeNameCharacter(player, (u8)key->ch);
        break;
    case N64C_NAME_KEY_BACKSPACE:
        PAKInterface_EraseNameCharacter(player);
        break;
    case N64C_NAME_KEY_CONFIRM:
        PAKInterface_ActivatePlayerPanelAction(0, 0, player);
        break;
    case N64C_NAME_KEY_CANCEL:
        PAKInterface_CancelNameEntry(player);
        break;
    }
}

/* The screen's frame: each panel in state 12 takes the keys typed for it, in order, until one of them leaves the entry.
   Then publish the exact bitmask of panels still in state 12 so leaving state 12 invalidates any trailing queued keys
   and repeated window input ticks between game frames keep the active entry intact. */
void PAKInterface_TypeNameKeys(void) {
    const s32 players = (s32)(sizeof PAKInterface_NameScreen()->players / sizeof PAKInterface_NameScreen()->players[0]);
    N64cNameKey key;
    unsigned active = 0;
    s32 player;

    for (player = 0; player < players; player++) {
        while (PAKInterface_NameScreen()->players[player].state == 12 && n64c_name_entry_take(player, &key)) {
            PAKInterface_TypeNameKey(player, &key);
        }
        if (PAKInterface_NameScreen()->players[player].state == 12) {
            active |= 1u << player;
        }
    }
    n64c_name_entry_set_active(active);
}

void PAKInterface_ClearNameEntry(void) {
    n64c_name_entry_set_active(0);
}
#endif

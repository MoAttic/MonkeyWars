
/* Updates the selected player's setup panel and its linked controls. */
#include "TYPES.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/MENU_SETUP_VERSIONS.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
/* menu_setup_versions.h declares this scalar only cart-guarded; the slot-error scalar is real in every cart */
extern s32 g_pakProfileOperationPhase;
#include "COMMON/RUNTIME_DECLARATIONS.H"
typedef struct SetupTextNode SetupTextNode;
typedef struct SetupRosterChoice SetupRosterChoice;
typedef struct SetupRosterSlot SetupRosterSlot;
typedef struct SetupCharacterState SetupCharacterState;
typedef struct SetupLinkedLabel SetupLinkedLabel;
typedef struct SetupRosterRecord SetupRosterRecord;
#if __SIZEOF_POINTER__ > 4
struct SetupTextNode {
    char pad0[0x34];
    s32 stringTableIndex;
    N64cGuestPtr nameText;
};
#else
#line 18
struct SetupTextNode {
    char pad0[0x34];
    s32 stringTableIndex;
    void* nameText;
};
#endif
#if __SIZEOF_POINTER__ > 4
struct SetupRosterChoice {
    char pad0[0x64];
    N64cGuestPtr reservedPointer;
    char pad64[0xADC];
    s32 selectedChoice;
};
#else
#line 23
struct SetupRosterChoice {
    char pad0[0x64];
    void* reservedPointer;
    char pad64[0xADC];
    s32 selectedChoice;
};
#endif
#if __SIZEOF_POINTER__ > 4
struct SetupRosterSlot {
    char pad0[0x64];
    N64cGuestPtr reservedPointer1;
    char pad64[0xAC8];
    s32 selectedRosterIndex;
};
#else
#line 29
struct SetupRosterSlot {
    char pad0[0x64];
    void* reservedPointer1;
    char pad64[0xAC8];
    s32 selectedRosterIndex;
};
#endif
struct SetupCharacterState {
    char pad0[0xBA0];
    s32 animationState;
    s32 animationFrame;
};
#if __SIZEOF_POINTER__ > 4
struct SetupLinkedLabel {
    char pad0[0x8];
    N64cGuestPtr textNode;
    char pad8[0x4];
    u8 alpha;
    char pad10[0x27];
    N64cGuestPtr nextLabel;
};
#else
#line 40
struct SetupLinkedLabel {
    char pad0[0x8];
    MenuWidget * textNode;
    char pad8[0x4];
    u8 alpha;
    char pad10[0x27];
    void* nextLabel;
};
#endif
#if __SIZEOF_POINTER__ > 4
struct SetupRosterRecord {
    char pad0[0x64];
    N64cGuestPtr reservedPointer2;
    char pad64[0xB1C];
    s32 rosterRecord;
};
#else
#line 48
struct SetupRosterRecord {
    char pad0[0x64];
    void* reservedPointer2;
    char pad64[0xB1C];
    s32 rosterRecord;
};
#endif






int Control_IsControllerConnected(int);
u8 * XPlus_CopyString(u8 *, u8 *);
char * Node_GetStringByIndex(s32);
void SmpOverlay_SetSlotValue(void *, s32, s32);
void *SmpOverlay_GetSlotValue(void *, s32);
void SmpOverlay_ShowSlotNode(void *, s32, void *);
void Random_ReplaceTextOccurrences(char *, char *, char *);
void PAKInterface_BuildProfileSlotList(s32);
void PAKInterface_RelabelSlotRows(s32);
void PAKInterface_LoadNoteList(s32);
void PAKInterface_LabelActiveProfileRows(s32);
s32 PAKInterface_CountPendingPlayerPanels(void);
void PAKInterface_BeginScreenExit(s32);
void Frontend_StartMenuImageTransition(s32 *);
void PAKInterface_UpdatePlayerControlRows(s32);                    /* extern */


/* The slot-error scalar is real external storage in every ROM version. */
























void PAKInterface_RefreshPlayerPanel(s32 playerIndex) {



    s32 text_node;

    s32 itemIndex;

    s32 slot_active;



    s32 unusedValue;
    s32 characterIndex;
    s32 slotLabelId;


    s32 selectionOrLabel;
    s32 playerLinkOffset;

    s8 *replacement;
    s8 *panelTemplate;
    u16 unusedValue1;
    u16 statusPanelResourceId;
    u16 slotLabelResourceId;
    u32 panelState;
    u32 screenPhase;
    u32 exitPhase;
    void *previousPanel;
    SlotSelectionWidget *idlePanel;
    SlotSelectionWidget *notePanelOrLabel;
    SetupRosterSlot *unusedPointer;
    SlotSelectionWidget *linkedProfilePanel;
    SlotSelectionWidget *stateElevenPanel;
    SlotSelectionWidget *nameEntryPanel;
    SlotSelectionWidget *profileListPanel;
    SlotSelectionWidget *readyPanel;
    SlotSelectionWidget *createProfilePanel;
    SlotSelectionWidget *recordPanel;
    SetupRosterRecord *unusedPointer1;
    SlotSelectionWidget *missingSavePanel;
    SlotSelectionWidget *stateTwentyThreePanel;
    SlotSelectionWidget *fullProfilesPanel;
    SlotSelectionWidget *unavailableProfilesPanel;
    SlotSelectionWidget *stateTwentySixPanel;
    SlotSelectionWidget *stateTwentyEightPanel;
    SlotSelectionWidget *stateTwentyNinePanel;
    SlotSelectionWidget *pakErrorPanel;
    SlotSelectionWidget *statusPanel;
    SlotSelectionWidget *pakUnavailablePanel;
    SlotSelectionWidget *noteListPanel;
    SlotSelectionWidget *activeProfilesPanel;
    SlotSelectionWidget *chosenProfilePanel;
    SetupRosterChoice *unusedPointer2;
    SetupCharacterState *unusedPointer3;
    void *unusedPointer4;
    void *panelSprite;
    void *panelWidget;
    PakMenuController *linkScan;

#if __SIZEOF_POINTER__ > 4
    previousPanel = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, MenuWidget *);
#else
#line 162
    previousPanel = g_pakProfileScreenState->players[playerIndex].menuWidget;
#endif
    if (previousPanel != 0) {
        Widget_SetWidgetFlag08((SlotSelectionWidget *) previousPanel, 0);
    }
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag40(GUEST_PTR(SmpOverlay_GetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex), void *), 0);
    /* the published B6E8 takes the controller handle as a plain scalar */
    SmpOverlay_ShowSlotById(GUEST_PTR((s32) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->windowAddress, MenuMultiUserOwnerView *), playerIndex, SETUP_LABEL_ID);
#else
#line 166
    Widget_SetWidgetFlag40(SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex), 0);
    /* the published B6E8 takes the controller handle as a plain scalar */
    SmpOverlay_ShowSlotById(GUEST_PTR(g_pakProfileScreenState->windowAddress, void *), playerIndex, SETUP_LABEL_ID);
#endif
#line 169
#if __SIZEOF_POINTER__ > 4
    panelState = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].state;
#else
#line 169
    panelState = g_pakProfileScreenState->players[playerIndex].state;
#endif
    switch (panelState) {                              /* switch 1 */
    case 0:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        idlePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), PANEL_ROOT_ID);
#else
#line 173
        idlePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, PANEL_ROOT_ID);
#endif
#line 174
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, idlePanel);
#else
#line 174
        g_pakProfileScreenState->players[playerIndex].menuWidget = idlePanel;
#endif
        Widget_SetWidgetFlag08(idlePanel, 1);
#if __SIZEOF_POINTER__ > 4
        text_node = GUEST_WORD(s32, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), PANEL_TEXT_ID));
        GUEST_SET((GUEST_PTR(text_node, SetupTextNode *))->nameText, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].nameText);
#else
#line 176
        text_node = (s32)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, PANEL_TEXT_ID);
        ((SetupTextNode *)text_node)->nameText = g_pakProfileScreenState->players[playerIndex].nameText;
#endif
#line 178
#if __SIZEOF_POINTER__ > 4
        screenPhase = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase;
#else
#line 178
        screenPhase = g_pakProfileScreenState->phase;
#endif

        switch (screenPhase) {                        /* switch 2 */
        case 1:                                     /* switch 2 */
        case 7:                                     /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_17_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 184
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 185
            break;
        case 2:                                     /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_2_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 188
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 189
            break;
        case 3:                                     /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_3_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 192
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 193
            break;
        case 4:                                     /* switch 2 */
        case 6:                                     /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_46_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 197
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 198
            break;
        case 5:                                     /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_5_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 201
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 202
            break;
        case 0:                                     /* switch 2 */
        default:                                    /* switch 2 */
            replacement = Node_GetStringByIndex(MODE_DEFAULT_ID);
#if __SIZEOF_POINTER__ > 4
            panelTemplate = Node_GetStringByIndex((GUEST_PTR(text_node, SetupTextNode *))->stringTableIndex);
#else
#line 206
            panelTemplate = Node_GetStringByIndex(((SetupTextNode *)text_node)->stringTableIndex);
#endif
#line 207
            break;
        }


#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString((&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex])->nameText, panelTemplate);
#else
#line 211
        XPlus_CopyString((&g_pakProfileScreenState->players[playerIndex])->nameText, panelTemplate);
#endif
#if __SIZEOF_POINTER__ > 4
        Random_ReplaceTextOccurrences((&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex])->nameText, g_modeToken, replacement);
#else
#line 212
        Random_ReplaceTextOccurrences((&g_pakProfileScreenState->players[playerIndex])->nameText, g_modeToken, replacement);
#endif
        playerLinkOffset = playerIndex * 8;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 6) {
#else
#line 214
        if (g_pakProfileScreenState->phase == 6) {
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), MODE_HIDE_ID), 0);
#else
#line 215
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, MODE_HIDE_ID), 0);
#endif
            playerLinkOffset = playerIndex * 8;
        }
        break;
    case 1:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        pakErrorPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_1_2EC);
#else
#line 221
        pakErrorPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_1_2EC);
#endif
#line 222
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, pakErrorPanel);
#else
#line 222
        g_pakProfileScreenState->players[playerIndex].menuWidget = pakErrorPanel;
#endif
        Widget_SetWidgetFlag08(pakErrorPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_1_2EE));
#else
#line 224
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_1_2EE));
#endif
#line 225
        playerLinkOffset = playerIndex * 8;
        break;
    case 2:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        panelSprite = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *);
#else
#line 229
        panelSprite = g_pakProfileScreenState->players[playerIndex].sprite;
#endif
#line 230
        statusPanelResourceId = UI_CASE_2_2D4;
block_36:
        statusPanel = Node_FindWidgetByResourceId(panelSprite, statusPanelResourceId);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, statusPanel);
#else
#line 233
        g_pakProfileScreenState->players[playerIndex].menuWidget = statusPanel;
#endif
        Widget_SetWidgetFlag08(statusPanel, 1);
        playerLinkOffset = playerIndex * 8;
        break;
    case 3:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        pakUnavailablePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_3_2BB);
#else
#line 239
        pakUnavailablePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_3_2BB);
#endif
#line 240
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, pakUnavailablePanel);
#else
#line 240
        g_pakProfileScreenState->players[playerIndex].menuWidget = pakUnavailablePanel;
#endif
        Widget_SetWidgetFlag08(pakUnavailablePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_3_2BC));
#else
#line 242
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_3_2BC));
#endif
#line 243
        break;
    case 4:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        noteListPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_4_2D5);
#else
#line 246
        noteListPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_4_2D5);
#endif
#line 247
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, noteListPanel);
#else
#line 247
        g_pakProfileScreenState->players[playerIndex].menuWidget = noteListPanel;
#endif
        Widget_SetWidgetFlag08(noteListPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_4_2DA));
#else
#line 249
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_4_2DA));
#endif
#line 250
        PAKInterface_LoadNoteList(playerIndex);
        playerLinkOffset = playerIndex * 8;
        break;
    case 22:                                        /* switch 1 */
        /* the panel slot is untyped storage; the hub types the E8D8 argument as the item */
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08((SlotSelectionWidget *) GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), 1);
#else
#line 255
        Widget_SetWidgetFlag08((SlotSelectionWidget *) g_pakProfileScreenState->players[playerIndex].menuWidget, 1);
#endif
#if __SIZEOF_POINTER__ > 4
        linkScan = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
#else
#line 256
        linkScan = g_pakProfileScreenState;
#endif
        selectionOrLabel = 0;
        if (linkScan->links[0].state == 0) {
            do {
                linkScan = (void *)((char *)linkScan + sizeof(PakMenuLink));
                selectionOrLabel += 1;
            } while (linkScan->links[0].state == 0);
        }
        slotLabelId = SLOT_DEFAULT_ID;
        if (selectionOrLabel == 1) {
            goto case22_one;
        }
        if (selectionOrLabel >= 2) {
            goto case22_check_two;
        }
        if (selectionOrLabel == 0) {
            goto case22_selected;
        }
        goto case22_default;
case22_check_two:
        if (selectionOrLabel == 2) {
            goto case22_two;
        }
case22_check_three:
        if (selectionOrLabel == 3) {
            goto case22_three;
        }
case22_default:
        slotLabelId = SLOT_DEFAULT_ID;
        goto case22_selected;
case22_one:
        slotLabelId = SLOT_1_ID;
        goto case22_selected;
case22_two:
        slotLabelId = SLOT_2_ID;
        goto case22_selected;
case22_three:
        slotLabelId = SLOT_3_ID;
case22_selected:
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotById(GUEST_PTR((s32) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->windowAddress, MenuMultiUserOwnerView *), playerIndex, slotLabelId);
#else
#line 295
        SmpOverlay_ShowSlotById(GUEST_PTR(g_pakProfileScreenState->windowAddress, void *), playerIndex, slotLabelId);
#endif
#line 296
        PAKInterface_RelabelSlotRows(playerIndex);
        playerLinkOffset = playerIndex * 8;
        break;
    case 6:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        activeProfilesPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_6_2E4);
#else
#line 301
        activeProfilesPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_6_2E4);
#endif
#line 302
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, activeProfilesPanel);
#else
#line 302
        g_pakProfileScreenState->players[playerIndex].menuWidget = activeProfilesPanel;
#endif
        Widget_SetWidgetFlag08(activeProfilesPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_6_2E8));
#else
#line 304
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_6_2E8));
#endif
#line 305
        PAKInterface_LabelActiveProfileRows(playerIndex);
        playerLinkOffset = playerIndex * 8;
        break;
    case 7:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        chosenProfilePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_7_2CA);
#else
#line 310
        chosenProfilePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_7_2CA);
#endif
#line 311
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, chosenProfilePanel);
#else
#line 311
        g_pakProfileScreenState->players[playerIndex].menuWidget = chosenProfilePanel;
#endif
        Widget_SetWidgetFlag08(chosenProfilePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_7_2CC));
#else
#line 313
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_7_2CC));
#endif
#line 314

#if __SIZEOF_POINTER__ > 4
        panelWidget = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, MenuWidget *);
#else
#line 315
        panelWidget = g_pakProfileScreenState->players[playerIndex].menuWidget;
#endif
#if __SIZEOF_POINTER__ > 4
        selectionOrLabel = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].chosen;
#else
#line 316
        selectionOrLabel = g_pakProfileScreenState->players[playerIndex].chosen;
#endif
        slotLabelResourceId = UI_CASE_7_2CB;

#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((MenuWidget *)(Node_FindWidgetByResourceId(panelWidget, slotLabelResourceId)))->text, (&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex])->slots[selectionOrLabel]);
#else
#line 319
        (((MenuWidget *)(Node_FindWidgetByResourceId(panelWidget, slotLabelResourceId)))->text) = (&g_pakProfileScreenState->players[playerIndex])->slots[selectionOrLabel];
#endif
#line 320
        goto block_84;
    case 8:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        notePanelOrLabel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_8_2CE);
#else
#line 323
        notePanelOrLabel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_8_2CE);
#endif
#line 324
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, notePanelOrLabel);
#else
#line 324
        g_pakProfileScreenState->players[playerIndex].menuWidget = notePanelOrLabel;
#endif
        Widget_SetWidgetFlag08(notePanelOrLabel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_8_2CF));
#else
#line 326
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_8_2CF));
#endif
#line 327

#if __SIZEOF_POINTER__ > 4
        selectionOrLabel = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].slot;
#else
#line 328
        selectionOrLabel = g_pakProfileScreenState->players[playerIndex].slot;
#endif
#if __SIZEOF_POINTER__ > 4
        notePanelOrLabel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_8_2CB);
#else
#line 329
        notePanelOrLabel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_8_2CB);
#endif

#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((MenuWidget *)notePanelOrLabel)->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].names[selectionOrLabel].code);
#else
#line 331
        ((MenuWidget *)notePanelOrLabel)->text = g_pakProfileScreenState->players[playerIndex].names[selectionOrLabel].code;
#endif
#line 332
        goto block_84;
    case 9:                                         /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        linkedProfilePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_9_2C6);
#else
#line 335
        linkedProfilePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_9_2C6);
#endif
#line 336
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, linkedProfilePanel);
#else
#line 336
        g_pakProfileScreenState->players[playerIndex].menuWidget = linkedProfilePanel;
#endif
        Widget_SetWidgetFlag08(linkedProfilePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_9_2C8));
#else
#line 338
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_9_2C8));
#endif
#line 339
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_9_2C7))->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[0].player].slots[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[0].entry]);
#else
#line 339
        ((MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_9_2C7))->text = g_pakProfileScreenState->players[g_pakProfileScreenState->links[0].player].slots[g_pakProfileScreenState->links[0].entry];
#endif
#line 340
        goto block_84;
    case 10:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        statusPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_10_2A4);
#else
#line 343
        statusPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_10_2A4);
#endif
#line 344
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, statusPanel);
#else
#line 344
        g_pakProfileScreenState->players[playerIndex].menuWidget = statusPanel;
#endif
        Widget_SetWidgetFlag08(statusPanel, 1);
        playerLinkOffset = playerIndex * 8;
        break;
    case 11:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        stateElevenPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_11_2D1);
#else
#line 350
        stateElevenPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_11_2D1);
#endif
#line 351
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, stateElevenPanel);
#else
#line 351
        g_pakProfileScreenState->players[playerIndex].menuWidget = stateElevenPanel;
#endif
        Widget_SetWidgetFlag08(stateElevenPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_11_2D2));
#else
#line 353
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_11_2D2));
#endif
#line 354
        break;
    case 12:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        nameEntryPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_12_2F2);
#else
#line 357
        nameEntryPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_12_2F2);
#endif
#line 358
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, nameEntryPanel);
#else
#line 358
        g_pakProfileScreenState->players[playerIndex].menuWidget = nameEntryPanel;
#endif
        Widget_SetWidgetFlag08(nameEntryPanel, 1);
        itemIndex = 0;
#if __SIZEOF_POINTER__ > 4
        selectionOrLabel = GUEST_WORD(s32, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_12_2F3));
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, GUEST_PTR(selectionOrLabel, void *));
#else
#line 361
        selectionOrLabel = (s32)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_12_2F3);
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, (void *)selectionOrLabel);
#endif
#line 363


#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].nameCursor = 0;
#else
#line 365
        g_pakProfileScreenState->players[playerIndex].nameCursor = 0;
#endif

        do {
            if (itemIndex == 0) {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].name[itemIndex].available = 65;
#else
#line 369
                g_pakProfileScreenState->players[playerIndex].name[itemIndex].available = 65;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].name[itemIndex].available = 0;
#else
#line 371
                g_pakProfileScreenState->players[playerIndex].name[itemIndex].available = 0;
#endif
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].name[itemIndex].slot = 0;
#else
#line 373
            g_pakProfileScreenState->players[playerIndex].name[itemIndex].slot = 0;
#endif
            itemIndex++;
        } while (itemIndex < 7);

#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].nameTimer = 0;
#else
#line 377
        g_pakProfileScreenState->players[playerIndex].nameTimer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].namePhase = 2;
#else
#line 378
        g_pakProfileScreenState->players[playerIndex].namePhase = 2;
#endif
        characterIndex = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            (GUEST_PTR(selectionOrLabel, SetupLinkedLabel *))->alpha = 0xFF;
            text_node = GUEST_WORD(s32, GUEST_GET((GUEST_PTR(selectionOrLabel, SetupLinkedLabel *))->textNode, MenuWidget *));
            GUEST_SET((GUEST_PTR(text_node, MenuWidget *))->text, &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].name[characterIndex].available);
            selectionOrLabel = GUEST_WORD(s32, GUEST_GET((GUEST_PTR(selectionOrLabel, SetupLinkedLabel *))->nextLabel, void *));
#else
#line 381
            ((SetupLinkedLabel *)selectionOrLabel)->alpha = 0xFF;
            text_node = (s32)((SetupLinkedLabel *)selectionOrLabel)->textNode;
            ((MenuWidget *)text_node)->text = &g_pakProfileScreenState->players[playerIndex].name[characterIndex].available;
            selectionOrLabel = (s32)((SetupLinkedLabel *)selectionOrLabel)->nextLabel;
#endif
#line 385
            characterIndex += 1;
        } while (selectionOrLabel != 0);
        playerLinkOffset = playerIndex * 8;
        break;
    case 13:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        profileListPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_13_2AF);
#else
#line 391
        profileListPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_13_2AF);
#endif
#line 392
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, profileListPanel);
#else
#line 392
        g_pakProfileScreenState->players[playerIndex].menuWidget = profileListPanel;
#endif
        Widget_SetWidgetFlag08(profileListPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_13_2B6));
#else
#line 394
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_13_2B6));
#endif
#line 395
        PAKInterface_BuildProfileSlotList(playerIndex);
        playerLinkOffset = playerIndex * 8;
        break;
    case 14:                                        /* switch 1 */
    case 17:                                        /* switch 1 */
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotById(GUEST_PTR((s32) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->windowAddress, MenuMultiUserOwnerView *), playerIndex, SETUP_LABEL_ID);
        SmpOverlay_SetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, 1);
#else
#line 400
        SmpOverlay_ShowSlotById(GUEST_PTR(g_pakProfileScreenState->windowAddress, void *), playerIndex, SETUP_LABEL_ID);
        SmpOverlay_SetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, 1);
#endif
#line 402

#if __SIZEOF_POINTER__ > 4
        readyPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_17_2A5);
#else
#line 403
        readyPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_17_2A5);
#endif
#line 404
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, readyPanel);
#else
#line 404
        g_pakProfileScreenState->players[playerIndex].menuWidget = readyPanel;
#endif
        Widget_SetWidgetFlag08(readyPanel, 1);
        if (PAKInterface_CountPendingPlayerPanels() == 0) {
#if __SIZEOF_POINTER__ > 4
            exitPhase = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase;
#else
#line 407
            exitPhase = g_pakProfileScreenState->phase;
#endif
            if (exitPhase == 4) {
                goto mode_default;
            }
            if ((s32)exitPhase < 5) {
                goto mode_default;
            }
            if (exitPhase == 5) {
                goto mode_five;
            }
            if (exitPhase == 6) {
                goto mode_six;
            }
            goto mode_default;
mode_five:
            Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
            Frontend_StartMenuImageTransition(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->menu);
#else
#line 423
            Frontend_StartMenuImageTransition(g_pakProfileScreenState->menu);
#endif
            goto mode_end;
mode_six:
            {
                PAKInterface_BeginScreenExit(29);
                if (g_pakProfileOperationPhase == 1) {
                    g_pakProfileControllerPort -= 1;
                }
                if (g_pakProfileOperationPhase == 0) {
                    g_pakProfileControllerPort = -1;
                }
                goto mode_end;
            }
mode_default:
            PAKInterface_BeginScreenExit(27);
mode_end:;
        }
        playerLinkOffset = playerIndex * 8;
        break;
    case 15:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        createProfilePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_15_2EF);
#else
#line 444
        createProfilePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_15_2EF);
#endif
#line 445
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, createProfilePanel);
#else
#line 445
        g_pakProfileScreenState->players[playerIndex].menuWidget = createProfilePanel;
#endif
        Widget_SetWidgetFlag08(createProfilePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_15_2F1));
#else
#line 447
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_15_2F1));
#endif
#line 448
        break;
    case 16:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        recordPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_16_2B7);
#else
#line 451
        recordPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_16_2B7);
#endif
#line 452
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, recordPanel);
#else
#line 452
        g_pakProfileScreenState->players[playerIndex].menuWidget = recordPanel;
#endif
        Widget_SetWidgetFlag08(recordPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_16_2B9));
#else
#line 454
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_16_2B9));
#endif
#line 455
        slotLabelResourceId = UI_CASE_16_2BA;

#if __SIZEOF_POINTER__ > 4
        panelWidget = GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, MenuWidget *);
#else
#line 457
        panelWidget = g_pakProfileScreenState->players[playerIndex].menuWidget;
#endif
#if __SIZEOF_POINTER__ > 4
        selectionOrLabel = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].record;
#else
#line 458
        selectionOrLabel = g_pakProfileScreenState->players[playerIndex].record;
#endif
block_61:

#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((MenuWidget *)(Node_FindWidgetByResourceId(panelWidget, slotLabelResourceId)))->text, (&GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex])->slots[selectionOrLabel]);
#else
#line 461
        (((MenuWidget *)(Node_FindWidgetByResourceId(panelWidget, slotLabelResourceId)))->text) = (&g_pakProfileScreenState->players[playerIndex])->slots[selectionOrLabel];
#endif
#line 462
        goto block_84;
    case 21:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        missingSavePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_21_2E1);
#else
#line 465
        missingSavePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_21_2E1);
#endif
#line 466
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, missingSavePanel);
#else
#line 466
        g_pakProfileScreenState->players[playerIndex].menuWidget = missingSavePanel;
#endif
        Widget_SetWidgetFlag08(missingSavePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_21_2E2));
#else
#line 468
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_21_2E2));
#endif
#line 469
        break;
    case 23:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        stateTwentyThreePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_23_2AC);
#else
#line 472
        stateTwentyThreePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_23_2AC);
#endif
#line 473
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, stateTwentyThreePanel);
#else
#line 473
        g_pakProfileScreenState->players[playerIndex].menuWidget = stateTwentyThreePanel;
#endif
        Widget_SetWidgetFlag08(stateTwentyThreePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_23_2AE));
#else
#line 475
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_23_2AE));
#endif
#line 476
        break;
    case 24:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        fullProfilesPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_24_2A9);
#else
#line 479
        fullProfilesPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_24_2A9);
#endif
#line 480
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, fullProfilesPanel);
#else
#line 480
        g_pakProfileScreenState->players[playerIndex].menuWidget = fullProfilesPanel;
#endif
        Widget_SetWidgetFlag08(fullProfilesPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_24_2AA));
#else
#line 482
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_24_2AA));
#endif
#line 483
        break;
    case 25:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        unavailableProfilesPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_25_2EA);
#else
#line 486
        unavailableProfilesPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_25_2EA);
#endif
#line 487
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, unavailableProfilesPanel);
#else
#line 487
        g_pakProfileScreenState->players[playerIndex].menuWidget = unavailableProfilesPanel;
#endif
        Widget_SetWidgetFlag08(unavailableProfilesPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_25_2EB));
#else
#line 489
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_25_2EB));
#endif
#line 490
        break;
    case 26:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        stateTwentySixPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_26_2A6);
#else
#line 493
        stateTwentySixPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_26_2A6);
#endif
#line 494
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, stateTwentySixPanel);
#else
#line 494
        g_pakProfileScreenState->players[playerIndex].menuWidget = stateTwentySixPanel;
#endif
        Widget_SetWidgetFlag08(stateTwentySixPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_26_2A7));
        break;
case27_found:
        SmpOverlay_ShowSlotById(GUEST_PTR((s32) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->windowAddress, MenuMultiUserOwnerView *), playerIndex, slotLabelId);
#else
#line 496
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_26_2A7));
        break;
case27_found:
        SmpOverlay_ShowSlotById(GUEST_PTR(g_pakProfileScreenState->windowAddress, void *), playerIndex, slotLabelId);
#endif
#line 500
        goto case27_done;
    case 27:                                        /* switch 1 */
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08((SlotSelectionWidget *) GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), 1);
#else
#line 502
        Widget_SetWidgetFlag08((SlotSelectionWidget *) g_pakProfileScreenState->players[playerIndex].menuWidget, 1);
#endif
        itemIndex = 0;

#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotById(GUEST_PTR((s32) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->windowAddress, MenuMultiUserOwnerView *), playerIndex, CHECK_0_ID);
#else
#line 505
        SmpOverlay_ShowSlotById(GUEST_PTR(g_pakProfileScreenState->windowAddress, void *), playerIndex, CHECK_0_ID);
#endif
#line 506
        do {
loop_69:
        if (itemIndex == 1) {
            goto case27_one;
        }
        if (itemIndex >= 2) {
            goto case27_check_two;
        }
        if (itemIndex == 0) {
            goto case27_zero;
        }
        slotLabelId = CHECK_DEFAULT_ID;
        goto case27_selected;
case27_check_two:
        if (itemIndex == 2) {
            goto case27_two;
        }
        slotLabelId = CHECK_DEFAULT_ID;
        goto case27_selected;
case27_zero:
        slotLabelId = CHECK_0_ID;
        goto case27_selected;
case27_one:
        slotLabelId = CHECK_1_ID;
        goto case27_selected;
case27_two:
        slotLabelId = CHECK_2_ID;
case27_selected:
        slot_active = Control_IsControllerConnected(itemIndex);
        itemIndex += 1;
        if (slot_active == 1) {
            goto case27_found;
        }
        } while (itemIndex < 4);
case27_done:
        PAKInterface_UpdatePlayerControlRows(playerIndex);
        playerLinkOffset = playerIndex * 8;
        break;
    case 28:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        stateTwentyEightPanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_28_2DE);
#else
#line 546
        stateTwentyEightPanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_28_2DE);
#endif
#line 547
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, stateTwentyEightPanel);
#else
#line 547
        g_pakProfileScreenState->players[playerIndex].menuWidget = stateTwentyEightPanel;
#endif
        Widget_SetWidgetFlag08(stateTwentyEightPanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_28_2DF));
#else
#line 549
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_28_2DF));
#endif
#line 550
        break;
    case 29:                                        /* switch 1 */

#if __SIZEOF_POINTER__ > 4
        stateTwentyNinePanel = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].sprite, void *), UI_CASE_29_2BF);
#else
#line 553
        stateTwentyNinePanel = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].sprite, UI_CASE_29_2BF);
#endif
#line 554
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, stateTwentyNinePanel);
#else
#line 554
        g_pakProfileScreenState->players[playerIndex].menuWidget = stateTwentyNinePanel;
#endif
        Widget_SetWidgetFlag08(stateTwentyNinePanel, 1);
#if __SIZEOF_POINTER__ > 4
        SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), playerIndex, Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *), UI_CASE_29_2C0));
#else
#line 556
        SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *), playerIndex, Node_FindWidgetByResourceId(g_pakProfileScreenState->players[playerIndex].menuWidget, UI_CASE_29_2C0));
#endif
#line 557
        playerLinkOffset = playerIndex * 8;
        break;
    default:                                        /* switch 1 */
block_84:
        playerLinkOffset = playerIndex * 8;
        break;
    }
#if __SIZEOF_POINTER__ > 4
    ((SetupLinkedLabel *)GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[playerIndex].menuWidget, void *))->alpha = 150;
#else
#line 564
    ((SetupLinkedLabel *)g_pakProfileScreenState->players[playerIndex].menuWidget)->alpha = 150;
#endif
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_REFRESHPLAYERPANEL_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SCREENS_PAKINTERFACESCREEN_PAKINTERFACE_REFRESHPLAYERPANEL_C.H"
#endif
#endif
/* end of guest layout checks */

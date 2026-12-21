#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_BEGINLINKEDPROFILETRANSFER.H"

/* Starts a linked profile transfer. The screen list slot of the player of the first link is set to 0, and the player
   that started the transfer enters state 17 with its reset cleared. The player of the first link then shows display 2
   in state 2 with next state 13 and step 3, and its panel and the control rows are refreshed. */

enum { TRANSFER_STATE = 17, SELECTED_STATE = 2, SELECTED_NEXT_STATE = 13, SELECTED_STEP = 3, SELECTED_DISPLAY = 2 };

extern void SmpOverlay_SetSlotValue(void *, s32, s32);
extern void PAKInterface_RefreshPlayerPanel(s32);
extern void PAKInterface_UpdatePlayerControlRows(s32);

static StatePAKInterfaceBeginLinkedProfileTransfer *panel_state(struct PakMenuController *menu, s32 player) {
    return (StatePAKInterfaceBeginLinkedProfileTransfer *)((char *)menu + player * sizeof(PakProfilePanelState));
}

void PAKInterface_BeginLinkedProfileTransfer(s32 player)
{
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    const s32 selected = menu->links[0].player;
    StatePAKInterfaceBeginLinkedProfileTransfer *slot;

    SmpOverlay_SetSlotValue(GUEST_PTR(menu->root, void *), selected, 0);
    slot = panel_state(menu, player);
    slot->state = TRANSFER_STATE;
    slot->reset = 0;
    slot = panel_state(menu, selected);
    slot->display = SELECTED_DISPLAY;
    slot->state = SELECTED_STATE;
    slot->next = SELECTED_NEXT_STATE;
    slot->step = SELECTED_STEP;
    PAKInterface_RefreshPlayerPanel(selected);
    PAKInterface_UpdatePlayerControlRows(-1);
}

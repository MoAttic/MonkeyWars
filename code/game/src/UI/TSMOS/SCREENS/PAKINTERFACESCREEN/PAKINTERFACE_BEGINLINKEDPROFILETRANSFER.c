#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_BEGINLINKEDPROFILETRANSFER.H"

/* Resets the selected player menu record, updates the initiating player state and refreshes the team labels. */


extern void SmpOverlay_SetSlotValue(void *, s32, s32);
extern void PAKInterface_RefreshPlayerPanel(s32);
extern void PAKInterface_UpdatePlayerControlRows(s32);
void PAKInterface_BeginLinkedProfileTransfer(s32 player)
{
#if __SIZEOF_POINTER__ > 4
  s32 selected = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->links[0].player;
#else
#line 14
  s32 selected = g_pakProfileScreenState->links[0].player;
#endif
  StatePAKInterfaceBeginLinkedProfileTransfer *slot;
  StatePAKInterfaceBeginLinkedProfileTransfer *selected_slot;
#if __SIZEOF_POINTER__ > 4
  SmpOverlay_SetSlotValue(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, void *), selected, 0);
#else
#line 17
  SmpOverlay_SetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), selected, 0);
#endif
#if __SIZEOF_POINTER__ > 4
  slot = (StatePAKInterfaceBeginLinkedProfileTransfer *) (((char *) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)) + (player * sizeof(PakProfilePanelState)));
#else
#line 18
  slot = (StatePAKInterfaceBeginLinkedProfileTransfer *) (((char *) g_pakProfileScreenState) + (player * sizeof(PakProfilePanelState)));
#endif
  slot->state = 17;
  slot->reset = 0;
#if __SIZEOF_POINTER__ > 4
  selected_slot = (StatePAKInterfaceBeginLinkedProfileTransfer *) (((char *) GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)) + (selected * sizeof(PakProfilePanelState)));
#else
#line 21
  selected_slot = (StatePAKInterfaceBeginLinkedProfileTransfer *) (((char *) g_pakProfileScreenState) + (selected * sizeof(PakProfilePanelState)));
#endif
  slot = selected_slot;
  slot->display = 2;
  slot->state = 2;
  slot->next = 13;
  slot->step = 3;
  PAKInterface_RefreshPlayerPanel(selected);
  PAKInterface_UpdatePlayerControlRows(-1);
}

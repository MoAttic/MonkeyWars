/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The parts of the Controller Pak screen the state 12 functions reach that the name entry test does not exercise: each
   does nothing and answers zero, except the few the test reads back. */
#include <string.h>

int pak_stub_empty_slot = 1; /* the slot PAKInterface_FindEmptyProfileSlot answers, -1 for a full pak */
int pak_stub_refreshes;      /* PAKInterface_RefreshPlayerPanel calls */
int pak_stub_last_sound;     /* the last SoundElement_PlayFlatSound id */

static unsigned char slot_value[64]; /* the cursor widget SmpOverlay_GetSlotValue answers */

int PAKInterface_FindEmptyProfileSlot(int player) { (void)player; return pak_stub_empty_slot; }
void PAKInterface_RefreshPlayerPanel(int player) { (void)player; ++pak_stub_refreshes; }
int SoundElement_PlayFlatSound(int sound) { pak_stub_last_sound = sound; return 0; }
void *SmpOverlay_GetSlotValue(long root, long player) { (void)root; (void)player; return slot_value; }
int SmpOverlay_GetSlotNodeId(long root, long player) { (void)root; (void)player; return 0; }
int Smos_GetControlRepeatLimit(void) { return 1; }
int XMath_AbsoluteInteger(int value) { return value < 0 ? -value : value; }
void MarkMenuEventHandled(void) {}

int Frontend_FindProfileOwner(void) { return 0; }
void Frontend_SetPlayerProfileLink(int first, int second, int index) { (void)first; (void)second; (void)index; }
int Note_DeleteNote(void) { return 0; }
void Note_ProbeStatus(int status) { (void)status; }
int Note_RepairId(void) { return 0; }
void PAKInterface_BeginLinkedProfileTransfer(void) {}
void PAKInterface_BeginScreenExit(void) {}
int PAKInterface_CheckRecordsNoteCapacity(void) { return 0; }
void PAKInterface_CopyActiveProfilesToPakSlots(void) {}
int PAKInterface_CountActivePlayerPanels(void) { return 0; }
int PAKInterface_FindReadyTransferPlayer(void) { return -1; }
void PAKInterface_LoadLinkedPlayerProfile(void) {}
void PAKInterface_RelabelSlotRows(void) {}
void PAKInterface_ResolvePlayerPakState(void) {}
int PAKInterface_SavePlayerRecords(void) { return 0; }
void PAKInterface_ScrollNoteList(void) {}
void PAKInterface_UpdatePlayerControlRows(void) {}
void Player_InitializeProfile(void) {}
void Player_InitializeProfileSlot(int index) { (void)index; }
void SmpOverlay_SetSlotValue(void) {}
void SmpOverlay_ShowSlotNode(void) {}
int Widget_ListHasFlag100(void) { return 0; }
void Widget_SetWidgetFlag08(void) {}
int XPlus_CompareStringsIgnoreCase(void) { return 0; }
void XPlus_CopyBytes(void) {}
int XPlus_ParseDecimalInteger(void) { return 0; }

int g_languageIndex;
unsigned char g_pakProfileGameNameFixed[64];
unsigned int g_pakProfileGameNames[16];
unsigned char g_localPlayerProfiles[0x1000];
unsigned char g_playerSettings[0x1000];

void pak_stub_reset(void)
{
    pak_stub_empty_slot = 1;
    pak_stub_refreshes = 0;
    pak_stub_last_sound = 0;
    memset(slot_value, 0, sizeof slot_value);
}

#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "input/in_pakfmt.h"

/* Reads player p's 1608 byte note through Note_ReadNoteData into the save packet of the block g_pakProfileScreenState
   points to. The note holds the cartridge's bytes. The decode checks their CRC-32 and brings the fields to host order.
   A good packet copies its 1600 bytes into the player's slots and its saved profile word into the player's profile, and
   returns 1. A note written in host order by an older port is written back in the cartridge's order. A failed read or
   a bad packet deletes the note, sets both the back and the state of the player's panel to 2 and returns 0. */

enum { NOTE_BYTES = 1608, SLOTS_BYTES = 1600, FAILED_PANEL_STATE = 2 };

extern s32 Note_ReadNoteData(s32 slot, s32 noteIndex, s32 destination, s32 length);
extern s32 Note_DeleteNote(s32, s32);
extern s32 Note_RewriteNoteData(s32 channel, s32 noteIndex, s32 length, void *data);

s32 PAKInterface_ReadRecordsNote(s32 player, s32 channel) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    struct PakProfilePanelState *panel = &menu->players[player];
    PakSavePacket *packet = &menu->packet;
    IN_PakFmt pakFormat;
    s32 received = 0;

    if (Note_ReadNoteData(player, channel, GUEST_WORD(s32, packet), NOTE_BYTES) == 0) {
        pakFormat = in_pakfmt_players_decode((unsigned char *)packet);
        if (pakFormat != IN_PAKFMT_BAD) {
            XPlus_CopyBytes(panel->slots, packet, SLOTS_BYTES);
            received = 1;
            panel->profile = packet->savedProfile;
            if (pakFormat == IN_PAKFMT_LEGACY) {
                in_pakfmt_players_encode((unsigned char *)packet);
                Note_RewriteNoteData(player, channel, NOTE_BYTES, packet);
                in_pakfmt_players_decode((unsigned char *)packet);
            }
        } else {
            Note_DeleteNote(player, channel);
        }
    } else {
        Note_DeleteNote(player, channel);
    }
    if (received == 0) {
        panel->back = FAILED_PANEL_STATE;
        panel->state = FAILED_PANEL_STATE;
    }
    return received;
}

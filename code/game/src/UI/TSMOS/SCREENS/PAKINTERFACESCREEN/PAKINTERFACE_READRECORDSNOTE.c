#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "n64c_pakfmt.h"

/* Receives player p's 0x648-byte packet through Note_ReadNoteData into the buffer at 0x2E28 of the
   records g_pakProfileScreenState points to and, when Note_Crc32_PakinterfaceBuildsavepacket checksums its first 0x640 bytes to the
   word stored after them (the card holds that word big endian, as the cartridge does), copies those bytes to the data at 0x18 of the player's 2920-byte record
   at 0x58 and the trailing word at 0x640 to the record's last word, returning 1; otherwise it reports the failure through
   Note_DeleteNote, marks both of the record's states at 0x0 and 0x14 as 2 and returns 0. Written
   from the assembly with nested tests each reporting the failure, which GCC cross-jumps into one
   call. */







extern s32 Note_ReadNoteData(s32 slot, s32 noteIndex, s32 destination, s32 length);
extern s32 Note_DeleteNote(s32, s32);
extern s32 Note_RewriteNoteData(s32 channel, s32 noteIndex, s32 length, void *data);

s32 PAKInterface_ReadRecordsNote(s32 player, s32 channel) {
    PakSavePacket *packet;
    N64cPakFmt pakFormat;
    s32 received;

    received = 0;
#if __SIZEOF_POINTER__ > 4
    packet = &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet;
#else
#line 29
    packet = &g_pakProfileScreenState->packet;
#endif
#if __SIZEOF_POINTER__ > 4
    if (Note_ReadNoteData(player, channel, GUEST_WORD(s32, packet), 1608) == 0) {
#else
#line 30
    if (Note_ReadNoteData(player, channel, GUEST_WORD(int, packet), 1608) == 0) {
#endif
        /* The note holds the cartridge's bytes. Decode checks their CRC-32 and brings the fields to host order. A note
           the port wrote in host order before this module reads once and is written back in the cartridge's order. */
        pakFormat = n64c_pakfmt_players_decode((unsigned char *)packet);
        if (pakFormat != N64C_PAKFMT_BAD) {
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyBytes(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slots, &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet, 1600);
#else
#line 32
            XPlus_CopyBytes(g_pakProfileScreenState->players[player].slots, &g_pakProfileScreenState->packet, 1600);
#endif
            received = 1;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].profile = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.savedProfile;
#else
#line 34
            g_pakProfileScreenState->players[player].profile = g_pakProfileScreenState->packet.savedProfile;
#endif
            if (pakFormat == N64C_PAKFMT_LEGACY) {
                n64c_pakfmt_players_encode((unsigned char *)packet);
                Note_RewriteNoteData(player, channel, 1608, packet);
                n64c_pakfmt_players_decode((unsigned char *)packet);
            }
        } else {
            Note_DeleteNote(player, channel);
        }
    } else {
        Note_DeleteNote(player, channel);
    }
    if (received == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].back = 2;
#else
#line 42
        g_pakProfileScreenState->players[player].back = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 2;
#else
#line 43
        g_pakProfileScreenState->players[player].state = 2;
#endif
    }
    return received;
}

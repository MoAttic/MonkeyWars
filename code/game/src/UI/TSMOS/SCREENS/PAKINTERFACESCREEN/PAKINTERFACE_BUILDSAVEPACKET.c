#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_BUILDSAVEPACKET.H"

/* Saves panel index of the block g_pakProfileScreenState points to into the 0x640 byte template of the block's save
   packet: the panel's four 400 byte slots are copied in, the panel's profile word becomes the packet's saved profile
   word, and the packet's checksum is Note_Crc32 over the template with 0x640 and 7. */

enum { PACKET_TEMPLATE_BYTES = 1600, PACKET_CRC_SEED = 7 };

extern s32 Note_Crc32(void *, s32, s32);

void PAKInterface_BuildSavePacket(s32 index) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    const struct PakProfilePanelState *panel = &menu->players[index];
    char *recordTemplate = (char *)&menu->packet;

    XPlus_CopyBytes(recordTemplate, (void *)panel->slots, PACKET_TEMPLATE_BYTES);
    menu->packet.savedProfile = panel->profile;
    menu->packet.checksum = Note_Crc32(recordTemplate, PACKET_TEMPLATE_BYTES, PACKET_CRC_SEED);
}

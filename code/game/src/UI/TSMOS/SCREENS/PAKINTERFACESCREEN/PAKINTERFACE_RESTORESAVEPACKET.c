#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_RESTORESAVEPACKET.H"

/* Copies the 0x640-byte template at offset 0x2E28 of the block g_pakProfileScreenState points to into offset
   0x70 of its 2920-byte entry i through XPlus_CopyBytes, then copies the block's word at 0x3468 to
   that entry's word at 0xBBC. */






void PAKInterface_RestoreSavePacket(s32 index) {
    s32 offset = index * 2920;

#if __SIZEOF_POINTER__ > 4
    XPlus_CopyBytes(&(GUEST_PTR(((offset + GUEST_WORD(s32, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)))), PakSavePacketView *))->savePacketStart, &GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet, 1600);
#else
#line 19
    XPlus_CopyBytes(&((PakSavePacketView *)((offset + (s32) g_pakProfileScreenState)))->savePacketStart, &g_pakProfileScreenState->packet, 1600);
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    ((struct IntegerStateBC0 *) ((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + offset))->savedProfile = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->packet.savedProfile;
#else
#line 20
    ((struct IntegerStateBC0 *) ((char *)g_pakProfileScreenState + offset))->savedProfile = g_pakProfileScreenState->packet.savedProfile;
#endif
}

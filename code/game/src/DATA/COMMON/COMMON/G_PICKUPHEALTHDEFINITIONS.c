#include "DATA/COMMON/G_PICKUPHEALTHDEFINITIONS.H"

#include "COMMON/PICKUP_DEFINITIONS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_pickupHealthDefinitions, 32, 192)
".long 0x800D7070,0x000106A5,0x00000000,0x00000002,0x000000C8,g_Pickup_ApplyHealthAddress,0x800D7074,0x000106A6\n"
".long 0x00000000,0x0000000A,0x00000064,g_Pickup_ApplyHealthAddress,0x800D7084,0x000106A7,0x0000012B,0x00000064\n"
".long 0x00000064,g_Pickup_ApplyHealthAddress,0x800D7088,0x000106A8,0x0000012B,0x00000064,0x000000C8,g_Pickup_ApplyHealthAddress\n"
".long 0x800D7074,0x000106B8,0x00000000,0x0000000A,0x00000064,g_Pickup_ApplyHealthAddress,0x800D7078,0x0DE806B9\n"
".long 0x00000000,0x0000000F,0x00000064,g_Pickup_ApplyHealthAddress,0x800D707C,0x0DE806BA,0x00000000,0x00000019\n"
".long 0x00000064,g_Pickup_ApplyHealthAddress,0x800D7080,0x0DF206BB,0x00000000,0x00000032,0x00000064,g_Pickup_ApplyHealthAddress\n"
N64C_ASM_DATA_END);
#else
#line 6
PickupHealthRow g_pickupHealthDefinitions[8] = {
    { 0x800D7070, { 0x06A5, 0x0001, 0x0000, 0x0000 }, { 0x00000002, 0x000000C8, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7074, { 0x06A6, 0x0001, 0x0000, 0x0000 }, { 0x0000000A, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7084, { 0x06A7, 0x0001, 0x012B, 0x0000 }, { 0x00000064, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7088, { 0x06A8, 0x0001, 0x012B, 0x0000 }, { 0x00000064, 0x000000C8, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7074, { 0x06B8, 0x0001, 0x0000, 0x0000 }, { 0x0000000A, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7078, { 0x06B9, 0x0DE8, 0x0000, 0x0000 }, { 0x0000000F, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D707C, { 0x06BA, 0x0DE8, 0x0000, 0x0000 }, { 0x00000019, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
    { 0x800D7080, { 0x06BB, 0x0DF2, 0x0000, 0x0000 }, { 0x00000032, 0x00000064, (unsigned int)g_Pickup_ApplyHealthAddress } },
};
#endif
#line 16
#endif

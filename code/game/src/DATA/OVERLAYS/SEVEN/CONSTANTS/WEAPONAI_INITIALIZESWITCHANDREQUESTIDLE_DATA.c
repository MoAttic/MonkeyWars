#include "DATA/WEAPON_EVENT_TRANSLATION/WEAPONAI_INITIALIZESWITCHANDREQUESTIDLE_DATA.H"

#if defined(VERSION_US_REV1)
unsigned int g_WeaponaiInitializeswitchandrequestidleWords1[7] = {
    0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x800CF298, 0x00000000, 0x00000000,
};

extern char g_weaponPresentationResource1219[];
extern char g_weaponSlot2PresentationUsRev1[];
extern char g_weaponSlot3PresentationUsRev1[];
extern char g_weaponSlot4PresentationUsRev1[];
extern char g_weaponSlot5PresentationUsRev1[];
extern char g_weaponSlot6PresentationUsRev1[];
extern char g_weaponSlot7PresentationUsRev1[];
extern char g_weaponSlot8PresentationUsRev1[];
extern char g_weaponPresentation6_us_rev1[];
extern char g_weaponPresentation1_us_rev1[];
extern char g_weaponPresentation2_us_rev1[];
extern char g_weaponPresentation3_us_rev1[];
extern char g_weaponPresentation4_us_rev1[];
extern char g_weaponPresentation5_us_rev1[];
extern char g_weaponPresentation7_us_rev1[];
extern char g_weaponPresentation8_us_rev1[];
extern char g_weaponPresentationResource1235[];
extern char g_weaponSlot1PresentationUsRev1[];
extern char g_weaponPresentationDescriptor0Rev1[];
extern char g_weaponPresentationDescriptor1Rev1[];
extern char g_weaponPresentationDescriptor2Rev1[];
extern char g_weaponPresentationDescriptor3Rev1[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_WeaponResourceDirectoryWords1[22] = {
    { 0x800CFCECu }, { 0x800CFE0Cu }, { 0x800CFE6Cu }, { 0x800CFECCu }, { 0x800CFF2Cu }, { 0x800CFF8Cu }, { 0x800CFFECu }, { 0x800D004Cu },
    { 0x800D00ACu }, { 0x800D010Cu }, { 0x800D016Cu }, { 0x800D01CCu }, { 0x800D022Cu }, { 0x800D028Cu }, { 0x800D02ECu }, { 0x800D034Cu },
    { 0x800CFD4Cu }, { 0x800CFDACu }, { 0x800D03ACu }, { 0x800D040Cu }, { 0x800D046Cu }, { 0x800D04CCu },
};
#else
#line 30
void * g_WeaponResourceDirectoryWords1[22] = {
    (void *)&g_weaponPresentationResource1219, (void *)&g_weaponSlot2PresentationUsRev1, (void *)&g_weaponSlot3PresentationUsRev1, (void *)&g_weaponSlot4PresentationUsRev1,
    (void *)&g_weaponSlot5PresentationUsRev1, (void *)&g_weaponSlot6PresentationUsRev1, (void *)&g_weaponSlot7PresentationUsRev1, (void *)&g_weaponSlot8PresentationUsRev1,
    (void *)&g_weaponPresentation6_us_rev1, (void *)&g_weaponPresentation1_us_rev1, (void *)&g_weaponPresentation2_us_rev1, (void *)&g_weaponPresentation3_us_rev1,
    (void *)&g_weaponPresentation4_us_rev1, (void *)&g_weaponPresentation5_us_rev1, (void *)&g_weaponPresentation7_us_rev1, (void *)&g_weaponPresentation8_us_rev1,
    (void *)&g_weaponPresentationResource1235, (void *)&g_weaponSlot1PresentationUsRev1, (void *)&g_weaponPresentationDescriptor0Rev1, (void *)&g_weaponPresentationDescriptor1Rev1,
    (void *)&g_weaponPresentationDescriptor2Rev1, (void *)&g_weaponPresentationDescriptor3Rev1,
};
#endif

#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_WeaponaiInitializeswitchandrequestidlePointerWords1, 32, 68)
".long 0x00000000,0x0BEB0BEA,0xFFFF0BEC,0x0BEE0BED,0x0BF00BEF,0x800D720C,0x800D7210,0x800D7214\n"
".long 0x800D7218,0x800D721C,0x800D7220,0x800D7224,0xFFFFFFFF,0x00000001,0x00000001,0x00000000\n"
".long g_Gsky_FloorSurfaceNoOpAddress\n"
N64C_ASM_DATA_END);
#else
#line 39
struct {
    unsigned int w0[1];
    /* g_ammoClassIconIds at +0x04: eight 16-bit ids, read as such. Kept as words they read swapped in pairs on a
     * little-endian host. */
    short ids[8];
    unsigned int w2[12];
} g_WeaponaiInitializeswitchandrequestidlePointerWords1 = {
    {
        0x00000000,
    },
    {
        0x0BEA, 0x0BEB, 0x0BEC, -1, 0x0BED, 0x0BEE, 0x0BEF, 0x0BF0,
    },
    {
        0x800D720C, 0x800D7210, 0x800D7214, 0x800D7218, 0x800D721C, 0x800D7220, 0x800D7224, 0xFFFFFFFF,
        0x00000001, 0x00000001, 0x00000000, (unsigned int)g_Gsky_FloorSurfaceNoOpAddress,
    },
};
#endif
#line 57
#endif

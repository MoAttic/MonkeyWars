#include <stdint.h>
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
void *g_WeaponResourceDirectoryWords1[22] = {
    { 0x800CFCECu }, { 0x800CFE0Cu }, { 0x800CFE6Cu }, { 0x800CFECCu }, { 0x800CFF2Cu }, { 0x800CFF8Cu }, { 0x800CFFECu }, { 0x800D004Cu },
    { 0x800D00ACu }, { 0x800D010Cu }, { 0x800D016Cu }, { 0x800D01CCu }, { 0x800D022Cu }, { 0x800D028Cu }, { 0x800D02ECu }, { 0x800D034Cu },
    { 0x800CFD4Cu }, { 0x800CFDACu }, { 0x800D03ACu }, { 0x800D040Cu }, { 0x800D046Cu }, { 0x800D04CCu },
};

#line 39
struct {
    unsigned int w0[1];
    /* g_ammoClassIconIds at +0x04: eight 16-bit ids, read as such. Kept as words they read swapped in pairs on a
     * little-endian host. */
    short ids[8];
    uintptr_t w2[12];
} g_WeaponaiInitializeswitchandrequestidlePointerWords1 = {
    {
        0x00000000,
    },
    {
        0x0BEA, 0x0BEB, 0x0BEC, -1, 0x0BED, 0x0BEE, 0x0BEF, 0x0BF0,
    },
    {
        0x800D720C, 0x800D7210, 0x800D7214, 0x800D7218, 0x800D721C, 0x800D7220, 0x800D7224, 0xFFFFFFFF,
        0x00000001, 0x00000001, 0x00000000, (uintptr_t)g_Gsky_FloorSurfaceNoOpAddress,
    },
};
#line 57
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammunition tables and the data only units of GAMECORE, SYSTEM, ITEMMENU and ONSCRN, and the
 * status bar scripts. */
#include <stdint.h>
#include <string.h>

#include "test_edges.h"

/* The mover scripts of the two status bars: place at 10, 20 and stop. */
int32_t g_firstStatusBarMoverScript[4] = {1, 10, 20, 6};
int32_t g_secondStatusBarMoverScript[4] = {1, 10, 20, 6};

#define ROW(name) extern unsigned short(name)[]
#define CAPACITY(n) ROW(g_weaponAmmoSlotCapacity##n)
#define COST(n) ROW(g_weaponAmmoResourceCost##n)
#define NEED(a) ROW(g_WeaponRequirementItemId##a##UsRev1)
CAPACITY(15);
CAPACITY(16);
CAPACITY(17);
CAPACITY(18);
CAPACITY(19);
CAPACITY(20);
CAPACITY(21);
CAPACITY(22);
CAPACITY(23);
CAPACITY(24);
CAPACITY(25);
CAPACITY(26);
CAPACITY(27);
CAPACITY(28);
CAPACITY(29);
CAPACITY(30);
CAPACITY(31);
CAPACITY(32);
CAPACITY(33);
CAPACITY(34);
CAPACITY(35);
CAPACITY(36);
CAPACITY(37);
CAPACITY(38);
CAPACITY(39);
CAPACITY(40);
CAPACITY(41);
CAPACITY(42);
CAPACITY(43);
CAPACITY(44);
CAPACITY(45);
CAPACITY(46);
CAPACITY(47);
CAPACITY(48);
CAPACITY(49);
CAPACITY(50);
CAPACITY(51);
CAPACITY(52);
CAPACITY(53);
CAPACITY(54);
CAPACITY(55);
CAPACITY(56);
CAPACITY(57);
CAPACITY(58);
CAPACITY(59);
COST(15);
COST(16);
COST(18);
COST(22);
COST(23);
COST(24);
COST(25);
COST(26);
COST(27);
COST(29);
COST(30);
COST(32);
COST(35);
COST(36);
COST(37);
COST(41);
COST(44);
COST(45);
COST(56);
COST(58);
COST(59);
NEED(D077C);
NEED(D0794);
NEED(D07A4);
NEED(D07AC);
NEED(D07B4);
NEED(D07EC);
NEED(D0804);
NEED(D0814);
NEED(D081C);
NEED(D083C);
NEED(D0844);
NEED(D084C);
NEED(D085C);
NEED(D0864);
NEED(D087C);
NEED(D0884);
NEED(D088C);
NEED(D0894);
NEED(D089C);
NEED(D08A4);
NEED(D08AC);
NEED(D08B4);
NEED(D08BC);
NEED(D08C4);
NEED(D08D4);

#define C(n) g_weaponAmmoSlotCapacity##n
#define K(n) g_weaponAmmoResourceCost##n
#define N(a) g_WeaponRequirementItemId##a##UsRev1

static void ammunition(void) {
    const unsigned short *capacity[] = {
        C(15), C(16), C(17), C(18), C(19), C(20), C(21), C(22), C(23), C(24), C(25), C(26),
        C(27), C(28), C(29), C(30), C(31), C(32), C(33), C(34), C(35), C(36), C(37), C(38),
        C(39), C(40), C(41), C(42), C(43), C(44), C(45), C(46), C(47), C(48), C(49), C(50),
        C(51), C(52), C(53), C(54), C(55), C(56), C(57), C(58), C(59)};
    const unsigned short *items[] = {
        K(15),    K(16),    K(18),    K(22),    K(23),    K(24),    K(25),    K(26),
        K(27),    K(29),    K(30),    K(32),    K(35),    K(36),    K(37),    K(41),
        K(44),    K(45),    K(56),    K(58),    K(59),    N(D077C), N(D0794), N(D07A4),
        N(D07AC), N(D07B4), N(D07EC), N(D0804), N(D0814), N(D081C), N(D083C), N(D0844),
        N(D084C), N(D085C), N(D0864), N(D087C), N(D0884), N(D088C), N(D0894), N(D089C),
        N(D08A4), N(D08AC), N(D08B4), N(D08BC), N(D08C4), N(D08D4)};
    for (size_t i = 0; i < sizeof capacity / sizeof capacity[0]; ++i) {
        Test_Check(capacity[i][0] <= 6, "a capacity row names one of the seven slot classes");
        Test_Check(capacity[i][1] >= 1 && capacity[i][1] <= 200,
                   "a slot holds at least one round and at most 200");
    }
    for (size_t i = 0; i < sizeof items / sizeof items[0]; ++i) {
        Test_Check(items[i][0] != 0, "a cost or requirement row names an item");
        Test_Check(items[i][1] >= 1 && items[i][1] <= 100,
                   "a cost or requirement is at least one and at most 100");
    }
}

extern const char s_systembootdoneText[];
extern const float g_Onscrn1Words1[];
extern const float k_intensityTextureFourAsWord[];
extern const float g_maskedImageTextureCoordinateScaleWordsUsRev1[];
extern const float g_OnScreen_DrawStatusBarsConstantWords[];
extern unsigned char g_GamecoreTrailingBytesBlock2[], g_GamecoreTrailingBytesBlock3[];
extern unsigned char g_SystemTrailingBytes[], g_SystemTrailingBytesBlock2[],
    g_SystemTrailingBytesBlock3[];
extern unsigned char g_ItemmenuTrailingBytes[];

static void constants(void) {
    Test_Check(strcmp(s_systembootdoneText, "systembootdone") == 0, "the boot text is terminated");
    Test_Check(g_Onscrn1Words1[0] == 1.0f && k_intensityTextureFourAsWord[0] == 4.0f &&
                   g_maskedImageTextureCoordinateScaleWordsUsRev1[0] == 4.0f &&
                   g_OnScreen_DrawStatusBarsConstantWords[0] == 0.7f,
               "the on screen constants");
    Test_Check(
        g_GamecoreTrailingBytesBlock2[0] == 0x27 && g_GamecoreTrailingBytesBlock2[11] == 0x54 &&
            g_GamecoreTrailingBytesBlock3[0] == 0x8E && g_GamecoreTrailingBytesBlock3[11] == 0x05,
        "the gamecore regional bytes are whole");
    Test_Check(g_SystemTrailingBytes[0] == 0x8F && g_SystemTrailingBytes[11] == 0x18 &&
                   g_SystemTrailingBytesBlock2[7] == 0x25 &&
                   g_SystemTrailingBytesBlock3[7] == 0x14 && g_ItemmenuTrailingBytes[3] == 0x12,
               "the system and item menu regional bytes are whole");
}

void Test_Data(void) {
    ammunition();
    constants();
}

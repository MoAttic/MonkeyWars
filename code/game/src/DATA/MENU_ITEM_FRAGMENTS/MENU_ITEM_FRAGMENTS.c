#include <stdint.h>
#include "MENU/BUILD/DEFINITION_DATA.H"
#include "MENU/BUILD/DEFINITION_ROWS.H"

/* k_Ovl3EncodedWords_Ovl3.CPP */
#if defined(VERSION_US_REV1)

unsigned int k_Ovl3EncodedWords[3] = {
    0x00000000, 0x00024050, 0x00080000,
};

struct {
    short type1;
    unsigned short reserved021;
    unsigned int flags1;
} g_menuItemFragment1Part2 = {
    0x0001,
    0x0000,
    0x90000000,
};
#endif

/* g_menuItemFragment2_Ovl3.CPP */
#if defined(VERSION_US_REV1)
extern char g_menuPaged_Menu_DrawMenuOptionSprite[];

struct {
    short x1;
    short y1;
    unsigned int rgba1; /* WRONG-SIZE sweep: one word in the oracle (poll 1); was four bytes red1..alpha1 */
    int resource1;
} g_menuItemFragment2 = {
    0x0000,
    0x0000,
    0x01FF0000, /* little-endian reading of bytes 00 00 FF 01: native bytes unchanged */
    0x00000385,
};

#line 37
struct {
    uintptr_t resourceCallback1;
} g_menuItemFragment3 = {
    (uintptr_t)g_menuPaged_Menu_DrawMenuOptionSprite,
};
#line 42

struct {
    uintptr_t callback1;
    uintptr_t initializeCallback1;
    unsigned int parameter1;
    short type1;
    unsigned short reserved021;
    unsigned int flags1;
    short x1;
    short y1;
    unsigned char red1;
    unsigned char green1;
    unsigned char blue1;
    unsigned char alpha1;
} g_menuItemFragment4 = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x0000,
    0x0000,
    0x08000041,
    0x0000,
    0x000A,
    0x00,
    0x00,
    0xFF,
    0x01,
};
#endif

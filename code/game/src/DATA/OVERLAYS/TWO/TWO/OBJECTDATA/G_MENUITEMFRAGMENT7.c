#include "MENU/BUILD/DEFINITION_DATA.H"

#if defined(VERSION_US_REV1)

struct {
    unsigned int flags1;
    unsigned int xy1; /* WRONG-SIZE sweep: one word in the oracle (poll 58959); was short x1, short y1 */
} g_menuItemFragment7 = {
    0x00011001,
    0x00000000,
};
#endif

#include "MENU/BUILD/DEFINITION_DATA.H"

#if defined(VERSION_US_REV1)
extern char g_menuPaged_Snapshot_SelectNote[];
extern char g_menuPaged_Snapshot_UpdateNoteLabel[];
extern char g_menuPaged_Menu_DrawMenuItemLabel[];

struct {
    unsigned char red1;
    unsigned char green1;
    unsigned char blue1;
    unsigned char alpha1;
    int resource1;
} g_menuItemFragment8 = {
    0x00,
    0x00,
    0xFF,
    0x01,
    0x800D771C,
};

#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuItemFragment9, 32, 48)
".long g_menuPaged_Menu_DrawMenuItemLabel,g_menuPaged_Snapshot_UpdateNoteLabel,g_menuPaged_Snapshot_SelectNote,0x00000000,0x00000000,0x00011001,0x00000000,0x01FF0000\n"
".long 0x800D7720,g_menuPaged_Menu_DrawMenuItemLabel,g_menuPaged_Snapshot_UpdateNoteLabel,g_menuPaged_Snapshot_SelectNote\n"
N64C_ASM_DATA_END);
#else
#line 22
struct {
    unsigned int resourceCallback1;
    unsigned int callback1;
    unsigned int initializeCallback1;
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
    int resource1;
    unsigned int resourceCallback2;
    unsigned int callback2;
    unsigned int initializeCallback2;
} g_menuItemFragment9 = {
    (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel,
    (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel,
    (unsigned int)g_menuPaged_Snapshot_SelectNote,
    0x00000000,
    0x0000,
    0x0000,
    0x00011001,
    0x0000,
    0x0000,
    0x00,
    0x00,
    0xFF,
    0x01,
    0x800D7720,
    (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel,
    (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel,
    (unsigned int)g_menuPaged_Snapshot_SelectNote,
};
#endif
#line 59
#endif

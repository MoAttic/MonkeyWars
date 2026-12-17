#include "MENU/BUILD/DEFINITION_DATA.H"

#if defined(VERSION_US_REV1)
extern char g_menuPaged_Snapshot_SelectNote[];
extern char g_menuPaged_Snapshot_UpdateNoteLabel[];
extern char g_menuPaged_Menu_DrawMenuItemLabel[];

#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuItemFragment10, 32, 144)
".long 0x00000000,0x00000000,0x00011001,0x00000000,0x01FF0000,0x800D7724,g_menuPaged_Menu_DrawMenuItemLabel,g_menuPaged_Snapshot_UpdateNoteLabel\n"
".long g_menuPaged_Snapshot_SelectNote,0x00000000,0x00000000,0x00011001,0x00000000,0x01FF0000,0x800D7728,g_menuPaged_Menu_DrawMenuItemLabel\n"
".long g_menuPaged_Snapshot_UpdateNoteLabel,g_menuPaged_Snapshot_SelectNote,0x00000000,0x00000000,0x00011001,0x00000000,0x01FF0000,0x800D772C\n"
".long g_menuPaged_Menu_DrawMenuItemLabel,g_menuPaged_Snapshot_UpdateNoteLabel,g_menuPaged_Snapshot_SelectNote,0x00000000,0x00000000,0x00011001,0x00000000,0x01FF0000\n"
".long 0x800D7730,g_menuPaged_Menu_DrawMenuItemLabel,g_menuPaged_Snapshot_UpdateNoteLabel,g_menuPaged_Snapshot_SelectNote\n"
N64C_ASM_DATA_END);
#else
#line 8
struct {
    unsigned int parameter1;
    struct MenuBuildItemData items1[3];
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
    unsigned int resourceCallback1;
    unsigned int callback1;
    unsigned int initializeCallback1;
} g_menuItemFragment10 = {
    0x00000000,
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7724, (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel, (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel, (unsigned int)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7728, (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel, (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel, (unsigned int)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D772C, (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel, (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel, (unsigned int)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
    },
    0x0000,
    0x0000,
    0x00011001,
    0x0000,
    0x0000,
    0x00,
    0x00,
    0xFF,
    0x01,
    0x800D7730,
    (unsigned int)g_menuPaged_Menu_DrawMenuItemLabel,
    (unsigned int)g_menuPaged_Snapshot_UpdateNoteLabel,
    (unsigned int)g_menuPaged_Snapshot_SelectNote,
};
#endif
#line 45
#endif

#include <stdint.h>
#include "MENU/BUILD/DEFINITION_DATA.H"
#include "MENU/BUILD/DEFINITION_ROWS.H"

#if defined(VERSION_US_REV1)
extern char g_menuPaged_Snapshot_SelectNote[];
extern char g_menuPaged_Snapshot_UpdateNoteLabel[];
extern char g_menuPaged_Menu_DrawMenuItemLabel[];

#line 8
struct {
    unsigned int parameter1;
    MenuBuildItemRow items1[3];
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
    uintptr_t resourceCallback1;
    uintptr_t callback1;
    uintptr_t initializeCallback1;
} g_menuItemFragment10 = {
    0x00000000,
    {
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7724, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7728, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D772C, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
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
    (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel,
    (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel,
    (uintptr_t)g_menuPaged_Snapshot_SelectNote,
};
#line 45
#endif

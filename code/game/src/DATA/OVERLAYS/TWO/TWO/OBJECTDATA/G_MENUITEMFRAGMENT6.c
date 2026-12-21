#include <stdint.h>
#include "MENU/BUILD/DEFINITION_DATA.H"
#include "MENU/BUILD/DEFINITION_ROWS.H"

#if defined(VERSION_US_REV1)
extern char Timer_UpdateOperationChoiceLabel[];
extern char Timer_UpdateOwnerChannelLabel[];
extern char g_menuPaged_Snapshot_SelectNote[];
extern char g_menuPaged_Snapshot_UpdateNoteLabel[];
extern char g_menuPaged_Menu_DrawMenuItemLabel[];

#line 10
struct {
    uintptr_t resourceCallback1;
    uintptr_t callback1;
    uintptr_t initializeCallback1;
    unsigned int parameter1;
    MenuBuildItemRow items1[3];
    short type1;
    unsigned short reserved021;
} g_menuItemFragment6 = {
    (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel,
    (uintptr_t)Timer_UpdateOwnerChannelLabel,
    0x00000000,
    0x00000000,
    {
        { 0x0000, 0x0000, 0x00010041, 0x0000, 0xFFF8, 0x00, 0x00, 0xFF, 0x01, 0x800D7768, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)Timer_UpdateOperationChoiceLabel, 0x00000000, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0006, 0x00, 0x00, 0xFF, 0x01, 0x800D7714, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
        { 0x0000, 0x0000, 0x00011001, 0x0000, 0x0000, 0x00, 0x00, 0xFF, 0x01, 0x800D7718, (uintptr_t)g_menuPaged_Menu_DrawMenuItemLabel, (uintptr_t)g_menuPaged_Snapshot_UpdateNoteLabel, (uintptr_t)g_menuPaged_Snapshot_SelectNote, 0x00000000 },
    },
    0x0000,
    0x0000,
};
#line 31
#endif

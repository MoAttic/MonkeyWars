#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "COMMON/RG.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, s32)
extern int mwui_enable_all_cheats(void);
s32 Menu_UpdateUnlockedOptionLabel(struct MenuOptionLabel *label, s32 optionMask, s32 *enabledText, s32 *disabledText) {
    if ((mwui_enable_all_cheats() ? -1 : g_menuOptionAvailabilityFlags) & optionMask) label->flags |= 0x01000000;
    else label->flags &= 0xFEFFFFFF;
    if (g_gameSettings & optionMask) ((label->text) = (enabledText));
#line 10
    else ((label->text) = (disabledText));
#line 11
    return 0;
}

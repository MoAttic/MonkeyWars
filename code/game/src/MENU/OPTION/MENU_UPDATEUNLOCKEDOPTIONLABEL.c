#include "PORT/STORAGE_VIEW.H"
#include "TYPES.H"
#include "COMMON/RG.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, s32)
#if RAGE_NATIVE_SETTINGS
extern int n64c_enable_all_cheats(void);
#endif
s32 Menu_UpdateUnlockedOptionLabel(struct MenuOptionLabel *label, s32 optionMask, s32 *enabledText, s32 *disabledText) {
#if RAGE_NATIVE_SETTINGS
    if ((n64c_enable_all_cheats() ? -1 : g_menuOptionAvailabilityFlags) & optionMask) label->flags |= 0x01000000;
#else
    if (g_menuOptionAvailabilityFlags & optionMask) label->flags |= 0x01000000;
#endif
    else label->flags &= 0xFEFFFFFF;
#if __SIZEOF_POINTER__ > 4
    if (g_gameSettings & optionMask) GUEST_SET(label->text, enabledText);
#else
#line 9
    if (g_gameSettings & optionMask) label->text = enabledText;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    else GUEST_SET(label->text, disabledText);
#else
#line 10
    else label->text = disabledText;
#endif
#line 11
    return 0;
}

#include "SYSTEM/DEFS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/OPTIONEDITSTATE.H"
#include "MENU/PAK/PAK_FORMATVOLUMESLOTONE.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_GAMESLOT.H"
#include "SYSTEM/DEFS.H"

s32 Pak_FormatVolumeSlotOne(struct Field *field) {
    s32 step = (g_gameSettings.volume[1] - 128) / 8;
    char *text;

    if (step == 0) {
#if __SIZEOF_POINTER__ > 4
        field->text = GUEST_GET(g_volumeOneNeutralLabel, char *);
#else
#line 20
        field->text = g_volumeOneNeutralLabel;
#endif
    } else if (step == 15) {
#if __SIZEOF_POINTER__ > 4
        field->text = GUEST_GET(g_volumeOneMaximumLabel, char *);
#else
#line 22
        field->text = g_volumeOneMaximumLabel;
#endif
    } else if (step == -16) {
#if __SIZEOF_POINTER__ > 4
        field->text = GUEST_GET(g_volumeOneMinimumLabel, char *);
#else
#line 24
        field->text = g_volumeOneMinimumLabel;
#endif
    } else if (step > 0) {
#if __SIZEOF_POINTER__ > 4
        field->text = GUEST_GET(g_volumeOneValueLabel, char *);
#else
#line 26
        field->text = g_volumeOneValueLabel;
#endif
        text = field->text[g_gameSettings.language];
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_volumePositiveStepFormat, step);
    } else {
#if __SIZEOF_POINTER__ > 4
        field->text = GUEST_GET(g_volumeOneValueLabel, char *);
#else
#line 30
        field->text = g_volumeOneValueLabel;
#endif
        text = field->text[g_gameSettings.language];
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_volumeNegativeStepFormat, step);
    }
    return 0;
}
#endif

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
/* Points a field's text at one of g_volumeOneNeutralLabel, g_volumeOneMaximumLabel or g_volumeOneMinimumLabel when the option byte g_soundEffectsVolumeOption measured from 0x80 in steps of eight is zero, fifteen or minus sixteen, and otherwise at g_volumeOneValueLabel with the step formatted into it, returning zero. Adapted from Pak_UpdateThirdVolumeLabel with g_soundEffectsVolumeOption_PakFormatvolumeslotone changed to g_soundEffectsVolumeOption and the text slots g_volumeTwoMinimumLabel..g_volumeTwoValueLabel changed to g_volumeOneMinimumLabel..g_volumeOneValueLabel. */

extern s32 Menu_CountLineChars(struct Field *);

s32 Pak_FormatVolumeSlotOne(struct Field *field) {
    s32 step = (g_gameSettings.volume[1] - 128) / 8;
    char *text;

    if (step == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, &g_volumeOneNeutralLabel);
#else
#line 48
        field->text = &g_volumeOneNeutralLabel;
#endif
#line 49
    } else if (step == 15) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, &g_volumeOneMaximumLabel);
#else
#line 50
        field->text = &g_volumeOneMaximumLabel;
#endif
#line 51
    } else if (step == -16) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, &g_volumeOneMinimumLabel);
#else
#line 52
        field->text = &g_volumeOneMinimumLabel;
#endif
#line 53
    } else if (step > 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, &g_volumeOneValueLabel);
#else
#line 54
        field->text = &g_volumeOneValueLabel;
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
        text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 55
        text = *field->text;
#endif
#line 56
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_pakFormatSpacedInt2, step);
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, &g_volumeOneValueLabel);
#else
#line 58
        field->text = &g_volumeOneValueLabel;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
        text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 59
        text = *field->text;
#endif
#line 60
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_pakFormatSpacedInt3, step);
    }
    return 0;
}
#endif

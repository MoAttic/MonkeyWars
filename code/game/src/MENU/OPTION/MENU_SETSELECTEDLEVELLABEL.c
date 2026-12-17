#include "PORT/STORAGE_VIEW.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32 [])

extern s32 g_selectedLevel0Label;

extern s32 g_selectedLevel1Label;

extern s32 g_selectedLevel2Label;

extern s32 g_selectedLevel3Label;

extern s32 g_selectedLevel4Label;

extern s32 g_selectedLevel5Label;

extern s32 g_selectedLevel7Label;

extern s32 g_selectedLevel6Label;

extern s32 g_selectedLevel8Label;

extern s32 g_selectedLevel9Label;

extern s32 g_selectedLevel10Label;

extern GUEST_FIELD(unsigned char *) g_unlockedLevelResultLabel;

/* Toggles the bits optionMask names in the settings flag word g_gameSettings and returns 0. */
s32 Menu_ToggleGameOptionBits(s32 unused0, s32 optionMask) {
    s32 *flags = g_gameSettings;

    *flags ^= optionMask;
    return 0;
}

s32 Menu_SetSelectedLevelLabel(SelectedLevelLabelItem *label) {
    switch (g_encodedSelectedLevelIndex) {
    default:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_unlockedLevelResultLabel);
#else
#line 43
        label->value = &g_unlockedLevelResultLabel;
#endif
#line 44
        break;
    case 0:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel0Label);
#else
#line 46
        label->value = &g_selectedLevel0Label;
#endif
#line 47
        break;
    case 1:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel1Label);
#else
#line 49
        label->value = &g_selectedLevel1Label;
#endif
#line 50
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel2Label);
#else
#line 52
        label->value = &g_selectedLevel2Label;
#endif
#line 53
        break;
    case 3:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel3Label);
#else
#line 55
        label->value = &g_selectedLevel3Label;
#endif
#line 56
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel4Label);
#else
#line 58
        label->value = &g_selectedLevel4Label;
#endif
#line 59
        break;
    case 5:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel5Label);
#else
#line 61
        label->value = &g_selectedLevel5Label;
#endif
#line 62
        break;
    case 6:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel6Label);
#else
#line 64
        label->value = &g_selectedLevel6Label;
#endif
#line 65
        break;
    case 7:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel7Label);
#else
#line 67
        label->value = &g_selectedLevel7Label;
#endif
#line 68
        break;
    case 8:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel8Label);
#else
#line 70
        label->value = &g_selectedLevel8Label;
#endif
#line 71
        break;
    case 9:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel9Label);
#else
#line 73
        label->value = &g_selectedLevel9Label;
#endif
#line 74
        break;
    case 10:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(label->value, &g_selectedLevel10Label);
#else
#line 76
        label->value = &g_selectedLevel10Label;
#endif
#line 77
        break;
    }
    return 0;
}

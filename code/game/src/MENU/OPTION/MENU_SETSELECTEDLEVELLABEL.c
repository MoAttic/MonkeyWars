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

extern unsigned char * g_unlockedLevelResultLabel;

/* Toggles the bits optionMask names in the settings flag word g_gameSettings and returns 0. */
s32 Menu_ToggleGameOptionBits(s32 unused0, s32 optionMask) {
    s32 *flags = g_gameSettings;

    *flags ^= optionMask;
    return 0;
}

s32 Menu_SetSelectedLevelLabel(SelectedLevelLabelItem *label) {
    switch (g_encodedSelectedLevelIndex) {
    default:
        ((label->value) = (&g_unlockedLevelResultLabel));
#line 44
        break;
    case 0:
        ((label->value) = (&g_selectedLevel0Label));
#line 47
        break;
    case 1:
        ((label->value) = (&g_selectedLevel1Label));
#line 50
        break;
    case 2:
        ((label->value) = (&g_selectedLevel2Label));
#line 53
        break;
    case 3:
        ((label->value) = (&g_selectedLevel3Label));
#line 56
        break;
    case 4:
        ((label->value) = (&g_selectedLevel4Label));
#line 59
        break;
    case 5:
        ((label->value) = (&g_selectedLevel5Label));
#line 62
        break;
    case 6:
        ((label->value) = (&g_selectedLevel6Label));
#line 65
        break;
    case 7:
        ((label->value) = (&g_selectedLevel7Label));
#line 68
        break;
    case 8:
        ((label->value) = (&g_selectedLevel8Label));
#line 71
        break;
    case 9:
        ((label->value) = (&g_selectedLevel9Label));
#line 74
        break;
    case 10:
        ((label->value) = (&g_selectedLevel10Label));
#line 77
        break;
    }
    return 0;
}

#include "COMMON/RECORDRECATCV1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "MENU/PAK_PREVIEW_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_controllerPakSnapshotPayload;
#else
#line 6
extern PakPreview *g_controllerPakSnapshotPayload;
#endif
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK/TIMER_UPDATEOPERATIONCHOICELABEL.H"
#include "SYSTEM/DEFS.H"

extern s32 g_pakUseScannedChannel;









#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_unlockedLevelResultLabel[];
#else
#line 22
extern char *g_unlockedLevelResultLabel[];
#endif


/* Sets g_pakAlternateOptionEnabled to one; Timer_DisableAlternatePrompt clears it. */



/* Points the output record's table at 0x14 at the variant for the display depth at 0x90 of
   g_controllerPakSnapshotPayload: 16 and 32 have their own, 8 and anything else use the default; returns 0. */









#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

/* Formats the word at offset 0x1C of the structure g_controllerPakSnapshotPayload points to, shifted down eight bits,
   into a field's text with the format g_pakFormatInt3_TimerUpdateoperationchoicelabel, three bytes before the length Menu_CountLineChars
   reports, and returns zero. */







extern s32 Menu_CountLineChars(struct Field *);


/* Selects a menu field's label table from the connection mode and the option index. */
s32 Timer_UpdateOperationChoiceLabel(struct Field *field, s16 *option_ptr) {
    s32 option;
    u32 rel;

    option = *option_ptr;
    rel = option - 3;
    if (g_pakProfileLoadActive != 0) {
        if (g_pakProfileLoadMode_de != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_pakProfileLoadProfileChoiceLabels);
#else
#line 65
            field->text = g_pakProfileLoadProfileChoiceLabels;
#endif
#line 66
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_pakProfileLoadSnapshotChoiceLabels);
#else
#line 67
            field->text = g_pakProfileLoadSnapshotChoiceLabels;
#endif
#line 68
        }
        goto done;
    }
    if (g_pakSaveMenuActiveDe != 0) {
        if (rel < 16) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_pakSaveMenuNoteSlotChoiceLabels);
#else
#line 73
            field->text = g_pakSaveMenuNoteSlotChoiceLabels;
#endif
#line 74
            return 0;
        }
        if (option == 21) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_unlockedLevelResultLabel);
#else
#line 77
            field->text = g_unlockedLevelResultLabel;
#endif
#line 78
        } else if (g_pakProfileLoadMode_de != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_pakSaveMenuProfileChoiceLabels);
#else
#line 79
            field->text = g_pakSaveMenuProfileChoiceLabels;
#endif
#line 80
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_pakSaveMenuSnapshotChoiceLabels);
#else
#line 81
            field->text = g_pakSaveMenuSnapshotChoiceLabels;
#endif
#line 82
        }
        goto done;
    }
    if (g_pakUseScannedChannel != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakScannedChannelChoiceLabels);
#else
#line 86
        field->text = g_pakScannedChannelChoiceLabels;
#endif
#line 87
    }
done:
    return 0;
}

s32 Timer_SetManagerHeading(struct MenuLabelPointerView *record) {
    if (g_pakUseScannedChannel != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(record->label, g_pakScannedChannelManagerHeading);
#else
#line 94
        record->label = g_pakScannedChannelManagerHeading;
#endif
#line 95
    }
    return 0;
}

void Timer_EnableAlternatePrompt(void) {
    g_pakAlternateOptionEnabled = 1;
}

void Timer_DisableAlternatePrompt(void) {
    g_pakAlternateOptionEnabled = 0;
}

s32 Timer_UpdateAlternatePromptLabel(struct PakActionLabelView *field) {
    if (g_pakAlternateOptionEnabled != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakNoteLabelSlots);
#else
#line 109
        field->text = g_pakNoteLabelSlots;
#endif
#line 110
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_pakAlternatePromptDefaultLabel);
#else
#line 111
        field->text = g_pakAlternatePromptDefaultLabel;
#endif
#line 112
    }
    return 0;
}

int Timer_UpdatePreviewDepthLabel(MenuLabelPointerView *out) {
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_controllerPakSnapshotPayload, PakPreview *)->depth) {
#else
#line 117
    switch (g_controllerPakSnapshotPayload->depth) {
#endif
    case 8:
    default:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(out->label, &g_pakPreviewDepthEightLabel);
#else
#line 120
        out->label = &g_pakPreviewDepthEightLabel;
#endif
#line 121
        break;
    case 16:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(out->label, &g_pakPreviewDepthSixteenLabel);
#else
#line 123
        out->label = &g_pakPreviewDepthSixteenLabel;
#endif
#line 124
        break;
    case 32:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(out->label, &g_pakPreviewDepthThirtyTwoLabel);
#else
#line 126
        out->label = &g_pakPreviewDepthThirtyTwoLabel;
#endif
#line 127
        break;
    }
    return 0;
}

s32 Timer_FormatPreviewPageCount(struct Field *field) {
#if __SIZEOF_POINTER__ > 4
    s32 value = GUEST_GET(g_controllerPakSnapshotPayload, PakPreview *)->value >> 8;
#else
#line 133
    s32 value = g_controllerPakSnapshotPayload->value >> 8;
#endif
    char *text =
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        field->text[g_languageIndex];
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 138
        *field->text;
#endif
#line 139
#endif

    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 3), g_pakFormatInt3, value);
    return 0;
}

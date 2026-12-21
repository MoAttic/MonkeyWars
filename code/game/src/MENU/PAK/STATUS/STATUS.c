#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/ITEMRECAT24.H"
#include "stddef.h"
#include "MENU/MENU_ACTION_TEXT_TABLES.H"
#include "MENU/PAK/PROFILE_PREVIEW_AND_LINE_TEXT.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"

#if !defined(VERSION_DE)
/* Select the status text and right-align its nonblank characters. */
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
 /* const */
 /* const */
s32 Status_FormatRightAlignedPreviewName(struct Field *item) {
    s8 *outputCursor;
    s8 *unusedTextCursor;
    s32 nameLength;
    s32 clearIndex;
    s32 space;
    s32 copyIndex;
    s8 *clearCursor;
    u8 *nameTail;
    u8 *unusedNameCursor;
    u8 nameCharacter;
    nameLength = 8;
    if (g_pakUseDefaultPreviewLabels != 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        item->text = g_pakDefaultPreviewNameTexts_eu;
#else
        ((item->text) = (&g_pakDefaultPreviewNameText));
#line 34
#endif
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        item->text = g_pakPreviewNameTexts_eu;
#else
        ((item->text) = (&g_pakPreviewNameText));
#line 40
#endif
        nameTail = &g_controllerPakPreviewNameLastCharacter;
        while (*nameTail-- == 32 && nameLength != 0) nameLength--;
        outputCursor = RW_LOCALIZED_TEXT(((char *)(*((void **)(item->text)))), item->text, item->text, g_languageIndex);
#line 44
        outputCursor = outputCursor + (Menu_CountLineChars(item) - 8);
        space = 32;
        clearIndex = 7;
        clearCursor = outputCursor + 7;
        do {
            *clearCursor = space;
            clearIndex -= 1;
            clearCursor -= 1;
        } while (clearIndex >= 0);
        outputCursor = outputCursor + (8 - nameLength);
        copyIndex = 0;
        if (nameLength > 0) {
            do {
                nameCharacter = g_controllerPakPreviewName[copyIndex];
                copyIndex += 1;
                *(u8 *)outputCursor = nameCharacter;
                outputCursor += 1;
            } while (copyIndex < nameLength);
        }
    }
    return 0;
}
#endif

#if defined(VERSION_US) || defined(VERSION_US_REV1)
/* g_pakPreviewNoteType is read through a struct view so the compiler keeps the load behind the preceding store. */
typedef struct { s8 value; } PakModeByte;
extern void *g_pakStatusLabelTemplate, *g_pakDefaultPreviewTypeLabel;
extern void *g_pakDefaultStatusText, *g_pakStatusFiveText, *g_pakStatusThreeText, *g_pakStatusTwoText, *g_pakStatusFourteenText;
/* Select the pak status label and right-align its eleven characters. */
s32 Status_UpdateStatusText(struct Field *item) {
    char *src;
    char *dst;
    s32 i;
    if (g_pakUseDefaultPreviewLabels != 0) {
        ((item->text) = (&g_pakDefaultPreviewTypeLabel));
#line 80
    } else {
        ((item->text) = (&g_pakStatusLabelTemplate));
#line 82
        i = ((PakModeByte *)&g_pakPreviewNoteType)->value;
        switch (i) {
        case 0:
        case 1:
        case 4:
        default:
            src = ((char *)(g_pakDefaultStatusText));
            break;
        case 5:
            src = ((char *)(g_pakStatusFiveText));
            break;
        case 3:
            src = ((char *)(g_pakStatusThreeText));
            break;
        case 2:
            src = ((char *)(g_pakStatusTwoText));
            break;
        case 14:
            src = ((char *)(g_pakStatusFourteenText));
            break;
        }
        dst = ((char *)(*((void **)(item->text))));
#line 104
        dst += Menu_CountLineChars(item) - 11;
        for (i = 0; i < 11; i++) {
            *dst++ = *src++;
        }
    }
    return 0;
}
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */

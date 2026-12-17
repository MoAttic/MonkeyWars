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
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->text, &g_pakDefaultPreviewNameText);
#else
#line 33
        item->text = &g_pakDefaultPreviewNameText;
#endif
#line 34
#endif
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        item->text = g_pakPreviewNameTexts_eu;
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->text, &g_pakPreviewNameText);
#else
#line 39
        item->text = &g_pakPreviewNameText;
#endif
#line 40
#endif
        nameTail = &g_controllerPakPreviewNameLastCharacter;
        while (*nameTail-- == 32 && nameLength != 0) nameLength--;
#if __SIZEOF_POINTER__ > 4
        outputCursor = RW_LOCALIZED_TEXT(GUEST_GET(*GUEST_GET(item->text, N64cGuestPtr *), char *), item->text, item->text, g_languageIndex);
#else
#line 43
        outputCursor = RW_LOCALIZED_TEXT(*item->text, item->text, item->text, g_languageIndex);
#endif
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
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakStatusLabelTemplate, g_pakDefaultPreviewTypeLabel;
#else
#line 71
extern char *g_pakStatusLabelTemplate, *g_pakDefaultPreviewTypeLabel;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultStatusText, g_pakStatusFiveText, g_pakStatusThreeText, g_pakStatusTwoText, g_pakStatusFourteenText;
#else
#line 72
extern char *g_pakDefaultStatusText, *g_pakStatusFiveText, *g_pakStatusThreeText, *g_pakStatusTwoText, *g_pakStatusFourteenText;
#endif
/* Select the pak status label and right-align its eleven characters. */
s32 Status_UpdateStatusText(struct Field *item) {
    char *src;
    char *dst;
    s32 i;
    if (g_pakUseDefaultPreviewLabels != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->text, &g_pakDefaultPreviewTypeLabel);
#else
#line 79
        item->text = &g_pakDefaultPreviewTypeLabel;
#endif
#line 80
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(item->text, &g_pakStatusLabelTemplate);
#else
#line 81
        item->text = &g_pakStatusLabelTemplate;
#endif
#line 82
        i = ((PakModeByte *)&g_pakPreviewNoteType)->value;
        switch (i) {
        case 0:
        case 1:
        case 4:
        default:
#if __SIZEOF_POINTER__ > 4
            src = GUEST_GET(g_pakDefaultStatusText, char *);
#else
#line 88
            src = g_pakDefaultStatusText;
#endif
            break;
        case 5:
#if __SIZEOF_POINTER__ > 4
            src = GUEST_GET(g_pakStatusFiveText, char *);
#else
#line 91
            src = g_pakStatusFiveText;
#endif
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            src = GUEST_GET(g_pakStatusThreeText, char *);
#else
#line 94
            src = g_pakStatusThreeText;
#endif
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            src = GUEST_GET(g_pakStatusTwoText, char *);
#else
#line 97
            src = g_pakStatusTwoText;
#endif
            break;
        case 14:
#if __SIZEOF_POINTER__ > 4
            src = GUEST_GET(g_pakStatusFourteenText, char *);
#else
#line 100
            src = g_pakStatusFourteenText;
#endif
            break;
        }
#if __SIZEOF_POINTER__ > 4
        dst = GUEST_GET(*GUEST_GET(item->text, N64cGuestPtr *), char *);
#else
#line 103
        dst = *item->text;
#endif
#line 104
        dst += Menu_CountLineChars(item) - 11;
        for (i = 0; i < 11; i++) {
            *dst++ = *src++;
        }
    }
    return 0;
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_STATUS_STATUS_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_STATUS_STATUS_C.H"
#endif
#endif
/* end of guest layout checks */

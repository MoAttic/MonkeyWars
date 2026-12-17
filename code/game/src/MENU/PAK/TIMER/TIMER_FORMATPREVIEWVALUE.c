#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "TYPES.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RECORDRECATCV1.H"
#include "SYSTEM/DEFS.H"
#include "MENU/PAK/TIMER.H"

/* Formats the halfword at offset 0x22 of the structure g_controllerPakSnapshotPayload points to into a field's text
   (the current menu language's text in the EU builds) with the format string, two bytes before
   the length Menu_CountLineChars reports, and returns zero. */

struct PreviewTextValue { char pad[0x22]; s16 value; };

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_controllerPakSnapshotPayload;
#else
#line 16
extern struct PreviewTextValue *g_controllerPakSnapshotPayload;
#endif
extern s32 Menu_CountLineChars(struct Field *);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define PREVIEW_VALUE_FORMAT g_pakFormatInt2
#else
#define PREVIEW_VALUE_FORMAT g_pakFormatInt2_TimerFormatpreviewvalue
#endif

s32 Timer_FormatPreviewValue(struct Field *field) {
#if __SIZEOF_POINTER__ > 4
    s32 value = GUEST_GET(g_controllerPakSnapshotPayload, struct PreviewTextValue *)->value;
#else
#line 25
    s32 value = g_controllerPakSnapshotPayload->value;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    char *text = field->text[g_languageIndex];
#else
#if __SIZEOF_POINTER__ > 4
    char *text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 29
    char *text = *field->text;
#endif
#line 30
#endif

    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), PREVIEW_VALUE_FORMAT, value);
    return 0;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_TIMER_TIMER_FORMATPREVIEWVALUE_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_TIMER_TIMER_FORMATPREVIEWVALUE_C.H"
#endif
#endif
/* end of guest layout checks */

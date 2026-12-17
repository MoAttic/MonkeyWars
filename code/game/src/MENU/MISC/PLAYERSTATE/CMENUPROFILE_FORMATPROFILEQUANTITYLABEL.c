#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "TYPES.H"
#include "SYSTEM/DEFS.H"


#include "COMMON/SHARED_MENUSELECTION.H"


#include "COMMON/GAMEPLAY_MOVEMENT.H"


#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/PLAYERSETTINGS.H"

struct Field;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityDefaultLabels[];
#else
#line 18
extern char *g_profileQuantityDefaultLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityFirstChoiceLabels[];
#else
#line 19
extern char *g_profileQuantityFirstChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantitySecondChoiceLabels[];
#else
#line 20
extern char *g_profileQuantitySecondChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityThirdChoiceLabels[];
#else
#line 21
extern char *g_profileQuantityThirdChoiceLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityZeroLabels[];
#else
#line 22
extern char *g_profileQuantityZeroLabels[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityTenLabels[];
#else
#line 23
extern char *g_profileQuantityTenLabels[];
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileQuantityDefaultLabelsEuStorage[];
#else
#line 26
extern char *g_profileQuantityDefaultLabelsEuStorage[];
#endif
#define PROFILE_QUANTITY_DEFAULT_LABELS_EU g_profileQuantityDefaultLabelsEuStorage
#else
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr PROFILE_QUANTITY_DEFAULT_LABELS_EU[];
#else
#line 29
extern char *PROFILE_QUANTITY_DEFAULT_LABELS_EU[];
#endif
#endif
extern char g_profileAlternateQuantityFormat[];
#else
extern char g_profileQuantityFormat[];
#endif
extern s32 Menu_CountLineChars(struct Field *);

s32 CMenuProfile_FormatProfileQuantityLabel(struct Field *field, Shared_MenuHandle *holder) {
#if __SIZEOF_POINTER__ > 4
    s32 value = GUEST_GET(GUEST_GET(holder->owner, struct SharedPlayer *)->views5D8.view5D8_9.profile, struct Shared_Profile *)->quantity;
#else
#line 38
    s32 value = holder->owner->views5D8.view5D8_9.profile->quantity;
#endif
#line 39
    char *text;

    if (value == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_profileQuantityZeroLabels);
#else
#line 42
        field->text = g_profileQuantityZeroLabels;
#endif
#line 43
    } else if (value == 10) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_profileQuantityTenLabels);
#else
#line 44
        field->text = g_profileQuantityTenLabels;
#endif
#line 45
    } else {
#if __SIZEOF_POINTER__ > 4
        switch (GUEST_GET(holder->selection, Shared_MenuSelection *)->index) {
#else
#line 46
        switch (holder->selection->index) {
#endif
#line 47
        case 0:
        default:
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            field->text = PROFILE_QUANTITY_DEFAULT_LABELS_EU;
#else
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_profileQuantityDefaultLabels);
#else
#line 52
            field->text = g_profileQuantityDefaultLabels;
#endif
#line 53
#endif
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_profileQuantityFirstChoiceLabels);
#else
#line 56
            field->text = g_profileQuantityFirstChoiceLabels;
#endif
#line 57
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_profileQuantitySecondChoiceLabels);
#else
#line 59
            field->text = g_profileQuantitySecondChoiceLabels;
#endif
#line 60
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(field->text, g_profileQuantityThirdChoiceLabels);
#else
#line 62
            field->text = g_profileQuantityThirdChoiceLabels;
#endif
#line 63
            break;
        }
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        text = field->text[g_languageIndex];
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_profileAlternateQuantityFormat, value);
#else
#if __SIZEOF_POINTER__ > 4
        text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 69
        text = *field->text;
#endif
#line 70
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_profileQuantityFormat, value);
#endif
    }
    return 0;
}

#include "include_asm.h"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "TYPES.H"
#include "SYSTEM/DEFS.H"


#include "COMMON/SHARED_MENUSELECTION.H"


#include "COMMON/GAMEPLAY_MOVEMENT.H"


#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/PLAYERSETTINGS.H"

struct Field;

extern void *g_profileQuantityDefaultLabels[];
extern void *g_profileQuantityFirstChoiceLabels[];
extern void *g_profileQuantitySecondChoiceLabels[];
extern void *g_profileQuantityThirdChoiceLabels[];
extern void *g_profileQuantityZeroLabels[];
extern void *g_profileQuantityTenLabels[];
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU_X)
extern void *g_profileQuantityDefaultLabelsEuStorage[];
#define PROFILE_QUANTITY_DEFAULT_LABELS_EU g_profileQuantityDefaultLabelsEuStorage
#else
extern void *PROFILE_QUANTITY_DEFAULT_LABELS_EU[];
#endif
extern char g_profileAlternateQuantityFormat[];
#else
extern char g_profileQuantityFormat[];
#endif
extern s32 Menu_CountLineChars(struct Field *);

s32 CMenuProfile_FormatProfileQuantityLabel(struct Field *field, Shared_MenuHandle *holder) {
    s32 value = ((Shared_PlayerSettingsRecord *)(((struct SharedPlayer *)(holder->owner))->record))->selection;
#line 39
    char *text;

    if (value == 0) {
        ((field->text) = (g_profileQuantityZeroLabels));
#line 43
    } else if (value == 10) {
        ((field->text) = (g_profileQuantityTenLabels));
#line 45
    } else {
        switch (((Shared_MenuSelection *)(holder->selection))->index) {
#line 47
        case 0:
        default:
#if defined(VERSION_EU) || defined(VERSION_EU_X)
            field->text = PROFILE_QUANTITY_DEFAULT_LABELS_EU;
#else
            ((field->text) = (g_profileQuantityDefaultLabels));
#line 53
#endif
            break;
        case 1:
            ((field->text) = (g_profileQuantityFirstChoiceLabels));
#line 57
            break;
        case 2:
            ((field->text) = (g_profileQuantitySecondChoiceLabels));
#line 60
            break;
        case 3:
            ((field->text) = (g_profileQuantityThirdChoiceLabels));
#line 63
            break;
        }
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        text = field->text[g_languageIndex];
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_profileAlternateQuantityFormat, value);
#else
        text = ((char *)(*((void **)(field->text))));
#line 70
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 2), g_profileQuantityFormat, value);
#endif
    }
    return 0;
}

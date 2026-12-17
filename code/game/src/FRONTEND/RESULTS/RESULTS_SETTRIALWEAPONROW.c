#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"

/* Finds a menu item identifier in three selection tables, falling back to the first item of the second table. */
extern unsigned int g_loadoutWeaponItems[32];
#define g_loadoutWeaponItems STORAGE_VIEW(g_loadoutWeaponItems, int [])

extern unsigned char g_loadoutColumnOneItems[];
#define g_loadoutColumnOneItems STORAGE_VIEW(g_loadoutColumnOneItems, int [])

extern unsigned char g_loadoutColumnFourItems[];
#define g_loadoutColumnFourItems STORAGE_VIEW(g_loadoutColumnFourItems, int [])

void Results_SetTrialWeaponRow(u32 row, s32 weaponId, s32 amount) {
    s32 id;
    MenuWidget *element;
    MenuWidget *field;
    s32 value;

    switch (row) {
    case 0:
        id = 479 + ID_SHIFT;
        if (amount == 0) {
            id = 329 + OPTION_SHIFT;
        }
        break;
    case 1:
        id = 480 + ID_SHIFT;
        if (amount == 0) {
            id = 332 + OPTION_SHIFT;
        }
        break;
    case 2:
        id = 481 + ID_SHIFT;
        if (amount == 0) {
            id = 333 + OPTION_SHIFT;
        }
        break;
    case 3:
        id = 482 + ID_SHIFT;
        if (amount == 0) {
            id = 334 + OPTION_SHIFT;
        }
        break;
    case 4:
        id = 483 + ID_SHIFT;
        if (amount == 0) {
            id = 335 + OPTION_SHIFT;
        }
        break;
    default:
        id = 329 + OPTION_SHIFT;
        break;
    }
    /* the hub's Item view shares the MenuWidget prefix; this unit reads alpha and value through it */
#if __SIZEOF_POINTER__ > 4
    element = (MenuWidget *) Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_trialCatalogueScreen, ResultsOptionsScreen *)->root, void *), id);
#else
#line 56
    element = (MenuWidget *) Node_FindWidgetByResourceId(g_trialCatalogueScreen->root, id);
#endif
#line 57
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(element, 331 + OPTION_SHIFT), 0);
    value = Results_GetWeaponIconValue(weaponId);
    field = (MenuWidget *) Node_FindWidgetByResourceId(element, 330 + OPTION_SHIFT);
    field->alpha = 100;
    field->value = value;
}

int Results_GetWeaponIconValue(int id) {
 int i;
 for(i=0;i<8;i++) if(g_loadoutWeaponIds[i*4]==id) return g_loadoutWeaponItems[i*4];
 for(i=0;i<4;i++) if(g_trialBonusWeaponIds[i*4]==id) return g_loadoutColumnOneItems[i*4];
 for(i=0;i<3;i++) if(g_trialSpecialWeaponIds[i*4]==id) return g_loadoutColumnFourItems[i*4];
 return g_loadoutColumnOneItems[0];
}

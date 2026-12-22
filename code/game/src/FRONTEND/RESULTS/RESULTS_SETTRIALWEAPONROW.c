#include "include_asm.h"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_GETWEAPONICONVALUE.H"
#include "COMMON/RUNTIME_GLOBALS.H"

/* Finds a menu item identifier in three selection tables, falling back to the first item of the second table. */



int Results_GetWeaponIconValue(int id) {
 int i;
 for(i=0;i<8;i++) if(g_loadoutWeaponItems[i].kind==id) return g_loadoutWeaponItems[i].item;
 for(i=0;i<4;i++) if(g_loadoutColumnOneItems[i].kind==id) return g_loadoutColumnOneItems[i].item;
 for(i=0;i<3;i++) if(g_loadoutColumnFourItems[i].kind==id) return g_loadoutColumnFourItems[i].item;
 return g_loadoutColumnOneItems[0].item;
}

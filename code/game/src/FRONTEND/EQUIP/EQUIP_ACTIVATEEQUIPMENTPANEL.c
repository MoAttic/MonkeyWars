#include "PORT/STORAGE_VIEW.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/MENU_IMAGE.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
#include "COMMON/PLAYERPROFILES.H"

/* Moves player p's column cursor on the screen g_equipmentAndResultsScreen: fades the shown item of the current
   column (g_equipmentSecondaryWidgetIds[p][column]) to alpha 0x23, calls Widget_SetWidgetFlag08_EquipActivateequipmentpanel(0) on the item g_equipmentPrimaryWidgetIds[p][column]
   unless the column is 5, then steps the column back for direction 1 (0 wraps to 5, and in mode 1
   at 0x4D4 anything above 2 becomes 2) or forward otherwise (5 wraps to 0, and in mode 1 anything
   past 2 becomes 5), and redraws through Frontend_SelectEquipmentColumn. */











extern struct StateFlags g_equipmentPrimaryWidgetIds[][19];

extern void Widget_SetWidgetFlag08(void *, s32);
extern void *g_equipmentAndResultsScreen;


typedef struct EquipEntry {
    s32 item;
    s32 resource;
    s32 kind;
    void *label;
} EquipEntry;
extern unsigned int g_loadoutWeaponItems[32];
#define g_loadoutWeaponItems STORAGE_VIEW(g_loadoutWeaponItems, EquipEntry [])

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, HudStatusShared_Settings)


extern s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex);

/* Enters player p's loadout panel on the screen g_equipmentAndResultsScreen: marks the entry open, hides the panel
   item g_equipmentPanelWidgetIds[p][0], then by the entry's mode at 0x4D4 either hides column item
   g_equipmentOptionWidgetIds[p][5] and fades label g_equipmentSecondaryWidgetIds[p][5] to alpha 0x23 (mode 0), or for each of the
   3 (mode 1) or 6 (mode 2 and any other) columns hides g_equipmentOptionWidgetIds[p][c], fades g_equipmentSecondaryWidgetIds[p][c]
   to 0x23 and redraws the column through Equip_ShowEquipChoice with the entry's value; mode 1 then also
   hides column 5's item, fades its label and hides the entry's item. Finally it hides the five
   g_equipmentPrimaryWidgetIds[p] items at alpha 0x37 and shows the selected column's label at alpha 0x96 through
   Widget_SetWidgetFlag40_EquipActivateequipmentpanel. */











void Equip_MoveEquipmentColumn(s32 player, s32 direction) {
    MenuWidget *item;
    s32 column;

    column = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].selection;
    item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][column].value);
#line 74
    Widget_SetWidgetFlag40(item, 0);
    item->alpha = 35;
    if (column != 5) {
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentPrimaryWidgetIds[player][column].value), 0);
#line 78
    }
    if (direction == 1) {
        if (column == 0) {
            column = 5;
        } else {
            column--;
            if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode == 1 && column >= 3) {
                column = 2;
            }
        }
    } else {
        if (column == 5) {
            column = 0;
        } else {
            column++;
            if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode == 1 && column >= 3) {
                column = 5;
            }
        }
    }
    Frontend_SelectEquipmentColumn(player, column);
}
/* Puts player p's column cursor on the given column in one step, as the pointer asks. It leaves the current column the
   way Equip_MoveEquipmentColumn does and selects the target through Frontend_SelectEquipmentColumn. */
void Equip_SelectEquipmentColumn(s32 player, s32 column) {
    FourPlayerResultsScreen *screen = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen));
    void *window = ((void *)(screen->window));
    const s32 current = screen->panels[player].selection;
    MenuWidget *item = Node_FindWidgetByResourceId(window, g_equipmentSecondaryWidgetIds[player][current].value);
    Widget_SetWidgetFlag40(item, 0);
    item->alpha = 35;
    if (current != 5)
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(window, g_equipmentPrimaryWidgetIds[player][current].value), 0);
    Frontend_SelectEquipmentColumn(player, column);
}
#line 142

/* Step an equipment choice, rejecting duplicates and the locked item 15. */
void Equip_CycleEquipmentChoice(s32 player, s32 step) {
    s32 count;
    s32 low;
    s32 high;
    s32 category;
    s32 value;
    s32 valid;
    s32 i;

    if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode == 2) {
        count = 0;
        low = 0;
        high = 0;
        category = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].selection;
        switch (category) {
        case 0:
        case 1:
            count = 4;
            low = 0;
            high = 1;
            break;
        case 2:
        case 3:
            count = 8;
            low = 2;
            high = 3;
            break;
        case 4:
            count = 3;
            low = 4;
            high = 4;
            break;
        case 5:
            return;
        }
        value = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[category];
        value += step;
        do {
            if (value >= count) {
                value = 0;
            }
            if (value < 0) {
                value = count - 1;
            }
            valid = 1;
            for (i = low; i < high + 1; i++) {
                if (valid != 1) {
                    break;
                }
                if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[i] == value) {
                    value += step;
                    valid = 0;
                }
            }
            if (valid == 1 && (category == 2 || category == 3) &&
                g_loadoutWeaponItems[value].kind == 15 &&
                !(g_gameSettings.flags & 0x10000000) &&
                !Player_HasProfileUnlockFlag(((u8 *)(((uintptr_t)(&g_localPlayerProfiles[player])))), 15)) {
#line 160
                value += step;
                valid = 0;
            }
        } while (!valid);
        Equip_ShowEquipChoice(player, category, value);
        ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[category] = value;
    }
}

void Equip_ActivateEquipmentPanel(s32 player) {
    MenuWidget *item;
    s32 i;

    ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].state = 1;
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentPanelWidgetIds[player][0].value), 0);
#line 175
    switch (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode) {
    case 0:
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentOptionWidgetIds[player][5].value), 0);
#line 178
        item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][5].value);
#line 179
        Widget_SetWidgetFlag08(item, 1);
        item->alpha = 35;
        break;
    case 1:
        for (i = 0; i < 3; i++) {
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentOptionWidgetIds[player][i].value), 0);
#line 185
            item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][i].value);
#line 186
            Widget_SetWidgetFlag08(item, 1);
            item->alpha = 35;
            Equip_ShowEquipChoice(player, i, ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[i]);
        }
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentOptionWidgetIds[player][5].value), 0);
#line 191
        item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][5].value);
#line 192
        Widget_SetWidgetFlag08(item, 1);
        item->alpha = 35;
        Widget_SetWidgetFlag08(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item)), 0);
#line 195
        break;
    case 2:
    default:
        for (i = 0; i < 6; i++) {
            Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentOptionWidgetIds[player][i].value), 0);
#line 200
            item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][i].value);
#line 201
            Widget_SetWidgetFlag08(item, 1);
            item->alpha = 35;
            Equip_ShowEquipChoice(player, i, ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[i]);
        }
        break;
    }
    for (i = 0; i < 5; i++) {
        item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentPrimaryWidgetIds[player][i].value);
#line 209
        Widget_SetWidgetFlag08(item, 0);
        item->alpha = 55;
    }
    item = Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)),
#line 213
                         g_equipmentSecondaryWidgetIds[player][((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].selection].value);
    Widget_SetWidgetFlag40(item, 1);
    item->alpha = 150;
}

/* Redraws player p's equipment row for the chosen column: shows the panel item, picks the column's
   table (mode 1: columns 0/1/2 -> g_loadoutColumnOneItems/g_loadoutWeaponItems/g_loadoutColumnFourItems; otherwise 0-1, 2-3, 4), writes
   the choice's item into the column widget's kind-3 child, sets the badge and the panel label (per
   language on EU); column 5 or out of range clears the badge and hides the item. */
extern unsigned char g_loadoutColumnOneItems[];
#define g_loadoutColumnOneItems STORAGE_VIEW(g_loadoutColumnOneItems, EquipEntry [])
extern unsigned char g_loadoutColumnFourItems[];
#define g_loadoutColumnFourItems STORAGE_VIEW(g_loadoutColumnFourItems, EquipEntry [])
extern void Model_SetPreviewModel(void *, s32);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif
void Equip_ShowEquipChoice(s32 player, s32 category, s32 choice)
{
    EquipEntry *table;
    MenuWidget *node;
    s32 found;

    if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode == 0) {
        return;
    }
    Widget_SetWidgetFlag08(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item)), 1);
#line 237
    if (((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].mode == 1) {
        switch (category) {
        case 0:
            table = g_loadoutColumnOneItems;
            break;
        case 1:
            table = g_loadoutWeaponItems;
            break;
        case 2:
            table = g_loadoutColumnFourItems;
            break;
        default:
            Model_SetPreviewModel(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->badges[player], 0);
            Widget_SetWidgetFlag08(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item)), 0);
#line 251
            return;
        }
    } else {
        switch (category) {
        case 0:
        case 1:
            table = g_loadoutColumnOneItems;
            break;
        case 2:
        case 3:
            table = g_loadoutWeaponItems;
            break;
        case 4:
            table = g_loadoutColumnFourItems;
            break;
        case 5:
        default:
            Model_SetPreviewModel(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->badges[player], 0);
            Widget_SetWidgetFlag08(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item)), 0);
#line 270
            return;
        }
    }
    if (table) {
        node = ((MenuWidget *)(Node_FindWidgetByResourceId(((void *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->window)), g_equipmentSecondaryWidgetIds[player][category].value)->child));
#line 275
        found = 0;
        do {
            if (node->kind == 3) {
                node->value = table[choice].item;
                found = 1;
            } else {
                node = ((MenuWidget *)(node->sibling));
#line 282
            }
        } while (!found);
        Model_SetPreviewModel(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->badges[player], table[choice].resource);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item->word38 = table[choice].label[g_languageIndex];
#else
        ((MenuWidget *)(((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].item))->word38 = *((s32 *)(table[choice].label));
#line 289
#endif
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */

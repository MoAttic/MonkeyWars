#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/MENU_IMAGE.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "COMMON/PLAYERPROFILES.H"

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

extern unsigned char g_loadoutColumnOneItems[];
#define g_loadoutColumnOneItems STORAGE_VIEW(g_loadoutColumnOneItems, EquipEntry [])
extern unsigned char g_loadoutColumnFourItems[];
#define g_loadoutColumnFourItems STORAGE_VIEW(g_loadoutColumnFourItems, EquipEntry [])
extern void Model_SetPreviewModel(void *, s32);

/**
 * Puts a player's column cursor on a column and shows that column's current choice.
 * @param player Player slot.
 * @param column Column to select.
 */
void Equip_SelectEquipmentColumn(s32 player, s32 column) {
    FourPlayerResultsScreen *screen = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen));

    screen->panels[player].selection = column;
    Equip_ShowEquipChoice(player, column, screen->panels[player].values[column]);
}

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
                value += step;
                valid = 0;
            }
        } while (!valid);
        Equip_ShowEquipChoice(player, category, value);
        ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen))->panels[player].values[category] = value;
    }
}

/**
 * Shows the badge model of a player's chosen equipment. The scene owns the labels.
 * @param player Player slot.
 * @param category Equipment column.
 * @param choice Index of the chosen entry in the column table.
 */
void Equip_ShowEquipChoice(s32 player, s32 category, s32 choice) {
    EquipEntry *table;
    FourPlayerResultsScreen *screen = ((FourPlayerResultsScreen *)(g_equipmentAndResultsScreen));

    if (screen->panels[player].mode == 0) {
        return;
    }
    if (screen->panels[player].mode == 1) {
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
            Model_SetPreviewModel(screen->badges[player], 0);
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
        default:
            Model_SetPreviewModel(screen->badges[player], 0);
            return;
        }
    }
    Model_SetPreviewModel(screen->badges[player], table[choice].resource);
}

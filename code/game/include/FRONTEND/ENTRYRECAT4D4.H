#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_ENTRYRECAT4D4_H
#define FRONTEND_ENTRYRECAT4D4_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/LABEL.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "ui/screens/select_corners.h"
/* One player panel of the equipment screen: the model preview, then the panel state and its selection. */
typedef struct EquipmentPanel {
    ModelPreview preview;
    s32 state;
    s32 selection;
    s32 values[6];
    void *item;
    s32 mode;
    double blink; /* the seconds left of the blink of a player who just pressed OK (ui/preview_blink.h) */
} EquipmentPanel;
/* The one record behind g_equipmentAndResultsScreen. */
typedef struct EquipmentScreen {
    void *window;
    void *menu;
    EquipmentPanel panels[SELECT_HANDS];
    void *leftArrow;
    s32 leftStep;
    void *rightArrow;
    s32 rightStep;
    s32 state;
    int timer;
    void *resource;
    void *message;
    int next;
    char badges[SELECT_HANDS][0xC0];
    double ready; /* the seconds since the last player pressed OK */
} EquipmentScreen;
extern EquipmentScreen *g_equipmentAndResultsScreen;





struct ResourceSmpFlickerCreateFlickerWidget;






extern void Equip_ApplySelectedPlayerLoadouts(void);

struct Shared_PlayerSettingsRecord;

/** Item columns of the free rack: the melee weapon, two of the first item table, two of the weapon table and one of the fourth. A
 * Trials run numbers the slots of its weapons in the same order. */
enum { EQUIP_MELEE_COLUMN = 0, EQUIP_FIRST_GUN = 1, EQUIP_GUN_COLUMNS = 5, EQUIP_ITEM_COLUMNS = EQUIP_FIRST_GUN + EQUIP_GUN_COLUMNS };

/** Guns of the three tables of the free rack together. */
enum { EQUIP_ITEMS = 15 };

/** An item of a column of the loadout page: a weapon of the cartridge or of a pack. */
typedef struct EquipItem {
    s32 badge;         /* its picture (ui/weapon_icon.h): an archive record, that of the Warhammer or the number of a pack weapon */
    s32 resource;      /* its turning model, 0 for a pack weapon */
    s32 weapon;        /* its weapon number */
    const char *label; /* its name */
} EquipItem;

/**
 * Counts the items a column of the free rack turns through: its table, then the open pack weapons of its keys, group by group.
 * @param column 0 to EQUIP_ITEM_COLUMNS - 1.
 * @return The count, 0 for another column.
 */
s32 Equip_ItemCount(s32 column);

/**
 * Finds an item of a column of the free rack.
 * @param column 0 to EQUIP_ITEM_COLUMNS - 1.
 * @param value Its place in the column.
 * @param item Receives it.
 * @return False for a place outside the column.
 */
bool Equip_ItemAt(s32 column, s32 value, EquipItem *item);

/**
 * Finds the pack weapon under the cursor of a player on the loadout page.
 * @param player Player slot below SELECT_HANDS.
 * @return Its weapon number, or -1.
 */
s32 Equip_PackWeaponShown(s32 player);

/**
 * Counts the open pack weapons a drawn rack may take, of all keys of a loadout.
 * @return The count.
 */
int Equip_PackWeapons(void);

/**
 * Gives a seat the weapons of a rack: only the chosen items are owned, each at the level of its column. The Warhammer has level 0
 * unless the melee column holds a pack weapon, which takes its place.
 * @param record Settings of the seat.
 * @param values Entry of each column in its table. A value that names no entry adds nothing.
 */
void Equip_ArmRecord(struct Shared_PlayerSettingsRecord *record, const s32 values[EQUIP_ITEM_COLUMNS]);

struct EquipEntry;

/**
 * Finds an item of a column of the free rack.
 * @param column The column, 0 to EQUIP_ITEM_COLUMNS minus one.
 * @param entry Its place in the table of the column.
 * @return The item, or nullptr for an entry outside the table, which is a free slot.
 */
const struct EquipEntry *Equip_ColumnItem(s32 column, s32 entry);

/**
 * Finds the place of a weapon in the table of a column.
 * @param column The column, 0 to EQUIP_ITEM_COLUMNS minus one.
 * @param weapon The weapon id.
 * @return The entry, or -1 for a weapon the column does not hold.
 */
s32 Equip_ColumnEntry(s32 column, s32 weapon);

/**
 * Gives a seat drawn weapons, any item on any key: only the drawn items are owned, each at the level of the column it
 * stands for, and item 0 at level 0. The first one is in hand when the match starts. The record is marked as holding a
 * drawn rack, so every spawn brings ammunition for it; any other way of arming a seat clears the mark.
 * @param record Settings of the seat.
 * @param items Places from 0, counted through the first item table, the weapon table, the fourth table and the open pack
 * weapons of each column, in that order. A place outside them adds nothing.
 */
void Equip_ArmDrawn(struct Shared_PlayerSettingsRecord *record, const s32 items[EQUIP_GUN_COLUMNS]);

/**
 * Tells whether a character keeps its own weapons and turns no column.
 * @param character Character number.
 * @return True for the three characters with a fixed loadout.
 */
static inline bool Equip_IsFixed(s32 character) {
    return character == 14 || character == 17 || character == 18;
}

/** States of a player's loadout panel. */
enum { EQUIP_PANEL_EMPTY = 0, EQUIP_PANEL_CHOOSING = 1, EQUIP_PANEL_CONFIRMED = 2 };

/**
 * Finds whose turn it is on the loadout page. The players choose one after another, the lowest one who still chooses first.
 * @param screen The page.
 * @return The player slot, or SELECT_NOBODY once every seated player confirmed.
 */
static inline int Equip_TurnPlayer(const EquipmentScreen *screen) {
    for (int player = 0; player < SELECT_HANDS; player++) {
        if (screen->panels[player].state == EQUIP_PANEL_CHOOSING) {
            return player;
        }
    }
    return SELECT_NOBODY;
}

/**
 * Finds the player whose rack a corner of the loadout page shows.
 * @param screen The page.
 * @param corner The corner, 0 to SELECT_CORNERS minus one.
 * @return The player slot.
 */
static inline int Equip_CornerPlayer(const EquipmentScreen *screen, int corner) {
    const bool shown = screen->panels[corner + SELECT_CORNERS].state == EQUIP_PANEL_CONFIRMED ||
                       Equip_TurnPlayer(screen) == corner + SELECT_CORNERS;
    return SelectCorner_Rack(corner, screen->panels[corner].state == EQUIP_PANEL_CHOOSING, shown);
}

/**
 * Finds the weapon of a player whose character has a fixed kit: the one the character has by its body (Weapon_BuiltIn), else the
 * first one past the Warhammer the record owns.
 * @param player Player slot below SELECT_HANDS.
 * @param item Receives its turning model and its name. The badge is 0, since a fixed rack shows no tile.
 * @return False for a character with neither, or with a weapon the loadout page cannot show.
 */
bool Equip_FixedItem(s32 player, EquipItem *item);

/** Modes of a player's loadout panel: the loadout of the character stands as it is, or every column turns. */
enum { EQUIP_MODE_FIXED = 0, EQUIP_MODE_FREE = 2 };

/**
 * Creates the loadout state of the players the match roster seats, each starting from the weapons of the character.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM, or MOTECH_ERR_NOT_FOUND when the world lacks a seated character.
 */
int Equip_BeginSelection(void);

/** Releases the loadout state. */
void Equip_EndSelection(void);

/**
 * Tells whether a player still chooses a loadout.
 * @param player Player slot below SELECT_HANDS.
 * @return True for a seated player who has not confirmed.
 */
bool Equip_PlayerIsChoosing(s32 player);

/**
 * Confirms a player's loadout, whose window blinks. G_EquipReadyStep leaves the page after the last one.
 * @param player Player slot below SELECT_HANDS.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a player who is not choosing or a play mode with no loadout page.
 */
int Equip_ConfirmSelection(s32 player);

/**
 * Takes back the loadout a player confirmed. The other players keep theirs.
 * @param player Player slot below SELECT_HANDS.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who has not confirmed.
 */
int Equip_ReopenSelection(s32 player);

/**
 * Gives the rack of a player who chooses its first weapons back: the weapons of the character, and in a Trials run the rack the
 * run carries. A fixed kit stays as it is.
 * @param player Player slot below SELECT_HANDS.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who does not choose.
 */
int Equip_ResetSelection(s32 player);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

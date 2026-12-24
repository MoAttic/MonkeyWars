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
/* One player panel of the equipment screen: the model preview, then the panel state and its selection. */
typedef struct EquipmentPanel {
    ModelPreview preview;
    s32 state;
    s32 selection;
    s32 values[6];
    void *item;
    s32 mode;
} EquipmentPanel;
/* The one record behind g_equipmentAndResultsScreen. */
typedef struct EquipmentScreen {
    void *window;
    void *menu;
    EquipmentPanel panels[4];
    void *leftArrow;
    s32 leftStep;
    void *rightArrow;
    s32 rightStep;
    s32 state;
    int timer;
    void *resource;
    void *message;
    int next;
    char badges[4][0xC0];
} EquipmentScreen;
extern EquipmentScreen *g_equipmentAndResultsScreen;





struct ResourceSmpFlickerCreateFlickerWidget;






extern void Equip_ApplySelectedPlayerLoadouts(void);

/** States of a player's loadout panel. */
enum { EQUIP_PANEL_EMPTY = 0, EQUIP_PANEL_CHOOSING = 1, EQUIP_PANEL_CONFIRMED = 2 };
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
 * @param player Player slot 0 to 3.
 * @return True for a seated player who has not confirmed.
 */
bool Equip_PlayerIsChoosing(s32 player);

/**
 * Confirms a player's loadout. The last confirm writes every loadout to the match and opens the page that follows.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a player who is not choosing or a play mode with no loadout page.
 */
int Equip_ConfirmSelection(s32 player);

/**
 * Takes back the loadout a player confirmed. The other players keep theirs.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who has not confirmed.
 */
int Equip_ReopenSelection(s32 player);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

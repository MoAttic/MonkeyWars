#ifndef FRONTEND_EQUIP_ACTIVATEEQUIPMENTPANEL_H
#define FRONTEND_EQUIP_ACTIVATEEQUIPMENTPANEL_H
#include "FRONTEND/ENTRYRECAT4D4.H"
extern void Equip_ShowEquipChoice(s32, s32, s32);
extern void Equip_CycleEquipmentChoice(s32, s32);

#include "TYPES.H"
void Equip_SelectEquipmentColumn(s32 player, s32 column);

/**
 * Tells whether a column can turn to another item. An empty one that cannot stays empty, whatever is pressed.
 * @param player Player slot.
 * @param column Equipment column.
 * @return True when the player may take an item there that no paired column holds.
 */
bool Equip_ColumnTurns(s32 player, s32 column);
#endif

#ifndef FRONTEND_PREVIEW_PREVIEW_H
#define FRONTEND_PREVIEW_PREVIEW_H
#include <stdbool.h>
#include <stdint.h>
#include "COMMON/VECTOR3.H"
#include "COMMON/OBJECTRECAT28.H"
#include "ui/mwui_menu.h"

struct MenuModelItem;

CVector3 Frontend_GetPreviewRotation(struct MenuModelItem *object);
CVector3 Frontend_GetPreviewRotationSpeed(struct MenuModelItem *object);
void Preview_DrawMenuModelItem(MenuModelItem *item);
void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t packKey, int32_t face);
/**
 * Finds the room a menu model turns in, on the page it was last drawn on. It is the same whatever way the model has turned.
 * @param item The model item, which names a model of the world.
 * @param out Receives its box as shares of the target, which may reach past it. A refusal leaves it unchanged.
 * @return False for an item with no model, for one whose model is not there and for one that tips over as it turns.
 */
bool Preview_MenuModelBound(const MenuModelItem *item, MwuiRect *out);
/**
 * Measures a menu model as it is placed, in the units of the menu camera. It is the same whatever way the model has turned.
 * @param item The model item, which names a model of the world.
 * @param size Receives the longer of the width it sweeps as it turns and its height.
 * @param middle Receives how far the middle of its height stands over its origin. A refusal leaves both unchanged.
 * @return False for an item with no model, for one whose model is not there and for one that tips over as it turns.
 */
bool Preview_MenuModelSize(const MenuModelItem *item, f32 *size, f32 *middle);
#endif

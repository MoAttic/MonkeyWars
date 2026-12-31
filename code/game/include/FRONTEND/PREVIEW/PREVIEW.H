#ifndef FRONTEND_PREVIEW_PREVIEW_H
#define FRONTEND_PREVIEW_PREVIEW_H
#include <stdint.h>
#include "COMMON/VECTOR3.H"
#include "COMMON/OBJECTRECAT28.H"

struct MenuModelItem;

CVector3 Frontend_GetPreviewRotation(struct MenuModelItem *object);
CVector3 Frontend_GetPreviewRotationSpeed(struct MenuModelItem *object);
void Preview_DrawMenuModelItem(MenuModelItem *item);
void Preview_DrawMenuPackModel(MenuModelItem *item, uint32_t packKey, int32_t face);
#endif

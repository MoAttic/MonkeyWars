#ifndef FRONTEND_MODEL_MODEL_H
#define FRONTEND_MODEL_MODEL_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

struct MenuModelItem;

s32 Model_GetModelRecordCount(struct MenuModelItem *record);
CVector3 Model_GetPreviewPosition(struct MenuModelItem *object);
s32 Model_SetPreviewModel(struct MenuModelItem *record, s32 count);
#endif

#include "include_asm.h"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "FRONTEND/MODEL_SETMODELPREVIEWPOSITION.H"

/* Stores a count in a record and, when it is positive, the handle Scene_FindModelIdIndex returns for
   g_world_AchieveUpdateresultsscreen and that count at offset 0x34; otherwise the handle is -1. Returns the handle. */



extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

s32 Model_SetPreviewModel(struct MenuModelItem *record, s32 count) {
    record->unused = count;
    record->model = -1;
    if (count > 0) {
        record->model = Scene_FindModelIdIndex(&g_world, count);
    }
    return record->model;
}

/* Returns the count word of a model item. */
s32 Model_GetModelRecordCount(struct MenuModelItem *record) {
    return record->unused;
}

/* Stores a value into the word at offset 0xB8 of an object. */


void Model_SetPreviewRenderFlags(struct ObjectB8 *object, s32 value) {
    object->value = value;
}

/* Returns by value the three-word vector at offset 0x10 of an object. */




CVector3 Model_GetPreviewPosition(struct MenuModelItem *object) {
    return object->position;
}

/* Stores a three-word vector passed by value into offset 0x10 of an object. */




void Model_SetModelPreviewPosition(struct ModelPreviewPositionView *object, struct Triple vector) {
    object->vector = vector;
}

#if defined(VERSION_US)
unsigned int func_80439F0C_us_padding_19DF0C[1] = {
    0x0D000800,
};
#endif

#if defined(VERSION_DE)
unsigned int func_80439D00_de_padding_19FD2C[1] = {
    0x00000000,
};
#endif

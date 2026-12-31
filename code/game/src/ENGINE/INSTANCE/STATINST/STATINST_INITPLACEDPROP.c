#include "ENGINE/BITS.H"
#include "COMMON/WORLD.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "COMMON.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "ENGINE/INSTANCE/STATINST/STATINST_INITPLACEDPROP.H"
extern s32 g_gameFrameCounter;

/* Initialises a placed prop from its record: resets its state and owner, loads its model and caches the squared model radius, builds its rotation from the record's packed quaternion, scale and position into a matrix copied into the object, sets its bounding box either as a fixed cube for flag 0x40 or from the record's six extents through Menu_ExpandFloatHighWord with a half-unit margin, copies the position, links its path segment and takes the next colour key and colour frame. The fixed cube is written through do-while(0) vector macros, which the stores' order needs, and 102.4 is the cartridge's rounded 0x42CCCCCC. */



extern void Insthdr_ResetInstanceRenderIndices(PlacedProp *);
extern PropGeometry *Scene_GetActorDefinition(void *, s32);

extern void MatrixFromQuaternion(f32 *, f32 *);
extern void ScaleMatrixLocal(char *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(char *);

extern void CopyMatrix(void *, void *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);

static inline s32 advancePropKey(void) {
    s32 next;

    next = g_staticObjectResourceSerial + 1;
    g_staticObjectResourceSerial = next;
    if (next == 0x3FFFFF) {
        g_staticObjectResourceSerial = 0x380000;
    }
    return g_staticObjectResourceSerial;
}

void Statinst_InitPlacedProp(PlacedProp *prop, PlacedPropRecord *record, s32 owner, char *segments) {
    f32 rotation[4];
    char matrix[64];
    PropGeometry *model;

    Insthdr_ResetInstanceRenderIndices(prop);
    prop->state = 0;
    prop->id = record->id;
    prop->owner = owner;
    prop->index = -1;
    prop->selected = 0;
    prop->size = 0;
    prop->loadedResource = 0;
    ((prop->model) = (Scene_GetActorDefinition(&g_world, record->model)));
#line 52
    prop->fade = 16;
    prop->animationTimer = 0;
    model = ((PropGeometry *)(prop->model));
#line 55
    model->radiusSquared = (u32)(model->radius * model->radius);
    prop->flags = record->flags;
    rotation[0] = (f32)record->rotation[0] * 0.007874016f;
    rotation[1] = (f32)record->rotation[1] * 0.007874016f;
    rotation[2] = (f32)record->rotation[2] * 0.007874016f;
    rotation[3] = (f32)record->rotation[3] * 0.007874016f;
    Graphu64_NormalizeQuaternion(rotation);
    MatrixFromQuaternion(rotation, (f32 *)(void *)matrix);
    ScaleMatrixLocal(matrix, record->scale.x, record->scale.y, record->scale.z);
    TranslateMatrix(matrix, record->position.x, record->position.y, record->position.z);
    SwapMatrixUpForward(matrix);
    if ((u32)prop->flags & 0x40U) {
        do { (prop->min).x = (record->position).x - (102.399994f); (prop->min).y = (record->position).y - (102.399994f); (prop->min).z = (record->position).z - (102.399994f); } while (0);
        do { (prop->max).x = (record->position).x + (102.399994f); (prop->max).y = (record->position).y + (102.399994f); (prop->max).z = (record->position).z + (102.399994f); } while (0);
        prop->surfaceType = g_defaultCameraSurfaceType;
    } else {
        prop->min.x = RW_BITS_TO_FLOAT(record->extents[0]) + record->position.x - 0.5f;
        prop->min.y = RW_BITS_TO_FLOAT(record->extents[1]) + record->position.y - 0.5f;
        prop->min.z = RW_BITS_TO_FLOAT(record->extents[2]) + record->position.z - 0.5f;
        prop->max.x = RW_BITS_TO_FLOAT(record->extents[3]) + record->position.x + 0.5f;
        prop->max.y = RW_BITS_TO_FLOAT(record->extents[4]) + record->position.y + 0.5f;
        prop->max.z = RW_BITS_TO_FLOAT(record->extents[5]) + record->position.z + 0.5f;
        prop->surfaceType = record->value;
    }
    CopyMatrix(prop->matrix, matrix);
    Graphu64_ConvertMatrixToFixed(matrix, prop->transform);
    prop->position = record->position;
    if (record->segment == 0xFFFF) {
        ((prop->segment) = (void *)(0));
#line 84
    } else {
        ((prop->segment) = (segments + (uintptr_t)record->segment * sizeof(Node75)));
#line 86
    }
    prop->key = (s32)((u32)advancePropKey() << 10U);
    prop->litModel = 0;
    prop->colorFrame = (u8)g_gameFrameCounter - 1;
}

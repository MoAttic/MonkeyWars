#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SCENE_UPDATEANDDRAWWORLD_H
#define SCENE_SCENE_UPDATEANDDRAWWORLD_H
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/FLOOR_RESOURCE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SCENERECAT10C0.H"
struct CacheResourceBlockView;
typedef struct FloorGrid {
    s32 stride;
    s32 cellCount;
    FloorCell cells[0];
} FloorGrid;
/* Counted polygon records in model resource section 2. */
typedef struct FloorPolygonTable {
    s32 stride;
    s32 count;
    Node75 polygons[1];
} FloorPolygonTable;
struct Entity {
    char pad0[0xF];
    unsigned char flag;
    char pad10[3];
    unsigned char index;
};
struct GlobalMode {
    char pad[0x1295];
    u8 mode;
};
struct ScenePackResourceView {
    unsigned char padding_0[112];
    void *pack;
#line 51
};
typedef struct DraftStreamTable {
    s32 stride, count;
    union { f32 coordinates[1]; DraftStreamCell cells[1]; u8 bytes[1]; } data;
} DraftStreamTable;
extern void Scene_UpdateAndDrawWorld(void *sceneState);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

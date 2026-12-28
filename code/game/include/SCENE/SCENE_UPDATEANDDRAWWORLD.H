#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SCENE_UPDATEANDDRAWWORLD_H
#define SCENE_SCENE_UPDATEANDDRAWWORLD_H
#include <stddef.h>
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
/* Header = stride + cellCount = 8. FloorCell = Bounds2D37 (4 * f32 = 16) + u32 count = 20, the cell stride Scene_FindFloorPolygon walks. */
_Static_assert(sizeof(FloorCell) == 20, "floor grid record");
_Static_assert(sizeof(FloorGrid) == 8, "floor grid record");
_Static_assert(offsetof(FloorGrid, cells) == 8, "floor grid record");
/* Counted polygon records in model resource section 2. */
typedef struct FloorPolygonTable {
    s32 stride;
    s32 count;
    Node75 polygons[1];
} FloorPolygonTable;
/* Header = stride + count = 8 and the native Node75 array follows. Node75 holds 64-bit pointers, so its size is the native struct size. */
_Static_assert(offsetof(FloorPolygonTable, polygons) == 8, "floor polygon table record");
_Static_assert(sizeof(FloorPolygonTable) == 2 * sizeof(s32) + sizeof(Node75), "floor polygon table record");
typedef struct DraftStreamTable {
    s32 stride, count;
    union { f32 coordinates[1]; DraftStreamCell cells[1]; u8 bytes[1]; } data;
} DraftStreamTable;
/* Header = stride + count = 8. The data union is as large as DraftStreamCell (4 * f32 + s32 = 20), so sizeof = 8 + 20 = 28. */
_Static_assert(sizeof(DraftStreamCell) == 20, "draft stream table record");
_Static_assert(sizeof(DraftStreamTable) == 28, "draft stream table record");
_Static_assert(offsetof(DraftStreamTable, data) == 8, "draft stream table record");
/* One frame of a match, run in this order: the step of the world, the draw of its views, the step that reads what the
 * draw queued and the end of the frame. */
extern void Scene_StepWorld(void *sceneState);
extern void Scene_DrawWorld(void *sceneState);
extern void Scene_StepAfterDraw(void *sceneState);
extern void Scene_FinishWorld(void *sceneState);
/* True when the last Scene_DrawWorld took numbers from the shared authority stream. */
extern bool Scene_DrawTookSharedRandom(void);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

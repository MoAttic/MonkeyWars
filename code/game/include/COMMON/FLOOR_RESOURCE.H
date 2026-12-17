#ifndef COMMON_FLOOR_RESOURCE_H
#define COMMON_FLOOR_RESOURCE_H
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/ITEMRECAT20V1.H"

/* One cell of the floor grid: the polygons of the cell lie in its x/z bounds. */
typedef struct FloorCell {
    Bounds2D37 bounds;
    u32 count;
} FloorCell;



/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_FLOOR_RESOURCE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_FLOOR_RESOURCE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

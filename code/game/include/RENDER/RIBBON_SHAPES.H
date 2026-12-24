#ifndef RENDER_RIBBON_SHAPES_H
#define RENDER_RIBBON_SHAPES_H
#include "COMMON/VECTOR3.H"

/* One corner of the cross section a ribbon is drawn with. The two words after the position are zero in every shape. */
typedef struct RibbonCorner {
    CVector3 position;
    f32 unused[2];
} RibbonCorner;
_Static_assert(sizeof(RibbonCorner) == 20, "ribbon corner record");

enum { RIBBON_SHAPES = 6 };

/* The shapes a swoosh record names by number: a ribbon eases from its first shape to its second. */
extern const RibbonCorner *const g_ribbonBlendResourceTable[RIBBON_SHAPES];
#endif

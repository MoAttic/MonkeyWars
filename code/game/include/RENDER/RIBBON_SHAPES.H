#ifndef RENDER_RIBBON_SHAPES_H
#define RENDER_RIBBON_SHAPES_H
#include "COMMON/VECTOR3.H"

/* One corner of the cross section a ribbon is drawn with. */
typedef struct RibbonCorner {
    CVector3 position;
} RibbonCorner;
_Static_assert(sizeof(RibbonCorner) == 12, "ribbon corner record");

enum { RIBBON_SHAPES = 6 };

/* The shapes a swoosh record names by number: a ribbon eases from its first shape to its second. */
extern const RibbonCorner *const g_ribbonBlendResourceTable[RIBBON_SHAPES];
#endif

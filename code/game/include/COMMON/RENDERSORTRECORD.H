#ifndef COMMON_RENDERSORTRECORD_H
#define COMMON_RENDERSORTRECORD_H
#include "TYPES.H"

/* Sortable render item, moved as an eight-byte record. */
typedef struct RenderSortRecord {
    void *index;
    f32 depth;
} RenderSortRecord;
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BOX_CONTACT.H"


struct Shape;

extern float g_planeInitialContactDistance;





struct IntPair;




#if defined(__has_include)
#endif
#endif

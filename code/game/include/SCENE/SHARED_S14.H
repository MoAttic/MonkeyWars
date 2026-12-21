#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SHARED_S14_H
#define SCENE_SHARED_S14_H
#include "TYPES.H"

typedef struct SceneResourceSectionPointerView SceneResourceSectionPointerView;
struct SceneResourceSectionPointerView {
    char pad0[0x18];
    void *sectionWords;
#line 9
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

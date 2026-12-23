#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_PAK_PREVIEW_VIEWS_H
#define MENU_PAK_PREVIEW_VIEWS_H
#include "TYPES.H"
struct PakPreviewSelectionView {
    char pad[0xC];
    void *target;
#line 11
};
struct PakChannelResultView {
    char pad[0x1C];
    s32 result;
    void *inner;
#line 16
};
struct PakSelectedPromptView {
    char pad[0x1C];
    s32 first;
    s32 second;
    void *resource;
#line 35
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

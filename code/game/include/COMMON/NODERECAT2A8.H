#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_NODERECAT2A8_H
#define COMMON_NODERECAT2A8_H
#include "TYPES.H"
#include "COMMON/PAK_MENU.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/TEXTLAYERMETRICS.H"

extern int g_geometryTexturePerspectiveOverride;

extern int g_frontendViDitherFilterEnabled;

struct PakCancelActionView;
typedef struct PakCancelActionView PakCancelActionView;

struct FrontendVideoDimensions;
struct FrontendVideoDimensions {
    int width;
    int height;
    int rest[5];
};

extern int g_geometryTextureFilterOverride;

struct PakCancelActionView;
struct PakCancelActionView {
    char a[28];
    void *player;
#line 64
    s32 controller;
    s32 dialogList;
};


struct FrontendVideoDimensions;
typedef struct FrontendVideoDimensions FrontendVideoDimensions;

#if defined(__has_include)
#endif
#endif

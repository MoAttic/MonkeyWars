#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H
#define RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "RENDER/RIBBON_SHAPES.H"
struct AnimationFrameDefinition {
    u8 definition_prefix[30];
    u8 mode;
};
struct Morph {
    s32 count;
    void *blends;
#line 68
    const RibbonCorner *first;
#line 69
    const RibbonCorner *second;
#line 70
    union { f32 firstFrame; f32 scaleS; };
    union { f32 secondFrame; f32 scaleT; };
    f32 textureScaleS;
    f32 textureScaleT;
    f32 step;
};
struct Animator {
    s32 reservedWord;
    s32 mode;
    f32 time;
    void *loop;
#line 93
    void *script;
#line 94
    f32 value;
    f32 valueFrom;
    f32 valueTo;
    f32 valueDuration;
    f32 alpha;
    f32 alphaFrom;
    f32 alphaTo;
    f32 colourDuration;
    f32 rgb[3];
    f32 rgbFrom[3];
    f32 rgbTo[3];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

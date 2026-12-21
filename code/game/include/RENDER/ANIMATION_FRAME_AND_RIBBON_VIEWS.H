#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H
#define RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/SHAREDPLAYER.H"
struct AnimationFrameDefinition {
    u8 definition_prefix[30];
    u8 mode;
};
struct AnimationFrameState {
    u8 node_prefix[44];
    f32 endpoint;
    f32 frame;
    u8 state_between_frame_and_cache[4];
    s32 cached_frame;
};
struct RibbonFrameBufferView {
    unsigned char padding_0[40];
    UnitMtx matrix;
};
struct SwooshAttachmentOwnerView {
    u8 pad0[0x7528];
    void *head;
#line 25
};
struct ParticleRibbonLifetimeView {
    unsigned char padding_0[76];
    f32 length;
};
struct Root752C {
    char pad[0x7528];
    void *activeRibbons;
#line 33
};
struct FloatStateB0 {
    unsigned char padding_0[172];
    f32 segmentLength;
};
struct ParticleRibbonNodeView {
    char pad0[0x4];
    void *next;
#line 41
    char pad4[0x1C - 0x4 - sizeof(void *)];
#line 42
    void *samples;
#line 43
    char pad1C[0x24 - 0x1C - sizeof(void *)];
#line 44
    f32 time;
};
struct RibbonActor {
    char pad0[4];
    void *next;
#line 49
    void *track;
#line 50
    void *first;
#line 51
    void *second;
#line 52
    s32 model;
    char pad18[0x24 - 0x18];
    f32 time;
    f32 phase;
    char pad2C[0x34 - 0x2C];
    s32 layer; /* 0x34: negative layers draw first, positive second */
    char pad38[0x3C - 0x38];
    u32 flags;
    void *tail;
#line 61
    void *clock;
#line 62
    s32 pointCount; /* 0x48: drawn once it has two points */
    f32 length;
};
struct Morph {
    s32 count;
    void *blends;
#line 68
    void *first;
#line 69
    void *second;
#line 70
    union { f32 firstFrame; f32 scaleS; };
    union { f32 secondFrame; f32 scaleT; };
    f32 textureScaleS;
    f32 textureScaleT;
    f32 step;
};
/* Double-buffered vertex storage shared by the ribbon allocator and reset. */
struct RibbonVertexPool {
    s32 state;
    s32 reserved4;
    Vtx vertices[2][300]; /* 0x08, 4800 bytes per buffer */
    s32 remaining; /* 0x2588 */
    void *next;
#line 83
};
struct ParticleActorListView {
    unsigned char padding_0[27280];
    s32 particleActors;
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
    char pad40[4];
    f32 rgbFrom[3];
    char pad50[4];
    f32 rgbTo[3];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 24
    struct ParticleSwooshAttachment *head;
#endif
#line 25
};
struct ParticleRibbonLifetimeView {
    unsigned char padding_0[76];
    f32 length;
};
struct Root752C {
    char pad[0x7528];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr activeRibbons;
#else
#line 32
    Node44 *activeRibbons;
#endif
#line 33
};
struct FloatStateB0 {
    unsigned char padding_0[172];
    f32 segmentLength;
};
struct ParticleRibbonNodeView {
    char pad0[0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 40
    void * next;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    char pad4[0x1C - 0x4 - sizeof(N64cGuestPtr)];
#else
#line 41
    char pad4[0x1C - 0x4 - sizeof(void*)];
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr samples;
#else
#line 42
    void * samples;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    char pad1C[0x24 - 0x1C - sizeof(N64cGuestPtr)];
#else
#line 43
    char pad1C[0x24 - 0x1C - sizeof(void*)];
#endif
#line 44
    f32 time;
};
struct RibbonActor {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 48
    struct RibbonActor *next; /* 0x4 */
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr track;
#else
#line 49
    struct CROMSwoosh_t *track;
#endif
#line 50
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 50
    struct Key *first;
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr second;
#else
#line 51
    struct Key *second;
#endif
#line 52
    s32 model;
    char pad18[0x24 - 0x18];
    f32 time;
    f32 phase;
    char pad2C[0x34 - 0x2C];
    s32 layer; /* 0x34: negative layers draw first, positive second */
    char pad38[0x3C - 0x38];
    u32 flags;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 60
    RibbonClockNode *tail;
#endif
#line 61
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr clock;
#else
#line 61
    RibbonClockNode *clock;
#endif
#line 62
    s32 pointCount; /* 0x48: drawn once it has two points */
    f32 length;
};
struct Morph {
    s32 count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr blends;
#else
#line 67
    struct Blend *blends;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 68
    struct Key *first;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr second;
#else
#line 69
    struct Key *second;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 82
    Vtx *next; /* 0x258C */
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr loop;
#else
#line 92
    f32 *loop;
#endif
#line 93
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr script;
#else
#line 93
    f32 *script;
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_ANIMATION_FRAME_AND_RIBBON_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

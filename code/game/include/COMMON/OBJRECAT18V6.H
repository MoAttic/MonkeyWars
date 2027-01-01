#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT18V6_H
#define COMMON_OBJRECAT18V6_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
struct MarkerItemMenuRestoreBootMemory;
struct MarkerItemMenuRestoreBootMemory {
    char text[15];
};

struct MarkerItemMenuRestoreBootMemory;
typedef struct MarkerItemMenuRestoreBootMemory MarkerItemMenuRestoreBootMemory;


struct EffectBoneNode;
typedef struct EffectBoneNode EffectBoneNode;

/* One segment of a ribbon trail: the ribbon's list links it, the pool of the ribbon world holds it. */
typedef struct RibbonSegment {
    struct RibbonSegment *prev;
    struct RibbonSegment *next;
    f32 value; /* the time it still shows */
    s32 wordC;
    CVector3 position;
    f32 scale;
    f32 scaleB;
    f32 scaleC;
    s32 matrices[2][16]; /* the fixed matrix of each frame buffer */
    f32 phase; /* its place along the texture */
    f32 segmentLength; /* the way to the next segment */
    struct Shared_Particle *attachedEntity; /* the shot it follows, or -1 for one more frame after the shot is gone */
} RibbonSegment;

struct ItemMenuRenderNode;
struct ItemMenuRenderNode {
    void *prev;
#line 20
    void *next;
#line 21
    void *node;
#line 22
    void *first; /* +0x0C: the ribbon's first anchor */
    void *second; /* +0x10: the ribbon's second anchor */
    s32 model; /* +0x14: first word of the texture resource pair */
    s32 modelSecond; /* +0x18: second word of the texture resource pair */
    void *object;
#line 24
    s32 contextId; /* 0x20: companion identifier used by inactive-list lookup */
    f32 value;
    f32 phase; /* +0x28 */
    f32 count_up; /* 0x2C */
    f32 total; /* 0x30 */
    s32 renderMode; /* 0x34 */
    s32 cachedFrame; /* 0x38: the animation frame a random-frame ribbon keeps, -1 while unset */
    u32 flags;
    struct RibbonSegment *vertices;
    struct RibbonSegment *tail; /* +0x44: the newest segment, the vertices, tail and vertexCount are one list header */
    s32 vertexCount; /* 0x48 */
    /* The ribbon lifetime readers keep one word at 0x4C and one at 0x50 under their own names. */
    union {
        f32 amount;
        f32 length;
    };
    union {
        s32 clearedWord;
        s32 retries;
    };
    s32 palette; /* the TEXTURE_PALETTE value its texture is drawn in */
    f32 idleSeconds;  /* into the thirtieth that counts a linked ribbon with no new segment */
    f32 frameSeconds; /* into the thirtieth a random frame is held */
};
#if defined(__i386__)
_Static_assert(offsetof(struct ItemMenuRenderNode, first) == 0x0C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, model) == 0x14, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, object) == 0x1C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, phase) == 0x28, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, tail) == 0x44, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, amount) == 0x4C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, clearedWord) == 0x50, "ribbon node record");
_Static_assert(sizeof(struct ItemMenuRenderNode) == 0x60, "ribbon node record");
#endif

struct RibbonNodeList;
struct ItemMenuRenderNode;
struct RibbonNodeList {
    struct ItemMenuRenderNode *head;
    void *tail;
#line 40
    s32 count;
};

struct RibbonNodeList;
typedef struct RibbonNodeList RibbonNodeList;

struct RibbonNodeLists;
struct RibbonNodeLists {
    RibbonNodeList active;
    RibbonNodeList inactive;
};





struct TimedEffectCallbackView;

struct Bar;
struct Bar {
    COverlay mover; /* the gauge keeps its shown fill amount in mover.handle */
    void *label;
    s32 enabled; /* 0x40 */
    s32 target;
};

struct Bar;
typedef struct Bar Bar;

struct Hud;
struct Hud {
    Bar bars[2];
};

struct ToggleMenu;
typedef struct ToggleMenu ToggleMenu;



struct CItem;

struct RibbonNodeLists;
typedef struct RibbonNodeLists RibbonNodeLists;

struct Vtx;
struct Vtx {
    s16 x;
    s16 y;
    s16 z;
    s16 flag;
    s16 s;
    s16 t;
    u8 r;
    u8 g;
    u8 b;
    u8 a;
};
typedef struct Vtx Vtx;

/* Double-buffered vertex storage the ribbon world opens with; the ribbon allocator and its reset own it. */
struct RibbonVertexPool {
    s32 state;
    s32 reserved4;
    Vtx vertices[2][300]; /* 0x08, 4800 bytes per buffer */
    s32 remaining; /* 0x2588 */
    void *next;
};

struct RibbonWorld;
typedef struct TimedEffect {
    void *prev, *next;
    f32 remainingTime, interval;
    s32 remainingCalls;
    void *data;
    void (*callback)(void *);
} TimedEffect;
struct RibbonWorld {
    struct RibbonVertexPool vertexPool;
    RibbonSegment actors[96];
    RibbonNodeList actorList;
    struct ItemMenuRenderNode shapes[32];
    RibbonNodeLists lists;
    TimedEffect timers[3];
    RibbonNodeLists timerLists;
    u64 records[100][(2 * sizeof(void *) + 64 + 8) / 8];
    IntrusiveList cells[10], recordList;
};



struct CItem;
typedef struct CItem CItem;

struct ItemMenuRenderNode;
typedef struct ItemMenuRenderNode ItemMenuRenderNode;

struct ToggleMenuPlayerInputView;


struct Sprite;

extern float g_spriteExtentAndUnitConstants[2];


struct RibbonWorld;
typedef struct RibbonWorld RibbonWorld;

struct EffectCallbackEntryView;
typedef struct EffectCallbackEntryView EffectCallbackEntryView;


struct AttachedEffectTimerView;
typedef struct AttachedEffectTimerView AttachedEffectTimerView;

struct TimedEffectCallbackView;
typedef struct TimedEffectCallbackView TimedEffectCallbackView;






struct MenuItem;
typedef struct MenuItem MenuItem;

struct MenuItem;
struct MenuItem {
    s32 active;
    s32 on;
    s32 image; /* 0x10: toggle-menu sprite resource */
    s32 imageFrame; /* 0x14: sprite frame */
    s16 bounce;
    s32 startFrame;
    f32 value;
    s32 extra;
    f32 restoreValue;
    s32 restoreExtra;
    void *select;
#line 177
    void *update;
#line 178
};

struct ToggleMenu;

struct AttachedEffectPoolView;
typedef struct AttachedEffectPoolView AttachedEffectPoolView;

extern float g_impactMarkScaleConstants[2];

struct AttachedEffectPoolView;


struct Hud;
typedef struct Hud Hud;

struct AttachedEffectTimerView;

struct Sprite;
typedef struct Sprite Sprite;







struct EntryItemMenuAdvanceSelection;
struct EntryItemMenuAdvanceSelection {
    s32 active;
};

struct EntryItemMenuAdvanceSelection;
typedef struct EntryItemMenuAdvanceSelection EntryItemMenuAdvanceSelection;

extern float g_attachedTransformModelScale;

extern float g_childTransformAlternateScale;

struct CItemMenu_t;
typedef struct CItemMenu_t CItemMenu;

extern float g_childTransformDefaultScale;


struct EffectCallbackEntryView;


extern float g_attachedTransformDefaultScale;


struct ToggleMenuPlayerInputView;
typedef struct ToggleMenuPlayerInputView ToggleMenuPlayerInputView;
#if defined(__has_include)
#endif
#endif

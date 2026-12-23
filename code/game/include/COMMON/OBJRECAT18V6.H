#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT18V6_H
#define COMMON_OBJRECAT18V6_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/ITEMRECAT20V1.H"
struct MarkerItemMenuRestoreBootMemory;
struct MarkerItemMenuRestoreBootMemory {
    char text[15];
};

struct MarkerItemMenuRestoreBootMemory;
typedef struct MarkerItemMenuRestoreBootMemory MarkerItemMenuRestoreBootMemory;


struct EffectBoneNode;
typedef struct EffectBoneNode EffectBoneNode;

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
    s32 model; /* +0x14 */
    u8 pad18[4];
    void *object;
#line 24
    s32 contextId; /* 0x20: companion identifier used by inactive-list lookup */
    f32 value;
    f32 phase; /* +0x28 */
    f32 count_up; /* 0x2C */
    f32 total; /* 0x30 */
    s32 renderMode; /* 0x34 */
    u8 pad38[4];
    u32 flags;
    struct RibbonSegment *vertices;
    struct RibbonClockNode *clock; /* +0x44 */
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
};
#if defined(__i386__)
_Static_assert(offsetof(struct ItemMenuRenderNode, first) == 0x0C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, model) == 0x14, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, object) == 0x1C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, phase) == 0x28, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, clock) == 0x44, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, amount) == 0x4C, "ribbon node record");
_Static_assert(offsetof(struct ItemMenuRenderNode, clearedWord) == 0x50, "ribbon node record");
_Static_assert(sizeof(struct ItemMenuRenderNode) == 0x54, "ribbon node record");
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


struct Node44;



struct TimedEffectCallbackView;

struct Bar;
struct Bar {
    s32 active;
    void *script;
#line 63
    s32 state;
    s32 wait;
    f32 x;
    f32 y;
    char pad18[0x20];
    s32 fill;
    void *label;
#line 70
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

struct RibbonWorld;
typedef struct TimedEffect {
    void *prev, *next;
    f32 remainingTime, interval;
    s32 remainingCalls;
    void *data;
    void (*callback)(void *);
} TimedEffect;
struct RibbonWorld {
    s32 mode;
    u8 reserved[0x2588 - 4];
    s32 cursor;
    u64 actors[96][23];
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


struct ItemMenuToggleStateView;
typedef struct ItemMenuToggleStateView ItemMenuToggleStateView;


struct Sprite;

extern float g_spriteExtentAndUnitConstants;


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
    char pad8[0x10 - 0x8];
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


struct ItemMenuToggleStateView;

struct Hud;
typedef struct Hud Hud;

struct AttachedEffectTimerView;

struct Sprite;
typedef struct Sprite Sprite;

struct Image;






struct AttachedEffectDetachState;
typedef struct AttachedEffectDetachState AttachedEffectDetachState;



struct EntryItemMenuAdvanceSelection;
struct EntryItemMenuAdvanceSelection {
    char pad0[0x4];
    s32 active;
    char pad8[0x38 - 0x8];
};

struct EntryItemMenuAdvanceSelection;
typedef struct EntryItemMenuAdvanceSelection EntryItemMenuAdvanceSelection;

struct ItemMenuCursorState;


extern float g_attachedTransformModelScale;

extern float g_childTransformAlternateScale;

struct CItemMenu_t;
typedef struct CItemMenu_t CItemMenu;

struct AttachedEffectDetachState;





extern float g_childTransformDefaultScale;


struct EffectCallbackEntryView;


extern float g_attachedTransformDefaultScale;


struct ItemMenuCursorState;
typedef struct ItemMenuCursorState ItemMenuCursorState;



struct ToggleMenuPlayerInputView;
typedef struct ToggleMenuPlayerInputView ToggleMenuPlayerInputView;
#if defined(__has_include)
#endif
#endif

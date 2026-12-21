#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OWNERRECAT8V1_H
#define COMMON_OWNERRECAT8V1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
struct MenuMultiUserOwnerView;
typedef struct MenuMultiUserOwnerView MenuMultiUserOwnerView;

struct NodeMenuCreateOverlayNode;
typedef struct NodeMenuCreateOverlayNode NodeMenuCreateOverlayNode;

extern s32 SmpOverlay_DispatchSlotEvent(void *actor, s32 event, s32 itemId, s32 value, s32 context);

struct RecordSmpButtonEnsureButtonWrapper;
struct RecordSmpButtonEnsureButtonWrapper {
    void *parent, *next, *child;
    s16 resource;
    u16 kind;
    s32 words_10[2];
    s16 width;
    s16 reservedWord;
    s32 words_1C[4];
    void *links[4];
    s32 linkedId;
    void *handler;
};

struct Mixer;
typedef struct Mixer Mixer;

struct sm_dlmultiuser_t;
typedef struct sm_dlmultiuser_t sm_dlmultiuser;

struct NodeMenuCreateOverlayNode;
struct MenuOverlayOwnerView;
struct NodeMenuCreateOverlayNode {
    void *words_00[3];
    s16 tag;
    s16 kind;
    s8 alpha; /* 0x10 */
    u8 reserved11;
    s16 flags;
    char words_14[__builtin_offsetof(struct Element, defaultFocus) - __builtin_offsetof(struct Element, rect)];
    void *owner;
#line 44
    s32 value;
    void *shown[4];
    s32 locked[4];
    s32 reservedWord;
};

struct MenuOverlayOwnerView {
    void *words_00[2];
    void *root;
#line 52
    char words_0C[__builtin_offsetof(struct Element, defaultFocus) - 3 * sizeof(void *)];
    void *overlay;
#line 54
};

struct MenuCountedSlotValueArrayView;
struct MenuCountedSlotValueArrayView {
    char pad0[__builtin_offsetof(struct Element, defaultFocus) + sizeof(void *)];
    s32 count;
    void *shown[4];
    s32 values[1];
};

struct MenuOverlayTargetView;
struct MenuOverlayTargetView {
    char pad[__builtin_offsetof(struct Element, flags)];
    u16 flags;
    char pad14[__builtin_offsetof(struct Element, links[3]) - __builtin_offsetof(struct Element, rect)];
    void *target;
#line 70
};

struct MenuOverlayTargetView;

extern void SmpButton_WrapButtonWidget(s32 widgetId);

struct MenuSlotValueArrayView;
struct MenuSlotValueArrayView {
    char pad[__builtin_offsetof(struct Element, defaultFocus) + 6 * sizeof(void *)];
    s32 values[1];
};

extern void SmpButton_RegisterButtonClass(void);

struct NodeMenuShowSlotById;
typedef struct NodeMenuShowSlotById NodeMenuShowSlotById;

struct Child;
struct Child {
    char pad[__builtin_offsetof(struct Element, flags)];
    u16 flags;
    char pad14[__builtin_offsetof(struct Element, links[2]) - __builtin_offsetof(struct Element, rect)];
    void *target;
#line 93
};

struct MenuCountedSlotValueArrayView;
extern s32 SmpOverlay_CountUsedSlots(struct MenuCountedSlotValueArrayView *object);

struct MenuOverlayOwnerView;
typedef struct MenuOverlayOwnerView MenuOverlayOwnerView;

struct MenuObjectSlotArrayView;
struct MenuActorInputView;
struct MenuObjectSlotArrayView {
    char pad[__builtin_offsetof(struct Element, defaultFocus) + sizeof(void *) + sizeof(s32)];
    void *entries[1];
#line 106
};

struct MenuListTargetView;
struct MenuListTargetView {
    char pad[__builtin_offsetof(struct Element, flags)];
    u16 flags;
    char pad14[__builtin_offsetof(struct Element, links[0]) - __builtin_offsetof(struct Element, rect)];
    void *target;
#line 114
};

struct NodeMenuShowSlotById;
struct NodeMenuShowSlotById {
    void *words_00[3];
    s16 id;
};

struct sm_dlmultiuser_t;
struct sm_dlmultiuser_t {
    char words_00[__builtin_offsetof(struct Element, defaultFocus)];
    void *root;
#line 126
    s32 NUsers;
    void *shown[4];
#line 128
    s32 locked[4];
    s32 shared;
};

struct sm_dlmultiuser_t;
struct MenuMultiUserOwnerView;
struct MenuMultiUserOwnerView {
    void *words_00[2];
    void *context;
#line 137
};

struct RecordSmpButtonWrapButtonWidget;
struct RecordSmpButtonWrapButtonWidget {
    void *parent, *next, *child;
    s16 resource;
    s16 kind;
    s32 words_10[2];
    s16 width;
    s16 reservedWord2;
    s32 words_1C[4];
    void *links[4];
    s32 linkedId;
    void *handler;
};

extern s32 SmpButton_DispatchButtonEvent(void *actor, s32 event, s32 itemId, s32 value, s32 context);

struct MenuListTargetView;

struct RecordSmpButtonWrapButtonWidget;
typedef struct RecordSmpButtonWrapButtonWidget RecordSmpButtonWrapButtonWidget;

extern void SmpOverlay_RegisterOverlayClass(void);

struct Mixer;
struct Mixer {
    char pad[__builtin_offsetof(struct Element, defaultFocus) + sizeof(void *) + sizeof(s32)];
    void *handlers[4];
#line 165
    int muted[4];
};

extern void SmpOverlay_ShowSlotNodeById(sm_dlmultiuser *context, s32 index, s32 id);

struct RecordSmpButtonEnsureButtonWrapper;
typedef struct RecordSmpButtonEnsureButtonWrapper RecordSmpButtonEnsureButtonWrapper;

struct Key;
struct MenuKeyListView;
struct SmpButtonOwnerView;
struct MenuKeyListView {
    char pad0[__builtin_offsetof(struct Element, defaultFocus)];
    void *owner;
#line 179
    struct Key entries[(0x110 - 0x48) / 20];
    s32 index;
    s32 count;
};

struct MenuTextTargetView;
struct MenuTextTargetView {
    char pad[__builtin_offsetof(struct Element, flags)];
    u16 flags;
    char pad14[__builtin_offsetof(struct Element, links[1]) - __builtin_offsetof(struct Element, rect)];
    void *target;
#line 190
};

struct MenuTextTargetView;

struct Child;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

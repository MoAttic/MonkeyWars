#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_OBJECT1C8_H
#define MENU_OBJECT1C8_H
#include "TYPES.H"
#include "COMMON/LONE/MENU_TINT_ALPHA.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Object1C8;
struct Object1C8 {
    char pad[0x1C8];
    s32 first;
    s32 second;
};

struct WidgetDescriptor;
struct WidgetDescriptor {
    short type;
    short pad;
    int flags;
    unsigned short x;
    unsigned short y;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
    int value;
};

struct MenuItemVisibilityFlagView;
struct MenuItemVisibilityFlagView {
    char pad[0x478];
    s32 flag;
};

struct MenuItemVisibilityFlagView;

struct MenuItemFlagsView;
struct MenuItemFlagsView {
    char pad[8];
    u32 flags;
};

struct WidgetDescriptor;
struct CMenuItem_t;
struct CMenuItem_t {
    int id;
    unsigned short type;
    unsigned short pad;
    int flags;
    unsigned short x;
    unsigned short y;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
    int value;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr desc;
#else
#line 55
    struct WidgetDescriptor *desc;
#endif
#line 56
    int index;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr extra;
#else
#line 57
    void *extra;
#endif
#line 58
    int m_pMenu;
};

struct WidgetDescriptor;
typedef struct WidgetDescriptor WidgetDescriptor;

struct CMenuItem_t;
typedef struct CMenuItem_t CMenuItem;


struct MenuItemInputStateView;
struct MenuItemInputStateView {
    char pad0[0xB0];
    s32 a;
    s32 b;
    s32 padB8;
    s32 c;
};

struct HandlersItemsInvokeHandlerAndClearItemState;
struct HandlersItemsInvokeHandlerAndClearItemState {
    char pad[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 80
    void (*callback)();
#endif
#line 81
};
struct HandlersItemsInvokeHandlerAndClearItemState;
struct MenuItemCallbackAndStateView;
struct MenuItemInputStateView;
struct MenuItemCallbackAndStateView {
    char pad[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handlers;
#else
#line 87
    struct HandlersItemsInvokeHandlerAndClearItemState *handlers;
#endif
#line 88
    char pad18[0x20 - 0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 89
    struct MenuItemInputStateView *state;
#endif
#line 90
};

struct MenuItemCallbackAndStateView;

struct MenuItemCountView;
struct MenuItemCountView {
    char pad[0x1C8];
    s32 count;
};

struct MenuSpriteElement;
typedef struct MenuSpriteElement MenuSpriteElement;

struct Object1C8;

struct MenuSpriteElement;
struct Shared_HudView;
struct MenuSpriteElement {
    char pad0[0x40];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 109
    struct Shared_HudView *owner;
#endif
#line 110
    char pad44[0x184];
    s32 frame;
    s32 active;
};



struct Handlers;
struct Handlers {
    char pad[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 120
    void (*callback)(void *, void *);
#endif
#line 121
};
struct Handlers;
struct MenuResourceItemView;
struct MenuItemInputStateView;
struct MenuResourceItemView {
    char pad0[8];
    s32 resource;
    char padC[0x14 - 0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handlers;
#else
#line 129
    struct Handlers *handlers;
#endif
#line 130
    char pad18[0x20 - 0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 131
    struct MenuItemInputStateView *state;
#endif
#line 132
};

struct MenuItemCountView;

struct MenuItemControllerView;
struct MenuItemControllerView {
    char pad[0x698];
    s32 value;
};

struct MenuItemOwnerLinkView;
struct MenuItemControllerView;
struct MenuItemOwnerLinkView {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 146
    struct MenuItemControllerView *owner;
#endif
#line 147
};

struct MenuItemOwnerLinkView;


struct MenuItemFlagsView;
typedef struct MenuItemFlagsView MenuItemFlagsView;


struct MenuResourceItemView;
struct ListPakClearMenuItemList;
struct ListPakClearMenuItemList {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 159
    struct MenuResourceItemView *head;
#endif
#line 160
};

struct MenuItemTargetView;
struct MenuItemTargetView {
    s32 pad0;
    s16 kind;
    char pad6[0x14 - 6];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 167
    void **target;
#endif
#line 168
};


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_OBJECT1C8_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_OBJECT1C8_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_OBJECT1C8_H
#define MENU_OBJECT1C8_H
#include "TYPES.H"
#include "COMMON/LONE/MENU_TINT_ALPHA.H"
#include "COMMON/ITEMRECAT20V1.H"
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
    void *desc;
#line 56
    int index;
    void *extra;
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

struct MenuItemInputStateView;

struct Shared_HudView;

struct MenuItemOwnerLinkView;
struct MenuItemOwnerLinkView {
    char pad[0x1C];
    void *owner;
#line 147
};

struct MenuItemOwnerLinkView;


struct ListPakClearMenuItemList;
struct ListPakClearMenuItemList {
    void *head;
#line 160
};


#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

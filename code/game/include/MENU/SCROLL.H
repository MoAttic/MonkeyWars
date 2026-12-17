#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_SCROLL_H
#define MENU_SCROLL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"




struct SmpButtonOwnerView;
struct MenuListWidget;
struct MenuListWidget {
    s32 words_00[3];
    s16 activeKind;
    s16 widgetKind;
    s32 words_10[2];
    s16 itemExtent;
    s16 reservedWord;
    s32 words_1C[4];
    s32 fields_2C[5];
    s32 reservedWord1;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 21
    struct SmpButtonOwnerView *owner;
#endif
#line 22
    struct Key entries[10];
    s32 index;
    s32 count;
};


extern s32 SmpButton_DispatchListEvent(void *actor, s32 event, s32 itemId, s32 value, s32 context);

struct SequenceTicksPerQuarterView;
struct Scroll;
struct Scroll {
    char pad[0x44];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bar;
#else
#line 34
    struct SequenceTicksPerQuarterView *bar;
#endif
#line 35
    s32 length;
    s32 count;
    s32 item;
};
typedef struct Scroll Scroll;

struct MenuSliderWidget;
struct MenuSliderWidget {
    s32 words_00[3];
    s16 activeKind;
    s16 widgetKind;
    s32 words_10[2];
    s16 itemExtent;
    s16 reservedWord2;
    s32 words_1C[4];
    s32 fields_2C[5];
    s32 reservedWord3;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bar;
#else
#line 52
    struct MenuSliderWidget *bar;
#endif
#line 53
    s32 length;
    s32 count;
    s32 item;
    s32 mode;
};

struct MenuListWidget;
typedef struct MenuListWidget MenuListWidget;


struct Scroll;

struct MenuSliderWidget;
typedef struct MenuSliderWidget MenuSliderWidget;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_SCROLL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_SCROLL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

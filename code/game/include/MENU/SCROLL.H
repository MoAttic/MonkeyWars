#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_SCROLL_H
#define MENU_SCROLL_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"




struct SmpButtonOwnerView;
struct MenuListWidget;
struct MenuListWidget {
    void *parent, *next, *child;
    s16 activeKind;
    s16 widgetKind;
    s32 words_10[2];
    s16 itemExtent;
    s16 reservedWord;
    s32 words_1C[4];
    void *links[4];
    s32 linkedId;
    void *handler;
    void *owner;
#line 22
    struct Key entries[10];
    s32 index;
    s32 count;
};


extern s32 SmpButton_DispatchListEvent(void *actor, s32 event, s32 itemId, s32 value, s32 context);

struct SequenceTicksPerQuarterView;
struct Scroll;
struct Scroll {
    char pad[__builtin_offsetof(struct Element, defaultFocus)];
    void *bar;
#line 35
    s32 length;
    s32 count;
    s32 item;
};
typedef struct Scroll Scroll;

struct MenuSliderWidget;
struct MenuSliderWidget {
    void *parent, *next, *child;
    s16 activeKind;
    s16 widgetKind;
    s32 words_10[2];
    s16 itemExtent;
    s16 reservedWord2;
    s32 words_1C[4];
    void *links[4];
    s32 linkedId;
    void *handler;
    void *bar;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

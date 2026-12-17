#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_NUMBERPADSCREEN_H
#define COMMON_NUMBERPADSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void Menu_ApplyExtraOptionFlags(void);

struct ChoiceMenuCellView;

extern float k_menuFadeInConstants[2];

extern void Menu_ReleaseOptionsScene(void);


extern void Menu_ShowExtraOptionsPanel(void);




struct MenuWidget;
struct NumberPadScreen;

struct NumberPadScreen;
typedef struct NumberPadScreen NumberPadScreen;


extern void Menu_OpenOptionsKeypad(void);

struct Meter;
struct ResourceSmpFlickerCreateFlickerWidget;
struct Meter {
    s32 amount;
    s32 done;
    s32 falling;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bar;
#else
#line 35
    struct ResourceSmpFlickerCreateFlickerWidget *bar;
#endif
#line 36
};

struct Meter;


extern float k_menuFadeOutConstants[2];


struct NumberPadScreen {
#if __SIZEOF_POINTER__ > 4
    union { s32 dialog; N64cGuestPtr title; };
#else
#line 45
    union { s32 dialog; void *title; };
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr list;
#else
#line 46
    void *list;
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 47
    void *window;
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr buttons[4];
#else
#line 48
    void *buttons[4];
#endif
#line 49
    char pad1C[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pad;
#else
#line 50
    struct MenuWidget *pad;
#endif
#line 51
    char pad24[4];
    s32 length;
    s32 mode;
    s32 value;
    union { s32 open; s32 cursor; };
    union { s32 confirmed; s32 full; };
};

struct ChoiceMenuCellView;


struct Triple;

struct RecGobjinstSampleBoneTranslation;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_NUMBERPADSCREEN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_NUMBERPADSCREEN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif

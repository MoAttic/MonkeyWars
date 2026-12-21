#include "PORT/PTR_OPS.H"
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
    void *bar;
#line 36
};

struct Meter;


extern float k_menuFadeOutConstants[2];


struct NumberPadScreen {
    union { s32 dialog; void *title; };
#line 46
    void *list;
#line 47
    void *window;
#line 48
    void *buttons[4];
#line 49
    char pad1C[4];
    void *pad;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif

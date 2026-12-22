#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_NUMBERPADSCREEN_H
#define COMMON_NUMBERPADSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern void Menu_ApplyExtraOptionFlags(void);


extern float k_menuFadeInConstants[2];

extern void Menu_ReleaseOptionsScene(void);


extern void Menu_ShowExtraOptionsPanel(void);




struct MenuWidget;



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





struct Triple;

struct RecGobjinstSampleBoneTranslation;
#if defined(__has_include)
#endif
#endif
